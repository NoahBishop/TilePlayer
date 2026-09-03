#pragma once
#include <QMainWindow>

namespace Ui
{
    class SingleVideoPlayer;
}

class VideoPanel;

class SingleVideoPlayer : public QMainWindow
{
    Q_OBJECT
public:
    explicit SingleVideoPlayer(QWidget *parent = nullptr);
    ~SingleVideoPlayer() override;
    void keyPressEvent(QKeyEvent *event) override;

    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void on_actionOpenVideo_triggered();
    void on_actionOpenVideoFolder_triggered();
    void on_actionAbout_triggered();
    void show_fullScreen_triggered();

private:
    Ui::SingleVideoPlayer *ui;
    VideoPanel *videoPanel_;
};
