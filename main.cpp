#include <QApplication>
#include "ui/SingleVideoPlayer.h"
#include <QFile>

extern "C"
{
#include <libavformat/avformat.h>
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("VideoPlayer");

    SingleVideoPlayer window;
    window.show();

    return app.exec();
}