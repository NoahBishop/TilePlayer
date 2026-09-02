#pragma once

#include <QObject>
#include <QElapsedTimer>
#include <QTimer>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavutil/rational.h>
}

class Demuxer;
class VideoDecoder;
class AudioDecoder;
class AudioOutput;
class AVSync;
class PacketQueue;
class FrameQueue;
class VideoRenderer;

enum class PlayState
{
    Loading,
    Stopped,
    Playing,
    Paused
};
Q_DECLARE_METATYPE(PlayState)

class PlayerCore : public QObject
{
    Q_OBJECT
public:
    explicit PlayerCore(QObject *parent = nullptr);
    ~PlayerCore() override;

    void open(const QString &filePath);
    void play();
    void pause();
    void stop();
    void seek(int64_t positionMs);
    void setPlaybackSpeed(double speed);
    void setVolume(float volume);
    void setMute(bool mute);
    void setVideoRenderer(VideoRenderer *renderer);

    int64_t duration() const;
    int64_t position() const;
    PlayState state() const;

signals:
    void positionChanged(int64_t positionMs);
    void durationChanged(int64_t durationMs);
    void stateChanged(PlayState state);
    void mediaEnded();
    void errorOccurred(const QString &error);

private slots:
    void onRenderTick();
    void onDemuxerEnded();
    void onResumeAfterPreroll();

private:
    void cleanup();
    void releaseCodecContexts();
    void resetQueues();
    void restartPipeline(bool resumePlayback, int64_t positionMs);

    Demuxer *demuxer_ = nullptr;
    VideoDecoder *videoDecoder_ = nullptr;
    AudioDecoder *audioDecoder_ = nullptr;
    AudioOutput *audioOutput_ = nullptr;
    AVSync *sync_ = nullptr;
    PacketQueue *videoPktQueue_ = nullptr;
    PacketQueue *audioPktQueue_ = nullptr;
    FrameQueue *videoFrameQ_ = nullptr;
    VideoRenderer *renderer_ = nullptr;

    AVCodecContext *videoCodecCtx_ = nullptr;
    AVCodecContext *audioCodecCtx_ = nullptr;

    QTimer *renderTimer_ = nullptr;
    QTimer *resumeTimer_ = nullptr;
    PlayState state_ = PlayState::Stopped;
    int64_t duration_ = 0;
    int64_t position_ = 0;
    double playbackSpeed_ = 1.0;
    AVRational videoTimeBase_ = {1, 1};
    bool mediaLoaded_ = false;
    bool demuxerFinished_ = false;
    bool seekInProgress_ = false;
    QElapsedTimer videoClock_;
    double videoClockBase_ = 0.0;
    bool pendingResume_ = false;
    bool audioOutputNeedsStart_ = false;
};
