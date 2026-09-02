#include "core/AudioDecoder.h"
#include "core/PacketQueue.h"
#include "core/AudioOutput.h"
#include "core/AVSync.h"
#include "utils/Logger.h"

#include <algorithm>

extern "C"
{
#include <libavutil/opt.h>
#include <libavutil/channel_layout.h>
#include <libavutil/frame.h>
}

AudioDecoder::AudioDecoder(QObject *parent)
    : QThread(parent)
{
}

AudioDecoder::~AudioDecoder()
{
    requestStop();
    wait(3000);
    if (swrCtx_)
        swr_free(&swrCtx_);
}

void AudioDecoder::setPlaybackSpeed(double speed)
{
    playbackSpeed_.store(std::clamp(speed, 0.25, 4.0), std::memory_order_release);
}

void AudioDecoder::setSeekTarget(double seconds)
{
    seekTarget_.store(seconds, std::memory_order_release);
}

void AudioDecoder::dump()
{
    LOG_INFO("AudioDecoder state:");
    LOG_INFO("  stopRequested: " << stopRequested_.load());
    LOG_INFO("  thread running: " << isRunning());
    LOG_INFO("  codec context: " << (codecCtx_ ? "initialized" : "null"));
    LOG_INFO("  swr context: " << (swrCtx_ ? "initialized" : "null"));
    LOG_INFO("  packet queue: " << (pktQueue_ ? "initialized" : "null"));
    LOG_INFO("  audio output: " << (audioOut_ ? "initialized" : "null"));
    LOG_INFO("  av sync: " << (sync_ ? "initialized" : "null"));
    LOG_INFO("  playback speed: " << playbackSpeed_.load());
    LOG_INFO("  seek target: " << seekTarget_.load());
}

void AudioDecoder::init(AVCodecContext *codecCtx,
                        AVRational timeBase,
                        PacketQueue *pktQueue,
                        AudioOutput *audioOut,
                        AVSync *sync)
{
    codecCtx_ = codecCtx;
    timeBase_ = timeBase;
    pktQueue_ = pktQueue;
    audioOut_ = audioOut;
    sync_ = sync;

    if (swrCtx_)
        swr_free(&swrCtx_);
    swrCtx_ = nullptr;
}

void AudioDecoder::requestStop()
{
    stopRequested_.store(true);
    if (pktQueue_)
        pktQueue_->abort();
}

void AudioDecoder::resetStopFlag()
{
    stopRequested_.store(false);
}

void AudioDecoder::run()
{
    LOG_INFO("AudioDecoder thread started sampleRate=" << audioOut_->sampleRate()
                                                       << " channels=" << audioOut_->channelCount());
    AVPacket *pkt = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();

    int outChannels = audioOut_->channelCount();
    int deviceSampleRate = audioOut_->sampleRate();
    int outSampleRate = deviceSampleRate;
    int maxSamples = 19200;
    uint8_t *outBuf = nullptr;
    av_samples_alloc(&outBuf, nullptr, outChannels, maxSamples, AV_SAMPLE_FMT_S16, 1);

    auto rebuildResampler = [&]()
    {
        if (swrCtx_)
            swr_free(&swrCtx_);
        AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_STEREO;
        if (swr_alloc_set_opts2(&swrCtx_,
                                &outLayout, AV_SAMPLE_FMT_S16, outSampleRate,
                                &codecCtx_->ch_layout, codecCtx_->sample_fmt,
                                codecCtx_->sample_rate, 0, nullptr) < 0 ||
            !swrCtx_ || swr_init(swrCtx_) < 0)
        {
            swr_free(&swrCtx_);
            return false;
        }
        return true;
    };

    double appliedSpeed = 0.0;
    double discardBefore = seekTarget_.load(std::memory_order_acquire);

    while (!stopRequested_.load())
    {
        const double requestedSpeed = playbackSpeed_.load(std::memory_order_acquire);
        if (requestedSpeed != appliedSpeed)
        {
            outSampleRate = std::clamp(static_cast<int>(deviceSampleRate / requestedSpeed),
                                       11025, 176400);
            rebuildResampler();
            appliedSpeed = requestedSpeed;
        }

        int ret = pktQueue_->pop(pkt);
        if (ret == -1)
            break;
        if (ret == 1)
        {
            avcodec_flush_buffers(codecCtx_);
            if (swrCtx_)
                swr_close(swrCtx_);
            if (swrCtx_)
                swr_init(swrCtx_);
            audioOut_->flushBuffer();
            sync_->reset();
            discardBefore = seekTarget_.load(std::memory_order_acquire);
            continue;
        }

        ret = avcodec_send_packet(codecCtx_, pkt);
        av_packet_unref(pkt);
        if (ret < 0)
        {
            LOG_WARN("AudioDecoder avcodec_send_packet failed ret=" << ret);
            continue;
        }

        while (!stopRequested_.load())
        {
            ret = avcodec_receive_frame(codecCtx_, frame);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
                break;
            if (ret < 0)
            {
                LOG_WARN("AudioDecoder avcodec_receive_frame failed ret=" << ret);
                break;
            }

            const int64_t ts = frame->pts != AV_NOPTS_VALUE
                                   ? frame->pts
                                   : frame->best_effort_timestamp;
            if (ts != AV_NOPTS_VALUE)
            {
                const double pts = ts * av_q2d(timeBase_);
                const double duration = static_cast<double>(frame->nb_samples) / codecCtx_->sample_rate;

                if (discardBefore >= 0.0 && pts + duration <= discardBefore)
                {
                    av_frame_unref(frame);
                    continue;
                }

                if (discardBefore >= 0.0 && pts >= discardBefore)
                {
                    seekTarget_.store(-1.0, std::memory_order_release);
                    discardBefore = -1.0;
                }

                sync_->setAudioClock(pts + duration);
            }

            if (swrCtx_)
            {
                const int requiredSamples = static_cast<int>(av_rescale_rnd(
                    swr_get_delay(swrCtx_, codecCtx_->sample_rate) + frame->nb_samples,
                    outSampleRate, codecCtx_->sample_rate, AV_ROUND_UP));
                if (requiredSamples > maxSamples)
                {
                    av_frame_unref(frame);
                    continue;
                }

                const int outSamples = swr_convert(swrCtx_,
                                                   &outBuf, maxSamples,
                                                   const_cast<const uint8_t **>(frame->extended_data),
                                                   frame->nb_samples);
                if (outSamples > 0)
                {
                    const int dataSize = outSamples * outChannels * 2;
                    audioOut_->writeData(reinterpret_cast<const char *>(outBuf), dataSize);
                }
                else
                {
                    LOG_WARN("AudioDecoder swr_convert returned " << outSamples);
                }
            }
            else
            {
                LOG_WARN("AudioDecoder swrCtx_ is null");
            }

            av_frame_unref(frame);
        }
    }

    av_freep(&outBuf);
    av_frame_free(&frame);
    av_packet_free(&pkt);
    if (swrCtx_)
        swr_free(&swrCtx_);
    LOG_INFO("AudioDecoder thread exited");
}
