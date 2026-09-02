#pragma once
#include <QThread>
#include <atomic>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
}

class PacketQueue;
class FrameQueue;

class VideoDecoder : public QThread
{
    Q_OBJECT
public:
    explicit VideoDecoder(QObject *parent = nullptr);
    ~VideoDecoder() override;

    void init(AVCodecContext *codecCtx,
              PacketQueue *pktQueue,
              FrameQueue *frameQueue,
              AVRational timeBase);

    void requestStop();
    void resetStopFlag();
    void setSeekTarget(double seconds);

    void dump();
protected:
    void run() override;

private:
    AVCodecContext *codecCtx_ = nullptr;
    PacketQueue *pktQueue_ = nullptr;
    FrameQueue *frameQueue_ = nullptr;
    AVRational timeBase_ = {1, 1};

    std::atomic<bool> stopRequested_{false};
    std::atomic<double> seekTarget_{-1.0};
    SwsContext *swsCtx_ = nullptr;
};
