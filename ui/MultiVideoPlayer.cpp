// MultiVideoPlayer.cpp
#include "MultiVideoPlayer.h"
#include "ui_MultiVideoPlayer.h"
#include "ui/VideoPanel.h"
#include "utils/Logger.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLayoutItem>
#include <QWidget>
#include <QActionGroup>
#include <QMessageBox>
#include <QKeyEvent>
#include <QFileDialog>

MultiVideoPlayer::MultiVideoPlayer(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MultiVideoPlayer)
{
    ui->setupUi(this);
    setWindowIcon(QIcon(":/icons/media.png"));

    QActionGroup *layoutGroup = new QActionGroup(this);
    layoutGroup->setExclusive(true);

    layoutGroup->addAction(ui->actionQuad);
    layoutGroup->addAction(ui->actionThreeColumns);
    layoutGroup->addAction(ui->actionFourColumns);
    layoutGroup->addAction(ui->actionMainLeftSidebarRight);
    layoutGroup->addAction(ui->actionMainRightSidebarLeft);

    connect(ui->actionFull_Screen, &QAction::triggered, this, &MultiVideoPlayer::show_fullScreen_triggered);
    connect(layoutGroup, &QActionGroup::triggered, this, &MultiVideoPlayer::on_action_triggered);

    // Default layout is quad view
    setLayout(LayoutMode::Quad);
}

MultiVideoPlayer::~MultiVideoPlayer()
{
    // Stop and delete all panels
    for (VideoPanel *panel : videoPanelList_)
    {
        if (panel)
        {
            panel->StopClick();
            delete panel;
        }
    }
    videoPanelList_.clear();
    delete ui;
}

void MultiVideoPlayer::setLayout(LayoutMode mode)
{
    if (mode == currentMode_)
    {
        return;
    }

    // Stop all playing content and clear old view
    for (VideoPanel *panel : videoPanelList_)
    {
        if (panel)
        {
            panel->StopClick();
            delete panel;
        }
    }
    videoPanelList_.clear();

    // Remove old layout from central widget
    QWidget *central = ui->centralwidget;
    if (central->layout())
    {
        QLayout *oldLayout = central->layout();
        QLayoutItem *item;
        while ((item = oldLayout->takeAt(0)) != nullptr)
        {
            delete item;
        }
        delete oldLayout;
    }

    // Apply requested layout
    switch (mode)
    {
    case LayoutMode::Quad:
        setQuadLayout();
        break;
    case LayoutMode::ThreeColumns:
        setThreeColumnsLayout();
        break;
    case LayoutMode::FourColumns:
        setFourColumnsLayout();
        break;
    case LayoutMode::MainLeftSidebarRight:
        setMainLeftSidebarRightLayout();
        break;
    case LayoutMode::MainRightSidebarLeft:
        setMainRightSidebarLeftLayout();
        break;
    default:
        // Fallback to quad layout for unknown mode
        setQuadLayout();
        mode = LayoutMode::Quad;
        break;
    }

    for (VideoPanel *panel : videoPanelList_)
    {
        if (panel)
        {
            panel->disableFullScreenBtnVisable();
            connectHandleForVideoPanel(panel);
        }
    }

    currentMode_ = mode;
}

void MultiVideoPlayer::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && isFullScreen())
    {
        LOG_INFO("keyPressEvent Key_Escape");
        showNormal();

        for (VideoPanel *panel : videoPanelList_)
        {
            if (panel)
            {
                panel->setControlsVisible(true);
            }
        }

        if (menuBar())
            menuBar()->show();
    }

    QMainWindow::keyPressEvent(event);
}

void MultiVideoPlayer::show_fullScreen_triggered()
{
    this->showFullScreen();

    for (VideoPanel *panel : videoPanelList_)
    {
        if (panel)
        {
            panel->setControlsVisible(false);
        }
    }

    if (isFullScreen())
    {
        menuBar()->hide();
    }
}

void MultiVideoPlayer::on_actionOpenVideo_triggered(VideoPanel *panel)
{
    if (panel == nullptr)
    {
        return;
    }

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
    panel->setPlayList(playlist);
    panel->playWithList();
}

void MultiVideoPlayer::on_actionOpenVideoFolder_triggered(VideoPanel *panel)
{
    if (panel == nullptr)
    {
        return;
    }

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

    panel->setPlayList(playlist);
    panel->playWithList();
}

