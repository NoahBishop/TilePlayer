#include "core/PlayerCore.h"

#include "core/AVSync.h"
#include "core/AudioDecoder.h"
#include "core/AudioOutput.h"
#include "core/Demuxer.h"
#include "core/FrameQueue.h"
#include "core/PacketQueue.h"
#include "core/VideoDecoder.h"
#include "renderer/VideoRenderer.h"
#include "utils/Logger.h"

#include <algorithm>

extern "C"
{
#include <libavcodec/avcodec.h>
}

PlayerCore::PlayerCore(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<PlayState>("PlayState");

    demuxer_ = new Demuxer(this);
    videoDecoder_ = new VideoDecoder(this);
    audioDecoder_ = new AudioDecoder(this);
    audioOutput_ = new AudioOutput(this);
    sync_ = new AVSync();
    videoPktQueue_ = new PacketQueue();
    audioPktQueue_ = new PacketQueue();
    videoFrameQ_ = new FrameQueue(16);

    renderTimer_ = new QTimer(this);
    renderTimer_->setTimerType(Qt::PreciseTimer);
    connect(renderTimer_, &QTimer::timeout, this, &PlayerCore::onRenderTick);
    resumeTimer_ = new QTimer(this);
    resumeTimer_->setSingleShot(true);
    connect(resumeTimer_, &QTimer::timeout, this, &PlayerCore::onResumeAfterPreroll);
    connect(demuxer_, &Demuxer::mediaEnded, this, &PlayerCore::onDemuxerEnded);
    connect(demuxer_, &Demuxer::errorOccurred, this, &PlayerCore::errorOccurred);
}

PlayerCore::~PlayerCore()
{
    stop();
    cleanup();
    delete sync_;
    delete videoPktQueue_;
    delete audioPktQueue_;
    delete videoFrameQ_;
}

void PlayerCore::releaseCodecContexts()
{
    if (videoCodecCtx_)
    {
        avcodec_free_context(&videoCodecCtx_);
    }
    if (audioCodecCtx_)
    {
        avcodec_free_context(&audioCodecCtx_);
    }
}

void PlayerCore::resetQueues()
{
    videoPktQueue_->flush();
    audioPktQueue_->flush();
    videoFrameQ_->flush();
    videoPktQueue_->reset();
    audioPktQueue_->reset();
    videoFrameQ_->reset();
}

void PlayerCore::cleanup()
{
    renderTimer_->stop();
    if (resumeTimer_)
    {
        resumeTimer_->stop();
    }
    if (demuxer_)
    {
        demuxer_->requestStop();
        if (demuxer_->isRunning())
        {
            demuxer_->wait();
        }
        demuxer_->close();
    }
    if (videoDecoder_)
    {
        videoDecoder_->requestStop();
        if (videoDecoder_->isRunning())
        {
            videoDecoder_->wait();
        }
    }
    if (audioDecoder_)
    {
        audioDecoder_->requestStop();
        if (audioDecoder_->isRunning())
        {
            audioDecoder_->wait();
        }
    }
    if (audioOutput_)
    {
        audioOutput_->stopPlayback();
    }
    releaseCodecContexts();
    resetQueues();
    if (audioOutput_)
    {
        audioOutput_->resetWaits();
        audioOutput_->flushBuffer();
    }
    mediaLoaded_ = false;
}

