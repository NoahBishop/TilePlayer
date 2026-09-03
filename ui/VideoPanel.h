#pragma once

#include <QWidget>
#include <QQueue>
#include <QString>
#include "core/PlayerCore.h"
#include "renderer/VideoRenderer.h"

class VideoRenderer;
namespace Ui
{
    class VideoPanel;
}

class VideoPanel : public QWidget
{
    Q_OBJECT
public:
    explicit VideoPanel(QWidget *parent = nullptr);
    ~VideoPanel() override;

    PlayerCore *playerCore() const { return playerCore_; }
    VideoRenderer *renderer() const { return renderer_; }

    void setControlsVisible(bool visible);
    void disableFullScreenBtnVisable();
    void setSeekBarEnabled(bool enabled);
    void setPlayList(QQueue<QString> &playList);
    void playWithList();

    void Next5Sencond();
    void Previous5Sencond();
    void PlayPauseClick();
    void StopClick();

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;

signals:
    void showFullScreen();

    void openFileRequested();
    void openFolderRequested();

private slots:
    void onPlayPauseClicked();
    void onStopClicked();
    void onFullScreenClicked();
    void onSeekSliderPressed();
    void onSeekSliderReleased();
    void onVolumeChanged(int value);
    void onSpeedChanged(const QString &text);

    void onPositionChanged(int64_t posMs);
    void onDurationChanged(int64_t durMs);
    void onStateChanged(PlayState state);

    void onAspectRatioActionTriggered(QAction *action);

private:
    static QString formatTime(int64_t ms);
    void setUiLocked(bool locked);

    VideoRenderer *renderer_ = nullptr;
    PlayerCore *playerCore_ = nullptr;
    bool seeking_ = false;
    bool uiLocked_ = true;
    VideoRenderer::DisplayMode aspectRatioMode_ = VideoRenderer::DisplayMode::Fit;

    QQueue<QString> playList_;

    Ui::VideoPanel *ui = nullptr;
};
