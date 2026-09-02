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

    // 有音频流返回音频时钟，否则返回外部时钟
    double getMasterClock() const;

    // 返回 videoPts - masterClock（正=视频超前需等待，负=视频落后需丢帧）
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
