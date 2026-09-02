#include "core/FrameQueue.h"

FrameQueue::FrameQueue(int maxSize)
    : maxSize_(maxSize)
{
}

FrameQueue::~FrameQueue()
{
    flush();
}

void FrameQueue::push(AVFrame *frame)
{
    std::unique_lock<std::mutex> lock(mutex_);
    cond_.wait(lock, [this]
               { return static_cast<int>(queue_.size()) < maxSize_ || abortFlag_.load(); });
    if (abortFlag_.load())
    {
        av_frame_free(&frame);
        return;
    }
    queue_.push(frame);
    cond_.notify_one();
}

AVFrame *FrameQueue::peek()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty())
        return nullptr;
    return queue_.front();
}

void FrameQueue::pop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty())
        return;
    AVFrame *frame = queue_.front();
    queue_.pop();
    av_frame_free(&frame);
    cond_.notify_one();
}

void FrameQueue::flush()
{
    std::lock_guard<std::mutex> lock(mutex_);
    while (!queue_.empty())
    {
        AVFrame *frame = queue_.front();
        queue_.pop();
        av_frame_free(&frame);
    }
    cond_.notify_all();
}

void FrameQueue::abort()
{
    abortFlag_.store(true);
    cond_.notify_all();
}

void FrameQueue::reset()
{
    abortFlag_.store(false);
}

int FrameQueue::size() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<int>(queue_.size());
}
