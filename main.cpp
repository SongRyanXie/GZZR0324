#include "mainwindow.h"
#include "logindialog.h"
#include <QApplication>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 创建登录窗口
    LoginDialog loginDlg;
    if(loginDlg.exec() != QDialog::Accepted){
        return 0; // 取消登录 → 退出
    }

    // 登录成功 → 显示主窗口
    MainWindow w;
    w.show();
    return a.exec();
}
