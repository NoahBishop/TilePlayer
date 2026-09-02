#pragma once
#include <QThread>
#include <atomic>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
}

class PacketQueue;
class AudioOutput;
class AVSync;

class AudioDecoder : public QThread
{
    Q_OBJECT
public:
    explicit AudioDecoder(QObject *parent = nullptr);
    ~AudioDecoder() override;

    void init(AVCodecContext *codecCtx,
              AVRational timeBase,
              PacketQueue *pktQueue,
              AudioOutput *audioOut,
              AVSync *sync);

    void requestStop();
    void resetStopFlag();
    void setPlaybackSpeed(double speed);
    void setSeekTarget(double seconds);

    void dump();

protected:
    void run() override;

private:
    AVCodecContext *codecCtx_ = nullptr;
    AVRational timeBase_ = {1, 1};
    PacketQueue *pktQueue_ = nullptr;
    AudioOutput *audioOut_ = nullptr;
    AVSync *sync_ = nullptr;
    SwrContext *swrCtx_ = nullptr;

    std::atomic<bool> stopRequested_{false};
    std::atomic<double> playbackSpeed_{1.0};
    std::atomic<double> seekTarget_{-1.0};
};
