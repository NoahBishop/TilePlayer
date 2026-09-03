#include "launcherwindow.h"
#include "ui_launcherwindow.h"

#include "singlevideoplayer.h"
#include "MultiVideoPlayer.h"

#include <QMessageBox>

LauncherWindow::LauncherWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::LauncherWindow)
{
    ui->setupUi(this);

    setAttribute(Qt::WA_TranslucentBackground);
    setWindowFlags(Qt::FramelessWindowHint);
}

LauncherWindow::~LauncherWindow()
{
    delete ui;
}

void LauncherWindow::on_btnSingle_clicked()
{
    auto *player = new SingleVideoPlayer;
    player->setAttribute(Qt::WA_DeleteOnClose);
    player->show();
    close();
}

void LauncherWindow::on_btnMulti_clicked()
{
    auto *player = new MultiVideoPlayer;
    player->setAttribute(Qt::WA_DeleteOnClose);
    player->show();
    close();
}

void LauncherWindow::on_btnClose_clicked()
{
    close();
}
