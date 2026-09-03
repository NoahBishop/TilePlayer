#ifndef LAUNCHERWINDOW_H
#define LAUNCHERWINDOW_H

#include <QMainWindow>

namespace Ui
{
    class LauncherWindow;
}

class LauncherWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit LauncherWindow(QWidget *parent = nullptr);
    ~LauncherWindow();

private slots:
    void on_btnSingle_clicked();
    void on_btnMulti_clicked();
    void on_btnClose_clicked();

private:
    Ui::LauncherWindow *ui;
};

#endif // LAUNCHERWINDOW_H
