#include "renderer/VideoRenderer.h"
#include "utils/Logger.h"

#include <QSurfaceFormat>
#include <array>
#include <algorithm>

static const char *kVertexShader = R"(
    #version 330 core
    layout(location = 0) in vec2 aPos;
    layout(location = 1) in vec2 aTexCoord;
    out vec2 vTexCoord;
    void main() {
        gl_Position = vec4(aPos, 0.0, 1.0);
        vTexCoord = aTexCoord;
    }
)";

static const char *kFragmentShader = R"(
    #version 330 core
    in vec2 vTexCoord;
    out vec4 FragColor;
    uniform sampler2D texY;
    uniform sampler2D texU;
    uniform sampler2D texV;

    void main() {
        float y_raw = texture(texY, vTexCoord).r;
        float u_raw = texture(texU, vTexCoord).r;
        float v_raw = texture(texV, vTexCoord).r;

        float y = (y_raw - 16.0/255.0) * (255.0 / 219.0);
        float u = (u_raw - 16.0/255.0) * (255.0 / 224.0) - 0.5;
        float v = (v_raw - 16.0/255.0) * (255.0 / 224.0) - 0.5;

        float r = y + 1.5748 * v;
        float g = y - 0.1873 * u - 0.4681 * v;
        float b = y + 1.8556 * u;

        FragColor = vec4(clamp(r, 0.0, 1.0), clamp(g, 0.0, 1.0), clamp(b, 0.0, 1.0), 1.0);
    }
)";

static const char *kDefaultFragmentShader = R"(
    #version 330 core
    in vec2 vTexCoord;
    out vec4 FragColor;
    uniform sampler2D texDefault;
    void main() {
        FragColor = texture(texDefault, vTexCoord);
    }
)";

namespace
{
    std::array<float, 16> makeVertices(int widgetW, int widgetH, int frameW, int frameH,
                                       VideoRenderer::DisplayMode mode)
    {
        const auto fullQuad = std::array<float, 16>{
            -1.f,
            -1.f,
            0.f,
            1.f,
            1.f,
            -1.f,
            1.f,
            1.f,
            1.f,
            1.f,
            1.f,
            0.f,
            -1.f,
            1.f,
            0.f,
            0.f,
        };

        if (widgetW <= 0 || widgetH <= 0 || frameW <= 0 || frameH <= 0 ||
            mode == VideoRenderer::DisplayMode::Stretch)
        {
            return fullQuad;
        }

        const double widgetAspect = static_cast<double>(widgetW) / widgetH;
        const double frameAspect = static_cast<double>(frameW) / frameH;
        float halfW = 1.f;
        float halfH = 1.f;

        if (mode == VideoRenderer::DisplayMode::Fit)
        {
            if (widgetAspect > frameAspect)
            {
                halfW = static_cast<float>(frameAspect / widgetAspect);
            }
            else
            {
                halfH = static_cast<float>(widgetAspect / frameAspect);
            }
        }
        else if (mode == VideoRenderer::DisplayMode::Crop)
        {
            if (widgetAspect > frameAspect)
            {
                halfH = static_cast<float>(widgetAspect / frameAspect);
            }
            else
            {
                halfW = static_cast<float>(frameAspect / widgetAspect);
            }
        }

        return {
            -halfW,
            -halfH,
            0.f,
            1.f,
            halfW,
            -halfH,
            1.f,
            1.f,
            halfW,
            halfH,
            1.f,
            0.f,
            -halfW,
            halfH,
            0.f,
            0.f,
        };
    }
} // namespace

VideoRenderer::VideoRenderer(QWidget *parent)
    : QOpenGLWidget(parent)
{
    setMinimumSize(320, 240);

    QSurfaceFormat format;
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    setFormat(format);
}

VideoRenderer::~VideoRenderer()
{
    makeCurrent();
    if (program_)
    {
        delete program_;
        program_ = nullptr;
    }
    if (defaultProgram_)
    {
        delete defaultProgram_;
        defaultProgram_ = nullptr;
    }
    if (textures_[0])
        glDeleteTextures(3, textures_);
    if (defaultTexture_)
        glDeleteTextures(1, &defaultTexture_);
    if (vbo_)
        glDeleteBuffers(1, &vbo_);
    if (vao_)
        glDeleteVertexArrays(1, &vao_);
    doneCurrent();
}

