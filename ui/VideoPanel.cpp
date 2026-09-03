#include "ui/VideoPanel.h"

#include "ui_VideoPanel.h"
#include "core/PlayerCore.h"
#include "renderer/VideoRenderer.h"
#include "utils/Logger.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>
#include <QMenu>
#include <QContextMenuEvent>
#include <QActionGroup>

VideoPanel::VideoPanel(QWidget *parent)
    : QWidget(parent), ui(new Ui::VideoPanel)
{
    ui->setupUi(this);

    playerCore_ = new PlayerCore(this);
    renderer_ = new VideoRenderer(this);
    playerCore_->setVideoRenderer(renderer_);

    auto *videoLayout = new QVBoxLayout(ui->videoContainer);
    videoLayout->setContentsMargins(0, 0, 0, 0);
    videoLayout->addWidget(renderer_);

    ui->seekSlider->setRange(0, 0);
    ui->seekSlider->setSingleStep(1000);
    ui->volumeSlider->setValue(100);
    ui->playPauseBtn->setIcon(QIcon(":/icons/play.png"));

    connect(ui->playPauseBtn, &QPushButton::clicked, this, &VideoPanel::onPlayPauseClicked);
    connect(ui->stopBtn, &QPushButton::clicked, this, &VideoPanel::onStopClicked);
    connect(ui->fullScreenBtn, &QPushButton::clicked, this, &VideoPanel::onFullScreenClicked);
    connect(ui->seekSlider, &QSlider::sliderPressed, this, &VideoPanel::onSeekSliderPressed);
    connect(ui->seekSlider, &QSlider::sliderReleased, this, &VideoPanel::onSeekSliderReleased);
    connect(ui->volumeSlider, &QSlider::valueChanged, this, &VideoPanel::onVolumeChanged);
    connect(ui->speedCombo, &QComboBox::currentTextChanged, this, &VideoPanel::onSpeedChanged);
    // TODO: not implement
    ui->speedCombo->hide();

    connect(playerCore_, &PlayerCore::positionChanged, this, &VideoPanel::onPositionChanged);
    connect(playerCore_, &PlayerCore::durationChanged, this, &VideoPanel::onDurationChanged);
    connect(playerCore_, &PlayerCore::stateChanged, this, &VideoPanel::onStateChanged);
    connect(playerCore_, &PlayerCore::mediaEnded, this, [this]
            {
                setUiLocked(true);
                if (renderer_)
                    renderer_->cleanScreen();

                playWithList(); });

    setUiLocked(true);
}

VideoPanel::~VideoPanel()
{
    disconnect(playerCore_, nullptr, this, nullptr);
}

void VideoPanel::setControlsVisible(bool visible)
{
    ui->controlBar->setVisible(visible);
}

void VideoPanel::disableFullScreenBtnVisable()
{
    ui->fullScreenBtn->hide();
}

void VideoPanel::setSeekBarEnabled(bool enabled)
{
    ui->seekSlider->setEnabled(enabled);
}

void VideoPanel::setPlayList(QQueue<QString> &playList)
{
    playList_ = playList;
}

void VideoPanel::playWithList()
{
    // play next video
    if (!playList_.empty())
    {
        QString path = playList_.dequeue();

        if (!path.isEmpty())
        {
            playerCore_->open(path);
            playerCore_->play();
        }
    }
}

void VideoPanel::setUiLocked(bool locked)
{
    uiLocked_ = locked;
    const bool enabled = !locked;

    ui->playPauseBtn->setEnabled(enabled);
    ui->stopBtn->setEnabled(enabled);
    ui->seekSlider->setEnabled(enabled);
    ui->timeLabel->setEnabled(enabled);
    ui->volumeSlider->setEnabled(enabled);
    ui->speedCombo->setEnabled(enabled);
    ui->fullScreenBtn->setEnabled(true);

    if (locked)
    {
        seeking_ = false;
        ui->seekSlider->setRange(0, 0);
        ui->seekSlider->setValue(0);
        ui->timeLabel->setText("00:00 / 00:00");
    }
}

void VideoPanel::Next5Sencond()
{
    if (playerCore_->state() == PlayState::Stopped || playerCore_->state() == PlayState::Loading)
    {
        return;
    }
    if (!seeking_)
    {
        playerCore_->seek(ui->seekSlider->value() + 5000);
    }
}

void VideoPanel::Previous5Sencond()
{
    if (playerCore_->state() == PlayState::Stopped || playerCore_->state() == PlayState::Loading)
    {
        return;
    }
    if (!seeking_)
    {
        playerCore_->seek(ui->seekSlider->value() - 5000);
    }
}

void VideoPanel::PlayPauseClick()
{
    if (playerCore_->state() == PlayState::Stopped || playerCore_->state() == PlayState::Loading)
    {
        return;
    }
    onPlayPauseClicked();
}

