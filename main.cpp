#include "mainwindow.h"

#include <QApplication>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    // // 设置为系统默认风格，例如 "Fusion"
    // qApp->setStyle(QStyleFactory::create("Fusion"));

    // // 如果需要打印支持的所有风格
    // QStringList styles = QStyleFactory::keys();
    // foreach (QString style, styles) {
    //     qDebug() << "支持的风格:" << style;
    // }
    MainWindow w;
    w.show();
    return a.exec();
}
