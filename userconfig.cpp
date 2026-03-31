#include "userconfig.h"
#include "ui_userconfig.h"
#include <QMessageBox>
#include <QTableWidgetItem>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QDir>

// 定义保存用户数据的文件路径（程序运行目录下的userdata.json）
#define USER_DATA_FILE "./userdata.json"

Userconfig::Userconfig(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::Userconfig)
{
    ui->setupUi(this);
    ui->tableWidget->setColumnCount(3);
    ui->tableWidget->setHorizontalHeaderLabels({"用户名","密码","权限"});
    ui->tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableWidget->setAlternatingRowColors(true);
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers); // 禁止编辑

    // 程序启动时加载保存的用户数据
    loadUserData();
}

Userconfig::~Userconfig()
{
    // 程序关闭时自动保存用户数据
    saveUserData();
    delete ui;
}

// 加载本地保存的用户数据
void Userconfig::loadUserData()
{
    QFile file(USER_DATA_FILE);
    // 如果文件不存在，直接返回（首次运行）
    if (!file.exists()) {
        return;
    }

    // 以只读方式打开文件
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "提示", "无法加载用户数据：" + file.errorString());
        return;
    }

    // 读取JSON数据并解析
    QByteArray jsonData = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isArray()) {
        QMessageBox::warning(this, "提示", "用户数据格式错误！");
        return;
    }

    QJsonArray userArray = doc.array();
    // 遍历JSON数组，将数据填充到表格
    for (const QJsonValue &value : userArray) {
        QJsonObject userObj = value.toObject();
        QString username = userObj["username"].toString();
        QString password = userObj["password"].toString();
        QString permission = userObj["permission"].toString();

        // 添加到表格（复用添加用户的逻辑）
        int row = ui->tableWidget->rowCount();
        ui->tableWidget->insertRow(row);
        ui->tableWidget->setItem(row, 0, new QTableWidgetItem(username));
        ui->tableWidget->setItem(row, 1, new QTableWidgetItem(password));
        ui->tableWidget->setItem(row, 2, new QTableWidgetItem(permission));
    }
}

// 保存用户数据到本地JSON文件
void Userconfig::saveUserData()
{
    QJsonArray userArray;

    // 遍历表格所有行，将数据存入JSON数组
    for (int i = 0; i < ui->tableWidget->rowCount(); ++i) {
        QJsonObject userObj;
        // 获取每行的用户名、密码、权限（判空避免崩溃）
        QTableWidgetItem *nameItem = ui->tableWidget->item(i, 0);
        QTableWidgetItem *pwdItem = ui->tableWidget->item(i, 1);
        QTableWidgetItem *permItem = ui->tableWidget->item(i, 2);

        if (nameItem && pwdItem && permItem) {
            userObj["username"] = nameItem->text();
            userObj["password"] = pwdItem->text();
            userObj["permission"] = permItem->text();
            userArray.append(userObj);
        }
    }

    // 将JSON数组写入文件
    QFile file(USER_DATA_FILE);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, "提示", "无法保存用户数据：" + file.errorString());
        return;
    }

    QJsonDocument doc(userArray);
    file.write(doc.toJson(QJsonDocument::Indented)); // 格式化输出，方便查看
    file.close();
}

// 添加用户逻辑（原有代码不变）
void Userconfig::on_adduser_clicked()
{
    // 获取UI中输入框的内容
    QString username = ui->username->text().trimmed();
    QString password = ui->keyword->text().trimmed();
    QString permission = ui->quanxian->currentText(); // 权限下拉框

    // 输入校验
    if (username.isEmpty() || password.isEmpty())
    {
        QMessageBox::warning(this, "提示", "用户名和密码不能为空！");
        return;
    }

    // 检查用户名是否重复
    for (int i = 0; i < ui->tableWidget->rowCount(); ++i)
    {
        if (ui->tableWidget->item(i, 0)->text() == username)
        {
            QMessageBox::warning(this, "提示", "该用户名已存在！");
            return;
        }
    }

    // 添加新行到表格
    int row = ui->tableWidget->rowCount();
    ui->tableWidget->insertRow(row);

    // 设置单元格内容（不可编辑）
    ui->tableWidget->setItem(row, 0, new QTableWidgetItem(username));
    ui->tableWidget->setItem(row, 1, new QTableWidgetItem(password));
    ui->tableWidget->setItem(row, 2, new QTableWidgetItem(permission));

    // 清空输入框
    ui->username->clear();
    ui->keyword->clear();
}

// 删除用户逻辑（原有代码不变）
void Userconfig::on_deleteuser_clicked()
{
    // 获取选中的行
    int currentRow = ui->tableWidget->currentRow();
    if (currentRow < 0)
    {
        QMessageBox::warning(this, "提示", "请先选中要删除的用户！");
        return;
    }

    // 管理员权限校验（管理员可删操作员，不可删其他管理员）
    QString currentPermission = ui->tableWidget->item(currentRow, 2)->text();
    if (currentPermission == "管理员")
    {
        QMessageBox::warning(this, "提示", "禁止删除管理员账户！");
        return;
    }

    // 确认删除
    if (QMessageBox::question(this, "确认", "是否删除选中的用户？",
                              QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes)
    {
        ui->tableWidget->removeRow(currentRow);
    }
}

// 更新密码/权限逻辑（原有代码不变）
void Userconfig::on_okbutton_clicked()
{
    // 获取选中的行
    int currentRow = ui->tableWidget->currentRow();
    if (currentRow < 0)
    {
        QMessageBox::warning(this, "提示", "请先选中要修改的用户！");
        return;
    }

    // 获取新密码和新权限
    QString newPassword = ui->newkeyworld->text().trimmed();
    QString newPermission = ui->comboBox->currentText();

    // 密码为空则不修改（仅修改权限）
    if (!newPassword.isEmpty())
    {
        ui->tableWidget->setItem(currentRow, 1, new QTableWidgetItem(newPassword));
    }

    // 权限修改校验（管理员可修改操作员权限，不可将操作员改为管理员）
    QString oldPermission = ui->tableWidget->item(currentRow, 2)->text();
    if (oldPermission == "操作员" && newPermission == "管理员")
    {
        QMessageBox::warning(this, "提示", "禁止将操作员升级为管理员！");
        return;
    }

    // 更新权限
    ui->tableWidget->setItem(currentRow, 2, new QTableWidgetItem(newPermission));

    // 清空修改框
    ui->newkeyworld->clear();
    QMessageBox::information(this, "提示", "用户信息修改成功！");
}

// 关闭对话框（原有代码不变）
void Userconfig::on_exitbutton_clicked()
{
    this->close();
}
