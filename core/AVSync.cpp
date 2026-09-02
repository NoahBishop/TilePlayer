#include "core/AVSync.h"

AVSync::AVSync() = default;

void AVSync::setAudioClock(double pts)
{
    std::lock_guard<std::mutex> lock(mutex_);
    audioClock_ = pts;
}

double AVSync::getAudioClock() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return audioClock_;
}

void AVSync::setExternalClock(double pts)
{
    std::lock_guard<std::mutex> lock(mutex_);
    externalClock_ = pts;
}

double AVSync::getExternalClock() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return externalClock_;
}

double AVSync::getMasterClock() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return hasAudio_ ? audioClock_ : externalClock_;
}

double AVSync::getDelay(double videoPts) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    double master = hasAudio_ ? audioClock_ : externalClock_;
    return videoPts - master;
}

void AVSync::setHasAudio(bool has)
{
    std::lock_guard<std::mutex> lock(mutex_);
    hasAudio_ = has;
}

bool AVSync::hasAudio() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return hasAudio_;
}

void AVSync::reset()
{
    std::lock_guard<std::mutex> lock(mutex_);
    audioClock_ = 0.0;
    externalClock_ = 0.0;
}
