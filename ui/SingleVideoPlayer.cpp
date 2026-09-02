#include "ui/SingleVideoPlayer.h"

#include "ui_SingleVideoPlayer.h"
#include "core/PlayerCore.h"
#include "ui/VideoPanel.h"
#include <QKeyEvent>
#include <QFileDialog>
#include <QMessageBox>
#include <QStatusBar>
#include "utils/Logger.h"

SingleVideoPlayer::SingleVideoPlayer(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::SingleVideoPlayer)
{
    ui->setupUi(this);

    videoPanel_ = new VideoPanel(this);
    setCentralWidget(videoPanel_);

    connect(videoPanel_->playerCore(), &PlayerCore::errorOccurred, this, [this](const QString &message)
            {
        statusBar()->showMessage(message, 5000);
        QMessageBox::warning(this, tr("Playback Error"), message); });
    connect(videoPanel_, &VideoPanel::showFullScreen, this, &SingleVideoPlayer::show_fullScreen_triggered);

    qApp->installEventFilter(this);
}

SingleVideoPlayer::~SingleVideoPlayer()
{
    delete ui;
}

void SingleVideoPlayer::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && isFullScreen())
    {
        LOG_INFO("keyPressEvent Key_Escape");
        showNormal();

        if (videoPanel_)
        {
            videoPanel_->setControlsVisible(true);
        }

        if (menuBar())
            menuBar()->show();
    }

    QMainWindow::keyPressEvent(event);
}

bool SingleVideoPlayer::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::KeyPress)
    {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);

        if (keyEvent->key() == Qt::Key_Left)
        {
            if (videoPanel_)
                videoPanel_->Previous5Sencond();
            return true;
        }
        else if (keyEvent->key() == Qt::Key_Right)
        {
            if (videoPanel_)
                videoPanel_->Next5Sencond();
            return true;
        }
        else if (keyEvent->key() == Qt::Key_Space)
        {
            if (videoPanel_)
                videoPanel_->PlayPauseClick();
            return true;
        }
    }

    return QMainWindow::eventFilter(obj, event);
}

void SingleVideoPlayer::on_actionOpenVideo_triggered()
{
    const QString filePath = QFileDialog::getOpenFileName(
        this,
        tr("Open Video File"),
        QString(),
        tr("Video Files (*.mp4 *.mkv *.avi *.mov *.flv *.wmv *.ts *.m4v);;All Files (*)"));

    if (filePath.isEmpty())
    {
        return;
    }

    videoPanel_->playerCore()->open(filePath);
    videoPanel_->playerCore()->play();
}

void SingleVideoPlayer::on_actionAbout_triggered()
{
    QMessageBox::about(
        this,
        tr("About"),
        tr("Video Player\n\nQt 6 + FFmpeg based local media player."));
}

void SingleVideoPlayer::show_fullScreen_triggered()
{
    this->showFullScreen();

    if (videoPanel_)
    {
        videoPanel_->setControlsVisible(false);
    }

    if (isFullScreen())
    {
        menuBar()->hide();
    }
}
