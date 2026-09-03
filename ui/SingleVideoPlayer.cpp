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
    setWindowIcon(QIcon(":/icons/media.png"));

    videoPanel_ = new VideoPanel(this);
    setCentralWidget(videoPanel_);

    connect(videoPanel_->playerCore(), &PlayerCore::errorOccurred, this, [this](const QString &message)
            {
        statusBar()->showMessage(message, 5000);
        QMessageBox::warning(this, tr("Playback Error"), message); });
    connect(videoPanel_, &VideoPanel::showFullScreen, this, &SingleVideoPlayer::show_fullScreen_triggered);
    connect(videoPanel_, &VideoPanel::openFileRequested, this, &SingleVideoPlayer::on_actionOpenVideo_triggered);
    connect(videoPanel_, &VideoPanel::openFolderRequested, this, &SingleVideoPlayer::on_actionOpenVideoFolder_triggered);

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

    QQueue<QString> playlist;
    playlist.enqueue(filePath);
    videoPanel_->setPlayList(playlist);
    videoPanel_->playWithList();
}

void SingleVideoPlayer::on_actionAbout_triggered()
{
    QMessageBox::about(
        this,
        tr("About"),
        tr("Single Video Player\n\nQt 6 + FFmpeg based local media player.\n\nVersion: 1.0"));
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

void SingleVideoPlayer::on_actionOpenVideoFolder_triggered()
{
    const QString folderPath = QFileDialog::getExistingDirectory(
        this,
        tr("Select Video Folder"),
        QString(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (folderPath.isEmpty())
        return;

    QDir dir(folderPath);
    QStringList filters;
    filters << "*.mp4" << "*.mkv" << "*.avi" << "*.mov" << "*.flv"
            << "*.wmv" << "*.ts" << "*.m4v";
    dir.setNameFilters(filters);
    dir.setFilter(QDir::Files | QDir::Readable);
    QStringList fileList = dir.entryList(QDir::Files, QDir::Name);

    if (fileList.isEmpty())
    {
        QMessageBox::warning(
            this,
            tr("Warnming"),
            tr("Can't find any video."));
        return;
    }

    QQueue<QString> playlist;
    for (const QString &fileName : fileList)
    {
        playlist.enqueue(dir.absoluteFilePath(fileName));
    }

    videoPanel_->setPlayList(playlist);
    videoPanel_->playWithList();
}
