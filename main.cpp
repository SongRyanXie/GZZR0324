#include "mainwindow.h"
#include <login.h>
#include <QApplication>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 创建登录窗口
    // login loginDialog;
    // if(loginDialog.exec() == QDialog::Rejected)
    // {
    //     return 0;
    // }

    // 登录成功 → 显示主窗口
    MainWindow w;
    w.show();
    return a.exec();
}
