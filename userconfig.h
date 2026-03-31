#ifndef USERCONFIG_H
#define USERCONFIG_H

#include <QDialog>
#include "ui_userconfig.h"

namespace Ui {
class Userconfig;
}

class Userconfig : public QDialog
{
    Q_OBJECT

public:
    explicit Userconfig(QWidget *parent = nullptr);
    ~Userconfig();

private slots:
    // 添加用户槽函数
    void on_adduser_clicked();
    // 删除用户槽函数
    void on_deleteuser_clicked();
    // 更新密码/权限槽函数
    void on_okbutton_clicked();
    // 关闭对话框槽函数
    void on_exitbutton_clicked();

private:
    Ui::Userconfig *ui;

    // 新增：声明数据加载和保存函数（原代码缺失）
    void loadUserData();
    void saveUserData();
};

#endif // USERCONFIG_H