void MultiVideoPlayer::on_action_triggered(QAction *action)
{
    // layout change action
    if (action == ui->actionQuad)
    {
        setLayout(LayoutMode::Quad);
    }
    else if (action == ui->actionThreeColumns)
    {
        setLayout(LayoutMode::ThreeColumns);
    }
    else if (action == ui->actionFourColumns)
    {
        setLayout(LayoutMode::FourColumns);
    }
    else if (action == ui->actionMainLeftSidebarRight)
    {
        setLayout(LayoutMode::MainLeftSidebarRight);
    }
    else if (action == ui->actionMainRightSidebarLeft)
    {
        setLayout(LayoutMode::MainRightSidebarLeft);
    }
}

void MultiVideoPlayer::on_actionAbout_triggered()
{
    QMessageBox::about(
        this,
        tr("About"),
        tr("Multi Video Player\n\nQt 6 + FFmpeg based local media player.\n\nVersion: 2.1"));
}

void MultiVideoPlayer::setQuadLayout()
{
    const int rows = 2;
    const int cols = 2;
    const int totalPanels = rows * cols;

    QGridLayout *gridLayout = new QGridLayout(ui->centralwidget);
    gridLayout->setContentsMargins(0, 0, 0, 0);
    gridLayout->setSpacing(0);

    for (int i = 0; i < totalPanels; ++i)
    {
        VideoPanel *panel = new VideoPanel(ui->centralwidget);
        videoPanelList_.push_back(panel);
        int row = i / cols;
        int col = i % cols;
        gridLayout->addWidget(panel, row, col);
    }

    ui->centralwidget->setLayout(gridLayout);
}

void MultiVideoPlayer::setThreeColumnsLayout()
{
    const int cols = 3;
    const int totalPanels = cols;

    QHBoxLayout *hbox = new QHBoxLayout(ui->centralwidget);
    hbox->setContentsMargins(0, 0, 0, 0);
    hbox->setSpacing(0);

    for (int i = 0; i < totalPanels; ++i)
    {
        VideoPanel *panel = new VideoPanel(ui->centralwidget);
        videoPanelList_.push_back(panel);
        hbox->addWidget(panel, 1); // equal stretch
    }

    ui->centralwidget->setLayout(hbox);
}

void MultiVideoPlayer::setFourColumnsLayout()
{
    const int cols = 4;
    const int totalPanels = cols;

    QHBoxLayout *hbox = new QHBoxLayout(ui->centralwidget);
    hbox->setContentsMargins(0, 0, 0, 0);
    hbox->setSpacing(0);

    for (int i = 0; i < totalPanels; ++i)
    {
        VideoPanel *panel = new VideoPanel(ui->centralwidget);
        videoPanelList_.push_back(panel);
        hbox->addWidget(panel, 1); // equal stretch
    }

    ui->centralwidget->setLayout(hbox);
}

void MultiVideoPlayer::setMainLeftSidebarRightLayout()
{
    // Left main view takes 3/4 width, right sidebar takes 1/4
    QHBoxLayout *hbox = new QHBoxLayout(ui->centralwidget);
    hbox->setContentsMargins(0, 0, 0, 0);
    hbox->setSpacing(0);

    VideoPanel *mainPanel = new VideoPanel(ui->centralwidget);
    videoPanelList_.push_back(mainPanel);

    VideoPanel *sidePanel = new VideoPanel(ui->centralwidget);
    videoPanelList_.push_back(sidePanel);

    hbox->addWidget(mainPanel, 3);
    hbox->addWidget(sidePanel, 1);

    ui->centralwidget->setLayout(hbox);
}

void MultiVideoPlayer::setMainRightSidebarLeftLayout()
{
    // Right main view takes 3/4 width, left sidebar takes 1/4
    QHBoxLayout *hbox = new QHBoxLayout(ui->centralwidget);
    hbox->setContentsMargins(0, 0, 0, 0);
    hbox->setSpacing(0);

    VideoPanel *sidePanel = new VideoPanel(ui->centralwidget);
    videoPanelList_.push_back(sidePanel);

    VideoPanel *mainPanel = new VideoPanel(ui->centralwidget);
    videoPanelList_.push_back(mainPanel);

    hbox->addWidget(sidePanel, 1);
    hbox->addWidget(mainPanel, 3);

    ui->centralwidget->setLayout(hbox);
}

void MultiVideoPlayer::connectHandleForVideoPanel(VideoPanel *panel)
{
    if (panel == nullptr)
    {
        return;
    }

    connect(panel, &VideoPanel::openFileRequested, this, [this, panel]()
            { on_actionOpenVideo_triggered(panel); });
    connect(panel, &VideoPanel::openFolderRequested, this, [this, panel]()
            { on_actionOpenVideoFolder_triggered(panel); });
}