void VideoRenderer::initializeGL()
{
    initializeOpenGLFunctions();
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    program_ = new QOpenGLShaderProgram(this);
    if (!program_->addShaderFromSourceCode(QOpenGLShader::Vertex, kVertexShader) ||
        !program_->addShaderFromSourceCode(QOpenGLShader::Fragment, kFragmentShader) ||
        !program_->link())
    {
        LOG_ERROR("OpenGL shader error:" << program_->log());
        delete program_;
        program_ = nullptr;
        return;
    }

    float vertices[] = {
        -1.f,
        -1.f,
        0.f,
        1.f,
        1.f,
        -1.f,
        1.f,
        1.f,
        1.f,
        1.f,
        1.f,
        0.f,
        -1.f,
        1.f,
        0.f,
        0.f,
    };

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_DYNAMIC_DRAW);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void *>(0));
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          reinterpret_cast<void *>(2 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);

    glGenTextures(3, textures_);
    for (int i = 0; i < 3; ++i)
    {
        glBindTexture(GL_TEXTURE_2D, textures_[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    // load default png
    QImage img(":/icons/default.png");
    if (!img.isNull())
    {
        img = img.convertToFormat(QImage::Format_RGBA8888);
        defaultTexWidth_ = img.width();
        defaultTexHeight_ = img.height();

        glGenTextures(1, &defaultTexture_);
        glBindTexture(GL_TEXTURE_2D, defaultTexture_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, defaultTexWidth_, defaultTexHeight_,
                     0, GL_RGBA, GL_UNSIGNED_BYTE, img.bits());
        glBindTexture(GL_TEXTURE_2D, 0);

        hasDefaultImage_ = true;
    }

    defaultProgram_ = new QOpenGLShaderProgram(this);
    if (!defaultProgram_->addShaderFromSourceCode(QOpenGLShader::Vertex, kVertexShader) ||
        !defaultProgram_->addShaderFromSourceCode(QOpenGLShader::Fragment, kDefaultFragmentShader) ||
        !defaultProgram_->link())
    {
        LOG_ERROR("Default image shader error:" << defaultProgram_->log());
        delete defaultProgram_;
        defaultProgram_ = nullptr;
    }

    initialized_ = true;
    LOG_INFO("VideoRenderer OpenGL 3.3 Core Profile initialized");
}

void VideoRenderer::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
}

void VideoRenderer::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT);

    std::lock_guard<std::mutex> lock(mutex_);
    if (showDefault_.load() && hasDefaultImage_)
    {
        drawDefaultImage();
        return;
    }

    if (!frameReady_ || !initialized_)
        return;

    const auto vertices = makeVertices(width(), height(), frameWidth_, frameHeight_, displayMode_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
                 vertices.data(), GL_DYNAMIC_DRAW);

    if (!program_->bind())
        return;

    for (int i = 0; i < 3; ++i)
    {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, textures_[i]);
    }
    program_->setUniformValue("texY", 0);
    program_->setUniformValue("texU", 1);
    program_->setUniformValue("texV", 2);

    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    glBindVertexArray(0);

    program_->release();
}

void VideoRenderer::updateFrame(AVFrame *frame)
{
    if (!frame || !initialized_ || frame->format != AV_PIX_FMT_YUV420P)
        return;

    makeCurrent();
    std::lock_guard<std::mutex> lock(mutex_);

    const int w = frame->width;
    const int h = frame->height;

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textures_[0]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, frame->data[0]);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, textures_[1]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[1]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w / 2, h / 2, 0, GL_RED, GL_UNSIGNED_BYTE, frame->data[1]);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, textures_[2]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[2]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w / 2, h / 2, 0, GL_RED, GL_UNSIGNED_BYTE, frame->data[2]);

    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    frameWidth_ = w;
    frameHeight_ = h;
    frameReady_ = true;
    showDefault_.store(false);

    doneCurrent();
    update();
}

void VideoRenderer::setDisplayMode(DisplayMode mode)
{
    std::lock_guard<std::mutex> lock(mutex_);
    displayMode_ = mode;
    if (initialized_)
    {
        update();
    }
}

void VideoRenderer::cleanScreen()
{
    showDefault_.store(true);
    frameReady_ = false;
    update();
}

void VideoRenderer::drawDefaultImage()
{
    if (!defaultProgram_ || !hasDefaultImage_)
        return;

    const auto vertices = makeVertices(width(), height(), defaultTexWidth_, defaultTexHeight_, displayMode_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
                 vertices.data(), GL_DYNAMIC_DRAW);

    if (!defaultProgram_->bind())
        return;

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, defaultTexture_);
    defaultProgram_->setUniformValue("texDefault", 0);

    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    glBindVertexArray(0);

    defaultProgram_->release();
    glBindTexture(GL_TEXTURE_2D, 0);
}