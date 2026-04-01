#include "logindialog.h"
#include "ui_logindialog.h"  // 必须包含这个头文件

LoginDialog::LoginDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::LoginDialog)  // 这里需要完整类型定义
{
    ui->setupUi(this);
    setWindowTitle("用户登录");
}

LoginDialog::~LoginDialog()
{
    delete ui;
}
