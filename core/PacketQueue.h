#pragma once
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>

extern "C"
{
#include <libavcodec/avcodec.h>
}

class PacketQueue
{
public:
    explicit PacketQueue(int maxSize = 1024);
    ~PacketQueue();

    void push(AVPacket *pkt);

    int pop(AVPacket *pkt);

    void flush();

    void abort();

    void reset();

    int size() const;

private:
    int maxSize_;
    std::queue<AVPacket *> queue_;
    mutable std::mutex mutex_;
    std::condition_variable cond_;
    std::atomic<bool> abortFlag_{false};
    bool flushFlag_ = false;
};