#pragma once
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>

extern "C"
{
#include <libavutil/frame.h>
}

class FrameQueue
{
public:
    explicit FrameQueue(int maxSize = 16);
    ~FrameQueue();

    void push(AVFrame *frame);

    AVFrame *peek();

    void pop();

    void flush();

    void abort();

    void reset();
    int size() const;

private:
    std::queue<AVFrame *> queue_;
    int maxSize_;
    mutable std::mutex mutex_;
    std::condition_variable cond_;
    std::atomic<bool> abortFlag_{false};
};
