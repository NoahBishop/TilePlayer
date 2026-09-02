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

    // 入队（取得所有权）
    void push(AVFrame *frame);

    // 查看队头（不移除，不转移所有权）
    AVFrame *peek();

    // 移除并释放队头
    void pop();

    // 清空所有帧
    void flush();

    // 终止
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
