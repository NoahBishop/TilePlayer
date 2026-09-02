#include "core/VideoDecoder.h"
#include "core/FrameQueue.h"
#include "core/PacketQueue.h"
#include "utils/Logger.h"

VideoDecoder::VideoDecoder(QObject *parent)
    : QThread(parent)
{
}

VideoDecoder::~VideoDecoder()
{
    requestStop();
    wait(3000);
    if (swsCtx_)
        sws_freeContext(swsCtx_);
}

void VideoDecoder::init(AVCodecContext *codecCtx,
                        PacketQueue *pktQueue,
                        FrameQueue *frameQueue,
                        AVRational timeBase)
{
    codecCtx_ = codecCtx;
    pktQueue_ = pktQueue;
    frameQueue_ = frameQueue;
    timeBase_ = timeBase;

    if (swsCtx_)
        sws_freeContext(swsCtx_);
    swsCtx_ = sws_getContext(codecCtx_->width, codecCtx_->height, codecCtx_->pix_fmt,
                             codecCtx_->width, codecCtx_->height, AV_PIX_FMT_YUV420P,
                             SWS_BILINEAR, nullptr, nullptr, nullptr);
}

void VideoDecoder::requestStop()
{
    stopRequested_.store(true);
    if (pktQueue_)
        pktQueue_->abort();
    if (frameQueue_)
        frameQueue_->abort();
}

void VideoDecoder::resetStopFlag()
{
    stopRequested_.store(false);
}

void VideoDecoder::setSeekTarget(double seconds)
{
    seekTarget_.store(seconds, std::memory_order_release);
}

void VideoDecoder::dump()
{
    LOG_INFO("VideoDecoder state:");
    LOG_INFO("  stopRequested: " << stopRequested_.load());
    LOG_INFO("  thread running: " << isRunning());
    LOG_INFO("  sws context: " << (swsCtx_ ? "initialized" : "null"));
}

void VideoDecoder::run()
{
    LOG_INFO("VideoDecoder thread started");
    AVPacket *pkt = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();

    while (!stopRequested_.load())
    {
        int ret = pktQueue_->pop(pkt);
        if (ret == -1)
            break;
        if (ret == 1)
        {
            avcodec_flush_buffers(codecCtx_);
            frameQueue_->flush();
            continue;
        }

        ret = avcodec_send_packet(codecCtx_, pkt);
        av_packet_unref(pkt);
        if (ret < 0)
            continue;

        while (!stopRequested_.load())
        {
            ret = avcodec_receive_frame(codecCtx_, frame);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
                break;
            if (ret < 0)
                break;

            const double target = seekTarget_.load(std::memory_order_acquire);
            if (target >= 0.0 && frame->pts != AV_NOPTS_VALUE)
            {
                const double pts = frame->pts * av_q2d(timeBase_);
                if (pts < target)
                {
                    av_frame_unref(frame);
                    continue;
                }
                seekTarget_.store(-1.0, std::memory_order_release);
            }

            AVFrame *dst = av_frame_alloc();
            if (!dst || !swsCtx_)
            {
                av_frame_free(&dst);
                av_frame_unref(frame);
                continue;
            }
            dst->format = AV_PIX_FMT_YUV420P;
            dst->width = frame->width;
            dst->height = frame->height;
            if (av_frame_get_buffer(dst, 32) < 0)
            {
                av_frame_free(&dst);
                av_frame_unref(frame);
                continue;
            }
            av_frame_copy_props(dst, frame);
            sws_scale(swsCtx_, frame->data, frame->linesize, 0, frame->height,
                      dst->data, dst->linesize);
            frameQueue_->push(dst);
            av_frame_unref(frame);
        }
    }

    if (!stopRequested_.load())
    {
        avcodec_send_packet(codecCtx_, nullptr);
        while (avcodec_receive_frame(codecCtx_, frame) >= 0)
        {
            AVFrame *dst = av_frame_alloc();
            if (!dst || !swsCtx_)
            {
                av_frame_free(&dst);
                continue;
            }
            dst->format = AV_PIX_FMT_YUV420P;
            dst->width = frame->width;
            dst->height = frame->height;
            if (av_frame_get_buffer(dst, 32) < 0)
            {
                av_frame_free(&dst);
                continue;
            }
            av_frame_copy_props(dst, frame);
            sws_scale(swsCtx_, frame->data, frame->linesize, 0, frame->height,
                      dst->data, dst->linesize);
            frameQueue_->push(dst);
            av_frame_unref(frame);
        }
    }

    av_frame_free(&frame);
    av_packet_free(&pkt);
    LOG_INFO("VideoDecoder thread exited");
}
