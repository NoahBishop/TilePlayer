#pragma once
#include <QIODevice>
#include <QByteArray>
#include <mutex>
#include <condition_variable>
#include <atomic>

class QAudioSink;

class AudioOutput : public QIODevice
{
    Q_OBJECT
public:
    explicit AudioOutput(QObject *parent = nullptr);
    ~AudioOutput() override;

    bool init(int sampleRate, int channels);
    void startPlayback();
    void pausePlayback();
    void resumePlayback();
    void resetPlayback(bool resume);
    void stopPlayback();

    void applyVolume();

    // write PCM date (decodec thread call)
    qint64 writeData(const char *data, qint64 len) override;

    // read PCM date (sink thread call)
    qint64 readData(char *data, qint64 maxlen) override;
    qint64 bytesAvailable() const override;
    bool isSequential() const override { return true; }

    void setVolume(float vol);
    void setMute(bool mute);
    void flushBuffer();
    void abortWaits();
    void resetWaits();
    int sampleRate() const { return sampleRate_; }
    int channelCount() const { return channelCount_; }
    void setClockBase(double pts);
    void setPlaybackSpeed(double speed);
    double clock() const;
    int bufferedBytes() const;

    void dump();

private:
    QAudioSink *sink_ = nullptr;
    QByteArray buffer_;
    mutable std::mutex mutex_;
    std::condition_variable cond_;
    float volume_ = 1.0f;
    bool muted_ = false;
    int sampleRate_ = 44100;
    int channelCount_ = 2;
    bool abortWaits_ = false;
    std::atomic<double> clockBasePts_{0.0};
    std::atomic<qint64> processedBaseUs_{0};
    std::atomic<double> playbackSpeed_{1.0};
    static constexpr int kMaxBufferSize = 256 * 1024;
};
