#pragma once
#include <QThread>
#include <QString>
#include <atomic>

extern "C"
{
#include <libavformat/avformat.h>
}

class PacketQueue;

class Demuxer : public QThread
{
    Q_OBJECT
public:
    explicit Demuxer(QObject *parent = nullptr);
    ~Demuxer() override;

    // 打开文件（在主线程调用，不启动线程）
    bool open(const QString &filePath);
    void close();

    void requestStop();
    void requestSeek(int64_t posMs);
    bool seekTo(int64_t posMs);
    void resetStopFlag();

    int videoStreamIndex() const { return videoStreamIdx_; }
    int audioStreamIndex() const { return audioStreamIdx_; }
    AVFormatContext *formatContext() const { return fmtCtx_; }

    void setQueues(PacketQueue *videoQ, PacketQueue *audioQ);

    void dump();

signals:
    void mediaEnded();
    void errorOccurred(const QString &error);

protected:
    void run() override;

private:
    AVFormatContext *fmtCtx_ = nullptr;
    int videoStreamIdx_ = -1;
    int audioStreamIdx_ = -1;

    PacketQueue *videoQueue_ = nullptr;
    PacketQueue *audioQueue_ = nullptr;

    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> seekRequested_{false};
    std::atomic<int64_t> seekPosMs_{0};
};