void PlayerCore::open(const QString &filePath)
{
    stop();
    cleanup();

    state_ = PlayState::Loading;
    emit stateChanged(state_);

    demuxerFinished_ = false;
    seekInProgress_ = false;
    pendingResume_ = false;
    duration_ = 0;
    position_ = 0;
    videoClockBase_ = 0.0;
    videoClock_.invalidate();

    if (!demuxer_->open(filePath))
    {
        state_ = PlayState::Stopped;
        emit stateChanged(state_);
        emit errorOccurred(tr("无法打开媒体文件"));
        return;
    }

    AVFormatContext *fmt = demuxer_->formatContext();
    if (!fmt)
    {
        state_ = PlayState::Stopped;
        emit stateChanged(state_);
        emit errorOccurred(tr("媒体上下文无效"));
        return;
    }

    const int vIdx = demuxer_->videoStreamIndex();
    if (vIdx < 0 || vIdx >= static_cast<int>(fmt->nb_streams))
    {
        state_ = PlayState::Stopped;
        emit stateChanged(state_);
        emit errorOccurred(tr("未找到视频流"));
        return;
    }

    AVStream *vStream = fmt->streams[vIdx];
    const AVCodec *vCodec = avcodec_find_decoder(vStream->codecpar->codec_id);
    if (!vCodec)
    {
        state_ = PlayState::Stopped;
        emit stateChanged(state_);
        emit errorOccurred(tr("未找到视频解码器"));
        return;
    }

    videoCodecCtx_ = avcodec_alloc_context3(vCodec);
    videoCodecCtx_->thread_count = 0;
    videoCodecCtx_->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
    if (!videoCodecCtx_ || avcodec_parameters_to_context(videoCodecCtx_, vStream->codecpar) < 0 ||
        avcodec_open2(videoCodecCtx_, vCodec, nullptr) < 0)
    {
        releaseCodecContexts();
        state_ = PlayState::Stopped;
        emit stateChanged(state_);
        emit errorOccurred(tr("视频解码器初始化失败"));
        return;
    }
    videoTimeBase_ = vStream->time_base;

    bool hasAudio = false;
    const int aIdx = demuxer_->audioStreamIndex();
    if (aIdx >= 0 && aIdx < static_cast<int>(fmt->nb_streams))
    {
        AVStream *aStream = fmt->streams[aIdx];
        const AVCodec *aCodec = avcodec_find_decoder(aStream->codecpar->codec_id);
        if (aCodec)
        {
            audioCodecCtx_ = avcodec_alloc_context3(aCodec);
            if (audioCodecCtx_ && avcodec_parameters_to_context(audioCodecCtx_, aStream->codecpar) >= 0 &&
                avcodec_open2(audioCodecCtx_, aCodec, nullptr) >= 0 &&
                audioOutput_->init(44100, 2))
            {
                audioDecoder_->init(audioCodecCtx_, aStream->time_base, audioPktQueue_, audioOutput_, sync_);
                audioDecoder_->setPlaybackSpeed(playbackSpeed_);
                audioOutput_->setPlaybackSpeed(playbackSpeed_);
                audioOutput_->setClockBase(0.0);
                hasAudio = true;
            }
            else
            {
                avcodec_free_context(&audioCodecCtx_);
            }
        }
    }
    sync_->setHasAudio(hasAudio);
    demuxer_->setQueues(videoPktQueue_, hasAudio ? audioPktQueue_ : nullptr);
    videoDecoder_->init(videoCodecCtx_, videoPktQueue_, videoFrameQ_, videoTimeBase_);

    if (fmt->duration > 0)
    {
        duration_ = fmt->duration / (AV_TIME_BASE / 1000);
    }
    else if (vStream->duration > 0)
    {
        duration_ = static_cast<int64_t>(vStream->duration * av_q2d(vStream->time_base) * 1000.0);
    }
    emit durationChanged(duration_);

    mediaLoaded_ = true;
    state_ = PlayState::Stopped;
    emit stateChanged(state_);
    emit positionChanged(0);
    LOG_INFO("Media opened duration=" << duration_ << "ms hasAudio=" << hasAudio);
}

void PlayerCore::restartPipeline(bool resumePlayback, int64_t positionMs)
{
    demuxer_->resetStopFlag();
    videoDecoder_->resetStopFlag();
    audioDecoder_->resetStopFlag();

    demuxer_->start();
    videoDecoder_->start();
    if (sync_->hasAudio())
    {
        audioDecoder_->start();
        if (resumePlayback)
        {
            audioOutput_->startPlayback();
        }
    }

    if (resumePlayback)
    {
        renderTimer_->start(10);
        videoClock_.restart();
    }
    position_ = positionMs;
    emit positionChanged(position_);
}

