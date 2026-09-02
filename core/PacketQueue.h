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
    explicit PacketQueue(int maxSize = 4096);
    ~PacketQueue();

    // 拷贝 pkt 数据入队（队列满时阻塞）
    void push(AVPacket *pkt);

    // 出队: 0=成功, -1=终止, 1=flush信号
    int pop(AVPacket *pkt);

    // 清空队列并发送 flush 信号（唤醒阻塞的 pop）
    void flush();

    // 终止（唤醒所有阻塞）
    void abort();

    // 重置标志，用于重新播放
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