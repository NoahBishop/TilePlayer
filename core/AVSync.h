#pragma once
#include <mutex>
#include <cstdint>

class AVSync
{
public:
    AVSync();

    void setAudioClock(double pts);
    double getAudioClock() const;

    void setExternalClock(double pts);
    double getExternalClock() const;

    // if has audio return audio clock, else return extrnal clock
    double getMasterClock() const;

    // return videoPts - masterClock（pos = video frame need wait，neg=drop video frame）
    double getDelay(double videoPts) const;

    void setHasAudio(bool has);
    bool hasAudio() const;

    void reset();

private:
    mutable std::mutex mutex_;
    double audioClock_ = 0.0;
    double externalClock_ = 0.0;
    bool hasAudio_ = false;
};
