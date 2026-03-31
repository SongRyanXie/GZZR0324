#include "ipconfig.h"
#include "ui_ipconfig.h"

Ipconfig::Ipconfig(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::Ipconfig)
{
    ui->setupUi(this);
    setWindowFlags(Qt::FramelessWindowHint | Qt::Dialog);
    connect(ui->cancel,&QPushButton::clicked,this,&Ipconfig::close);
}

Ipconfig::~Ipconfig()
{
    delete ui;
}

void Ipconfig::setOldIp(const QString &ip)
{
    ui->oldip->setText(ip);
}