void VideoPanel::StopClick()
{
    if (playerCore_->state() == PlayState::Stopped)
    {
        return;
    }
    onStopClicked();
}

void VideoPanel::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu menu(this);
    QAction *openFileAction = menu.addAction(tr("Open Video"));
    QAction *openFolderAction = menu.addAction(tr("Open Folder"));

    connect(openFileAction, &QAction::triggered, this, [this]()
            { emit openFileRequested(); });
    connect(openFolderAction, &QAction::triggered, this, [this]()
            { emit openFolderRequested(); });

    menu.addSeparator();
    QMenu *aspectMenu = menu.addMenu(tr("Aspect Ratio"));

    QActionGroup *aspectGroup = new QActionGroup(this);
    aspectGroup->setExclusive(true);

    QAction *stretchAction = aspectMenu->addAction(tr("Stretch"));
    stretchAction->setCheckable(true);
    stretchAction->setData(0);
    aspectGroup->addAction(stretchAction);

    QAction *FitAction = aspectMenu->addAction(tr("Fit"));
    FitAction->setCheckable(true);
    FitAction->setData(1);
    aspectGroup->addAction(FitAction);

    QAction *cropAction = aspectMenu->addAction(tr("Crop"));
    cropAction->setCheckable(true);
    cropAction->setData(2);
    aspectGroup->addAction(cropAction);

    if (aspectRatioMode_ == VideoRenderer::DisplayMode::Stretch)
    {
        stretchAction->setChecked(true);
    }
    else if (aspectRatioMode_ == VideoRenderer::DisplayMode::Fit)
    {
        FitAction->setChecked(true);
    }
    else if (aspectRatioMode_ == VideoRenderer::DisplayMode::Crop)
    {
        cropAction->setChecked(true);
    }

    connect(aspectGroup, &QActionGroup::triggered,
            this, &VideoPanel::onAspectRatioActionTriggered);

    menu.exec(event->globalPos());
}

void VideoPanel::onPlayPauseClicked()
{
    if (playerCore_->state() == PlayState::Playing)
    {
        playerCore_->pause();
    }
    else
    {
        playerCore_->play();
    }
}

void VideoPanel::onStopClicked()
{
    playerCore_->stop();
    setUiLocked(true);
    if (renderer_)
        renderer_->cleanScreen();

    playList_.clear();
}

void VideoPanel::onFullScreenClicked()
{
    emit showFullScreen();
}

void VideoPanel::onSeekSliderPressed()
{
    seeking_ = true;
}

void VideoPanel::onSeekSliderReleased()
{
    seeking_ = false;
    playerCore_->seek(ui->seekSlider->value());
}

void VideoPanel::onVolumeChanged(int value)
{
    playerCore_->setVolume(value / 100.0f);
}

void VideoPanel::onSpeedChanged(const QString &text)
{
    playerCore_->setPlaybackSpeed(QString(text).remove('x').toDouble());
}

void VideoPanel::onPositionChanged(int64_t posMs)
{
    if (!seeking_)
    {
        ui->seekSlider->setValue(static_cast<int>(posMs));
    }
    ui->timeLabel->setText(formatTime(posMs) + " / " + formatTime(playerCore_->duration()));
}

void VideoPanel::onDurationChanged(int64_t durMs)
{
    ui->seekSlider->setRange(0, static_cast<int>(durMs));
    if (durMs > 0 && uiLocked_)
    {
        setUiLocked(false);
    }
}

void VideoPanel::onStateChanged(PlayState state)
{
    ui->playPauseBtn->setIcon(state == PlayState::Playing
                                  ? QIcon(":/icons/pause.png")
                                  : QIcon(":/icons/play.png"));

    if (state == PlayState::Loading)
    {
        setUiLocked(true);
    }
    else if (state == PlayState::Playing || state == PlayState::Paused)
    {
        setUiLocked(false);
    }
}

void VideoPanel::onAspectRatioActionTriggered(QAction *action)
{
    if (!renderer_)
        return;

    int modeInt = action->data().toInt();
    VideoRenderer::DisplayMode mode = static_cast<VideoRenderer::DisplayMode>(modeInt);
    aspectRatioMode_ = mode;
    renderer_->setDisplayMode(mode);
}

QString VideoPanel::formatTime(int64_t ms)
{
    ms = std::max<int64_t>(0, ms);
    const int totalSec = static_cast<int>(ms / 1000);
    const int h = totalSec / 3600;
    const int m = (totalSec % 3600) / 60;
    const int s = totalSec % 60;
    if (h > 0)
    {
        return QString("%1:%2:%3")
            .arg(h, 2, 10, QChar('0'))
            .arg(m, 2, 10, QChar('0'))
            .arg(s, 2, 10, QChar('0'));
    }
    return QString("%1:%2")
        .arg(m, 2, 10, QChar('0'))
        .arg(s, 2, 10, QChar('0'));
}
