#ifndef MULTIVIDEOPLAYER_H
#define MULTIVIDEOPLAYER_H

#include <QMainWindow>
#include <QVector>

namespace Ui
{
    class MultiVideoPlayer;
}

class VideoPanel;

class MultiVideoPlayer : public QMainWindow
{
    Q_OBJECT

public:
    enum class LayoutMode
    {
        None = -1,
        Quad = 0,                 // 2x2
        ThreeColumns = 1,         // 1x3
        FourColumns = 2,          // 1x4
        MainLeftSidebarRight = 3, // Left main view (approx 3:1 ratio)
        MainRightSidebarLeft = 4  // Right main view (approx 3:1 ratio)
    };

    explicit MultiVideoPlayer(QWidget *parent = nullptr);
    ~MultiVideoPlayer();

    // set layout bu index
    void setLayout(LayoutMode mode);

    void keyPressEvent(QKeyEvent *event) override;

public slots:
    void on_action_triggered(QAction *action);
    void on_actionAbout_triggered();
    void show_fullScreen_triggered();

    void on_actionOpenVideo_triggered(VideoPanel *panel);
    void on_actionOpenVideoFolder_triggered(VideoPanel *panel);

private:
    void setQuadLayout();
    void setThreeColumnsLayout();
    void setFourColumnsLayout();
    void setMainLeftSidebarRightLayout();
    void setMainRightSidebarLeftLayout();

    void connectHandleForVideoPanel(VideoPanel *panel);

private:
    Ui::MultiVideoPlayer *ui;

    QVector<VideoPanel *> videoPanelList_;

    LayoutMode currentMode_ = LayoutMode::None;
};

#endif // MULTIVIDEOPLAYER_H
