#include "login.h"
#include "ui_login.h"

login::login(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::login)
{
    ui->setupUi(this);
    setWindowFlags(Qt::FramelessWindowHint | Qt::Dialog);
    connect(ui->log_in, &QPushButton::clicked, this, &login::onLoginClicked);
    connect(ui->log_out, &QPushButton::clicked, this, &login::onLogoutClicked);

}

login::~login()
{
    delete ui;
}

void login::onLoginClicked()
{
    accept(); // 登录
}

void login::onLogoutClicked()
{
    reject(); // 退出
}
