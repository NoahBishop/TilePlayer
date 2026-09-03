#include "core/Demuxer.h"
#include "core/PacketQueue.h"
#include "utils/Logger.h"

Demuxer::Demuxer(QObject *parent)
    : QThread(parent)
{
}

Demuxer::~Demuxer()
{
    requestStop();
    wait(3000);
    close();
}

bool Demuxer::open(const QString &filePath)
{
    close();

    int ret = avformat_open_input(&fmtCtx_, filePath.toUtf8().constData(),
                                  nullptr, nullptr);
    if (ret < 0)
    {
        LOG_ERROR("avformat_open_input failed:" << filePath);
        return false;
    }

    ret = avformat_find_stream_info(fmtCtx_, nullptr);
    if (ret < 0)
    {
        LOG_ERROR("avformat_find_stream_info failed");
        close();
        return false;
    }

    for (unsigned i = 0; i < fmtCtx_->nb_streams; ++i)
    {
        auto type = fmtCtx_->streams[i]->codecpar->codec_type;
        if (type == AVMEDIA_TYPE_VIDEO && videoStreamIdx_ < 0)
            videoStreamIdx_ = static_cast<int>(i);
        else if (type == AVMEDIA_TYPE_AUDIO && audioStreamIdx_ < 0)
            audioStreamIdx_ = static_cast<int>(i);
    }

    if (videoStreamIdx_ < 0)
    {
        LOG_ERROR("No video stream found");
        close();
        return false;
    }

    LOG_INFO("Opened:" << filePath
                       << " video=" << videoStreamIdx_
                       << " audio=" << audioStreamIdx_
                       << " duration=" << fmtCtx_->duration / AV_TIME_BASE << "s");
    return true;
}

void Demuxer::close()
{
    if (fmtCtx_)
    {
        avformat_close_input(&fmtCtx_);
        fmtCtx_ = nullptr;
    }
    videoStreamIdx_ = -1;
    audioStreamIdx_ = -1;
}

void Demuxer::setQueues(PacketQueue *videoQ, PacketQueue *audioQ)
{
    videoQueue_ = videoQ;
    audioQueue_ = audioQ;
}

void Demuxer::dump()
{
    LOG_INFO("Demuxer state:");
    LOG_INFO("  stopRequested: " << stopRequested_.load());
    LOG_INFO("  thread running: " << isRunning());

    if (fmtCtx_)
    {
        LOG_INFO("  format context: initialized");
        LOG_INFO("  format name: " << fmtCtx_->iformat->name);
        LOG_INFO("  duration: " << fmtCtx_->duration << " us");
        LOG_INFO("  streams count: " << fmtCtx_->nb_streams);
    }
    else
    {
        LOG_INFO("  format context: null");
    }

    LOG_INFO("  video stream index: " << videoStreamIdx_);
    LOG_INFO("  audio stream index: " << audioStreamIdx_);

    if (videoQueue_)
    {
        LOG_INFO("  video packet queue size: " << (int)videoQueue_->size());
    }
    else
    {
        LOG_INFO("  video packet queue: null");
    }

    if (audioQueue_)
    {
        LOG_INFO("  audio packet queue size: " << (int)audioQueue_->size());
    }
    else
    {
        LOG_INFO("  audio packet queue: null");
    }

    LOG_INFO("  seek requested: " << seekRequested_.load());
    LOG_INFO("  seek position (ms): " << seekPosMs_.load());
}

void Demuxer::requestStop()
{
    stopRequested_.store(true);
    if (videoQueue_)
        videoQueue_->abort();
    if (audioQueue_)
        audioQueue_->abort();
}

void Demuxer::requestSeek(int64_t posMs)
{
    seekPosMs_.store(posMs, std::memory_order_release);
    seekRequested_.store(true);
}

bool Demuxer::seekTo(int64_t posMs)
{
    if (!fmtCtx_)
        return false;

    const int64_t timestamp = av_rescale_q(
        posMs, AVRational{1, 1000}, AVRational{1, AV_TIME_BASE});
    const int ret = avformat_seek_file(fmtCtx_, -1, INT64_MIN, timestamp,
                                       INT64_MAX, AVSEEK_FLAG_BACKWARD);
    seekRequested_.store(false, std::memory_order_release);
    if (ret < 0)
    {
        LOG_ERROR("Demuxer seek failed posMs=" << posMs << " ret=" << ret);
        return false;
    }

    LOG_INFO("Demuxer seek completed posMs=" << posMs);
    return true;
}

void Demuxer::resetStopFlag()
{
    stopRequested_.store(false);
}

void Demuxer::run()
{
    LOG_INFO("Demuxer thread started");
    AVPacket *pkt = av_packet_alloc();
    int videoCount = 0;
    int audioCount = 0;

    while (!stopRequested_.load())
    {
        // handle seek
        if (seekRequested_.load())
        {
            seekRequested_.store(false);
            int64_t ts = seekPosMs_.load(std::memory_order_acquire) * AV_TIME_BASE / 1000;
            LOG_INFO("Demuxer handling seek ts=" << ts);
            av_seek_frame(fmtCtx_, -1, ts, AVSEEK_FLAG_BACKWARD);

            if (videoQueue_)
                videoQueue_->flush();
            if (audioQueue_)
                audioQueue_->flush();
            continue;
        }

        int ret = av_read_frame(fmtCtx_, pkt);
        if (ret < 0)
        {
            // file end or error
            if (ret == AVERROR_EOF)
            {
                LOG_INFO("Demuxer av_read_frame finished"
                         << " videoPackets=" << videoCount
                         << " audioPackets=" << audioCount);
            }
            emit mediaEnded();
            break;
        }

        if (pkt->stream_index == videoStreamIdx_ && videoQueue_)
        {
            videoQueue_->push(pkt);
            ++videoCount;
        }
        else if (pkt->stream_index == audioStreamIdx_ && audioQueue_)
        {
            audioQueue_->push(pkt);
            ++audioCount;
        }

        av_packet_unref(pkt);
    }

    av_packet_free(&pkt);
    LOG_INFO("Demuxer thread exited");
}
