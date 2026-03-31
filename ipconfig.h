#ifndef IPCONFIG_H
#define IPCONFIG_H

#include <QDialog>

namespace Ui {
class Ipconfig;

}

class Ipconfig : public QDialog
{
    Q_OBJECT

public:
    explicit Ipconfig(QWidget *parent = nullptr);
    ~Ipconfig();

    void setOldIp(const QString &ip);

private:
    Ui::Ipconfig *ui;
};

#endif // IPCONFIG_H
