#include "core/AudioOutput.h"
#include "utils/Logger.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QMediaDevices>
#include <algorithm>
#include <cstring>

AudioOutput::AudioOutput(QObject *parent)
    : QIODevice(parent)
{
    open(QIODevice::ReadOnly);
}

AudioOutput::~AudioOutput()
{
    stopPlayback();
}

bool AudioOutput::init(int sampleRate, int channels)
{
    stopPlayback();
    resetWaits();

    QAudioFormat format;
    format.setSampleRate(sampleRate);
    format.setChannelCount(channels);
    format.setSampleFormat(QAudioFormat::Int16);

    QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (!device.isFormatSupported(format))
    {
        format = device.preferredFormat();
        format.setSampleFormat(QAudioFormat::Int16);
        if (!device.isFormatSupported(format) || format.channelCount() != 2)
        {
            LOG_ERROR("No compatible stereo Int16 audio format");
            return false;
        }
    }

    sink_ = new QAudioSink(device, format, this);
    sampleRate_ = format.sampleRate();
    channelCount_ = format.channelCount();
    sink_->setBufferSize(sampleRate_ * channelCount_ * 2 * 2);
    applyVolume();
    LOG_INFO("AudioOutput init " << sampleRate_ << "Hz " << channelCount_ << "ch");
    return true;
}

void AudioOutput::startPlayback()
{
    if (!sink_)
        return;
    sink_->start(this);
    processedBaseUs_.store(sink_->processedUSecs(), std::memory_order_release);
}

void AudioOutput::pausePlayback()
{
    if (sink_)
        sink_->suspend();
}

void AudioOutput::resumePlayback()
{
    if (sink_)
        sink_->resume();
}

void AudioOutput::resetPlayback(bool resume)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        buffer_.clear();
    }
    if (!sink_)
        return;

    sink_->suspend();
    sink_->stop();
    sink_->reset();
    processedBaseUs_.store(sink_->processedUSecs(), std::memory_order_release);
    if (resume)
    {
        applyVolume();
        sink_->start(this);
    }
}

void AudioOutput::stopPlayback()
{
    if (!sink_)
        return;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        abortWaits_ = true;
        buffer_.clear();
        cond_.notify_all();
    }

    sink_->suspend();
    sink_->reset();
    delete sink_;
    sink_ = nullptr;
}

void AudioOutput::applyVolume()
{
    if (sink_)
    {
        qreal vol = muted_ ? 0.0 : static_cast<qreal>(volume_);
        sink_->setVolume(vol);
    }
}

qint64 AudioOutput::writeData(const char *data, qint64 len)
{
    std::unique_lock<std::mutex> lock(mutex_);
    cond_.wait(lock, [this, len]
               { return abortWaits_ || buffer_.size() + len <= kMaxBufferSize; });
    if (abortWaits_)
        return 0;

    buffer_.append(data, static_cast<int>(len));
    return len;
}

qint64 AudioOutput::readData(char *data, qint64 maxlen)
{
    std::lock_guard<std::mutex> lock(mutex_);

    if (buffer_.isEmpty())
    {
        std::memset(data, 0, static_cast<size_t>(maxlen));
        return maxlen;
    }

    const qint64 readLen = std::min(maxlen, static_cast<qint64>(buffer_.size()));
    std::memcpy(data, buffer_.constData(), static_cast<size_t>(readLen));
    buffer_.remove(0, static_cast<int>(readLen));

    if (readLen < maxlen)
    {
        std::memset(data + readLen, 0, static_cast<size_t>(maxlen - readLen));
    }

    cond_.notify_all();
    return maxlen;
}

qint64 AudioOutput::bytesAvailable() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return buffer_.size() + QIODevice::bytesAvailable();
}

void AudioOutput::setVolume(float vol)
{
    volume_ = std::clamp(vol, 0.0f, 1.0f);
    applyVolume();
}

void AudioOutput::setMute(bool mute)
{
    muted_ = mute;
    applyVolume();
}

void AudioOutput::flushBuffer()
{
    std::lock_guard<std::mutex> lock(mutex_);
    buffer_.clear();
    cond_.notify_all();
}

void AudioOutput::abortWaits()
{
    std::lock_guard<std::mutex> lock(mutex_);
    abortWaits_ = true;
    cond_.notify_all();
}

void AudioOutput::resetWaits()
{
    std::lock_guard<std::mutex> lock(mutex_);
    abortWaits_ = false;
}

void AudioOutput::setClockBase(double pts)
{
    clockBasePts_.store(pts, std::memory_order_release);
}

void AudioOutput::setPlaybackSpeed(double speed)
{
    playbackSpeed_.store(std::clamp(speed, 0.25, 4.0), std::memory_order_release);
}

double AudioOutput::clock() const
{
    const double base = clockBasePts_.load(std::memory_order_acquire);
    if (!sink_)
        return base;

    const qint64 processed = sink_->processedUSecs();
    const qint64 start = processedBaseUs_.load(std::memory_order_acquire);
    const qint64 elapsed = std::max<qint64>(0, processed - start);
    return base + (static_cast<double>(elapsed) / 1000000.0) *
                      playbackSpeed_.load(std::memory_order_acquire);
}

int AudioOutput::bufferedBytes() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return buffer_.size();
}

void AudioOutput::dump()
{
    LOG_INFO("AudioOutput sink=" << (sink_ ? "yes" : "no")
                                 << " rate=" << sampleRate_
                                 << " ch=" << channelCount_
                                 << " volume=" << volume_
                                 << " mute=" << muted_);
}
