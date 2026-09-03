#include "core/PacketQueue.h"
#include "utils/Logger.h"

PacketQueue::PacketQueue(int maxSize)
    : maxSize_(maxSize)
{
}

PacketQueue::~PacketQueue()
{
    flush();
}

void PacketQueue::push(AVPacket *pkt)
{
    AVPacket *copy = av_packet_alloc();
    if (!copy || av_packet_ref(copy, pkt) < 0)
    {
        av_packet_free(&copy);
        return;
    }

    std::unique_lock<std::mutex> lock(mutex_);
    cond_.wait(lock, [this]
               { return static_cast<int>(queue_.size()) < maxSize_ || abortFlag_.load(); });

    if (abortFlag_.load())
    {
        av_packet_free(&copy);
        return;
    }

    queue_.push(copy);
    cond_.notify_one();
}

int PacketQueue::pop(AVPacket *pkt)
{
    std::unique_lock<std::mutex> lock(mutex_);
    cond_.wait(lock, [this]
               { return !queue_.empty() || abortFlag_.load() || flushFlag_; });

    if (abortFlag_.load())
        return -1;

    if (flushFlag_)
    {
        flushFlag_ = false;
        return 1;
    }

    AVPacket *front = queue_.front();
    queue_.pop();
    av_packet_move_ref(pkt, front);
    av_packet_free(&front);

    cond_.notify_one();

    return 0;
}

void PacketQueue::flush()
{
    std::lock_guard<std::mutex> lock(mutex_);
    while (!queue_.empty())
    {
        AVPacket *pkt = queue_.front();
        queue_.pop();
        av_packet_free(&pkt);
    }
    flushFlag_ = true;
    cond_.notify_all();
}

void PacketQueue::abort()
{
    abortFlag_.store(true);
    cond_.notify_all();
}

void PacketQueue::reset()
{
    abortFlag_.store(false);
    flushFlag_ = false;
}

int PacketQueue::size() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<int>(queue_.size());
}