#pragma once
#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <mutex>

extern "C"
{
#include <libavutil/frame.h>
}

// 继承关系修改为 protected QOpenGLFunctions_3_3_Core
class VideoRenderer : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core
{
    Q_OBJECT
public:
    enum class DisplayMode
    {
        Stretch = 0,
        Fit = 1,
        Crop = 2
    };

    explicit VideoRenderer(QWidget *parent = nullptr);
    ~VideoRenderer() override;

    // 在主线程调用，上传帧数据并触发重绘
    void updateFrame(AVFrame *frame);
    void setDisplayMode(DisplayMode mode);
    void cleanScreen();

private:
    void drawDefaultImage();

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

private:
    QOpenGLShaderProgram *program_ = nullptr;
    GLuint textures_[3] = {0, 0, 0};
    GLuint vao_ = 0;
    GLuint vbo_ = 0;

    int frameWidth_ = 0;
    int frameHeight_ = 0;
    bool frameReady_ = false;
    bool initialized_ = false;
    DisplayMode displayMode_ = DisplayMode::Fit;

    std::mutex mutex_;

    GLuint defaultTexture_ = 0;
    int defaultTexWidth_ = 0;
    int defaultTexHeight_ = 0;
    bool hasDefaultImage_ = false;
    std::atomic<bool> showDefault_{true};
    QOpenGLShaderProgram *defaultProgram_ = nullptr;
};