void PlayerCore::play()
{
    if (!mediaLoaded_ && !demuxer_->formatContext())
    {
        return;
    }
    if (state_ == PlayState::Playing)
    {
        return;
    }

    const bool resumePlayback = state_ == PlayState::Paused;
    if (state_ == PlayState::Stopped || state_ == PlayState::Loading)
    {
        restartPipeline(true, position_);
    }
    else
    {
        if (sync_->hasAudio())
        {
            if (audioOutputNeedsStart_)
            {
                audioOutput_->startPlayback();
                audioOutputNeedsStart_ = false;
            }
            else
            {
                audioOutput_->resumePlayback();
            }
        }
        renderTimer_->start(10);
        videoClock_.restart();
    }

    if (state_ == PlayState::Paused && sync_->hasAudio())
    {
        audioOutput_->resumePlayback();
    }

    state_ = PlayState::Playing;
    emit stateChanged(state_);
    if (!resumePlayback && !videoClock_.isValid())
    {
        videoClock_.start();
    }
}

void PlayerCore::pause()
{
    if (state_ != PlayState::Playing)
    {
        return;
    }
    renderTimer_->stop();
    videoClock_.invalidate();
    if (sync_->hasAudio())
    {
        audioOutput_->pausePlayback();
    }
    state_ = PlayState::Paused;
    emit stateChanged(state_);
}

void PlayerCore::stop()
{
    renderTimer_->stop();
    if (resumeTimer_)
    {
        resumeTimer_->stop();
    }
    demuxerFinished_ = false;
    seekInProgress_ = false;
    pendingResume_ = false;

    if (demuxer_)
    {
        demuxer_->requestStop();
    }
    if (videoDecoder_)
    {
        videoDecoder_->requestStop();
    }
    if (audioDecoder_)
    {
        audioDecoder_->requestStop();
    }
    if (audioOutput_)
    {
        audioOutput_->abortWaits();
    }

    if (demuxer_ && demuxer_->isRunning())
    {
        demuxer_->wait();
    }
    if (videoDecoder_ && videoDecoder_->isRunning())
    {
        videoDecoder_->wait();
    }
    if (audioDecoder_ && audioDecoder_->isRunning())
    {
        audioDecoder_->wait();
    }

    if (audioOutput_)
    {
        audioOutput_->stopPlayback();
        audioOutput_->resetWaits();
        audioOutput_->flushBuffer();
    }

    resetQueues();
    position_ = 0;
    state_ = PlayState::Stopped;

    emit stateChanged(state_);
    emit positionChanged(position_);
}

void PlayerCore::seek(int64_t positionMs)
{
    LOG_INFO("PlayerCore::seek " << positionMs);
    if (seekInProgress_ || !demuxer_ || !demuxer_->formatContext() || !mediaLoaded_)
    {
        return;
    }

    positionMs = std::clamp(positionMs, int64_t(0), duration_);
    const bool resumePlayback = state_ == PlayState::Playing;
    seekInProgress_ = true;

    renderTimer_->stop();
    if (demuxer_)
        demuxer_->requestStop();
    if (videoDecoder_)
        videoDecoder_->requestStop();
    if (audioDecoder_)
        audioDecoder_->requestStop();
    if (audioOutput_)
        audioOutput_->abortWaits();

    if (demuxer_ && demuxer_->isRunning())
        demuxer_->wait();
    if (videoDecoder_ && videoDecoder_->isRunning())
        videoDecoder_->wait();
    if (audioDecoder_ && audioDecoder_->isRunning())
        audioDecoder_->wait();

    if (audioOutput_)
    {
        audioOutput_->resetPlayback(false);
        audioOutput_->resetWaits();
    }
    resetQueues();

    if (videoCodecCtx_)
        avcodec_flush_buffers(videoCodecCtx_);
    if (audioCodecCtx_)
        avcodec_flush_buffers(audioCodecCtx_);
    sync_->reset();

    demuxerFinished_ = false;
    videoClockBase_ = positionMs / 1000.0;
    videoDecoder_->setSeekTarget(positionMs / 1000.0);
    if (sync_->hasAudio())
    {
        audioDecoder_->setSeekTarget(positionMs / 1000.0);
        audioOutput_->setClockBase(positionMs / 1000.0);
    }

    if (!demuxer_->seekTo(positionMs))
    {
        seekInProgress_ = false;
        state_ = PlayState::Stopped;
        emit stateChanged(state_);
        emit errorOccurred(tr("无法跳转到指定位置"));
        return;
    }

    restartPipeline(resumePlayback, positionMs);
    if (!resumePlayback)
    {
        renderTimer_->stop();
    }
    else if (sync_->hasAudio())
    {
        pendingResume_ = true;
        resumeTimer_->start(80);
    }
    seekInProgress_ = false;

    // Only in Paused state need tell
    // in play() func call audioOutput start
    if (state_ == PlayState::Paused)
    {
        audioOutputNeedsStart_ = true;
    }
}

