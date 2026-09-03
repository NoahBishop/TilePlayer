#include <QApplication>
#include "ui/launcherwindow.h"
#include <QFile>

extern "C"
{
#include <libavformat/avformat.h>
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("VideoPlayer");
    app.setWindowIcon(QIcon(":/icons/media.png"));

    LauncherWindow window;
    window.show();

    return app.exec();
}