void PlayerCore::setPlaybackSpeed(double speed)
{
    playbackSpeed_ = std::clamp(speed, 0.25, 4.0);
    if (audioDecoder_)
    {
        audioDecoder_->setPlaybackSpeed(playbackSpeed_);
    }
    if (audioOutput_)
    {
        audioOutput_->setPlaybackSpeed(playbackSpeed_);
    }
}

void PlayerCore::setVolume(float volume)
{
    if (audioOutput_)
    {
        audioOutput_->setVolume(volume);
    }
}

void PlayerCore::setMute(bool mute)
{
    if (audioOutput_)
    {
        audioOutput_->setMute(mute);
    }
}

void PlayerCore::setVideoRenderer(VideoRenderer *renderer)
{
    renderer_ = renderer;
}

int64_t PlayerCore::duration() const
{
    return duration_;
}

int64_t PlayerCore::position() const
{
    return position_;
}

PlayState PlayerCore::state() const
{
    return state_;
}

void PlayerCore::onRenderTick()
{
    if (!renderer_ || !videoFrameQ_)
    {
        return;
    }

    AVFrame *frame = videoFrameQ_->peek();
    if (!frame)
    {
        if (demuxerFinished_ && videoPktQueue_->size() == 0 && videoFrameQ_->size() == 0)
        {
            renderTimer_->stop();
            state_ = PlayState::Stopped;
            renderer_->cleanScreen();
            emit stateChanged(state_);
            emit mediaEnded();
        }
        return;
    }

    const double clockPts = sync_->hasAudio()
                                ? audioOutput_->clock()
                                : videoClockBase_ + (videoClock_.isValid() ? videoClock_.elapsed() / 1000.0 * playbackSpeed_ : 0.0);

    double framePts = 0.0;
    if (frame->pts != AV_NOPTS_VALUE)
    {
        framePts = frame->pts * av_q2d(videoTimeBase_);
    }

    if (framePts > clockPts + 0.05)
    {
        return;
    }

    if (framePts < clockPts - 0.5)
    {
        videoFrameQ_->pop();
        return;
    }

    renderer_->updateFrame(frame);
    videoFrameQ_->pop();

    const double currentPts = sync_->hasAudio() ? audioOutput_->clock() : framePts;
    position_ = std::clamp(static_cast<int64_t>(currentPts * 1000.0), int64_t(0), duration_);
    emit positionChanged(position_);
}

void PlayerCore::onDemuxerEnded()
{
    demuxerFinished_ = true;
}

void PlayerCore::onResumeAfterPreroll()
{
    if (!pendingResume_ || state_ != PlayState::Playing)
    {
        pendingResume_ = false;
        return;
    }
    pendingResume_ = false;
    videoClock_.restart();
    renderTimer_->start(10);
}
