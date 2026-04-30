#include "dialoginstruction.h"
#include "ui_dialoginstruction.h"
// #include "ipconfig.h"
#include <QFont>
#include <QFile>
#include <QXmlStreamReader>
#include <QDebug>
#include <QDateTime>
#include <QByteArray>
#include <QRegularExpression>
#include <QDateTime>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QLabel>

DialogInstruction::DialogInstruction(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::DialogInstruction)
{
    ui->setupUi(this);
    //setWindowFlags(Qt::FramelessWindowHint | Qt::Dialog);
    ui->tableWidget->setColumnCount(6);
    ui->tableWidget->setHorizontalHeaderLabels({"设备ID","设备名称","IP地址","在线状态","配置","上次自检"});
    ui->tableWidget->setAlternatingRowColors(true);
    ui->tableWidget->verticalHeader()->setVisible(false);
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers); // 禁止编辑
    ui->tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);  
    ui->tableWidget->setStyleSheet(R"(
        QTableWidget {
            /* 移除选中单元格的背景色（可选，如需保留背景色可注释） */
            selection-background-color: transparent;
            /* 移除选中单元格的文字色（可选） */
            selection-color: black;
        }
        QTableWidget::item:focus {
            /* 彻底隐藏焦点框（蓝色框的核心） */
            border: none;
        }
    )");
    this->setStyleSheet(R"(
        QDialog {
            /* 外边框：宽度 1px + 实线 + 浅灰色（可改#000000为黑色，#409eff为蓝色） */
            border: 2px solid #cccccc;
            /* 可选：给 Dialog 加内边距，避免内容贴边框 */
            padding: 5px;
            /* 如果是无标题栏 Dialog，建议加背景色（否则边框可能不明显） */
            background-color: white;
        }
    )");

    loadDeviceListFromXml();


    //-------------------------------udp检测---------------------------



    connect(ui->tableWidget,&QTableWidget::itemClicked,this,&DialogInstruction::onTableItemClicked);//点击配置按钮弹窗
    connect(ui->exit,&QPushButton::clicked,this,&DialogInstruction::close);//点击关闭
    connect(ui->check, &QPushButton::clicked, this, &DialogInstruction::onCheckbtnClicked);//点击单个自检
    connect(ui->allcheck, &QPushButton::clicked, this, &DialogInstruction::onAllCheckbtnClicked);//点击全部自检

}

DialogInstruction::~DialogInstruction()
{
    delete ui;
}

//加载xml文件读取信息
void DialogInstruction::loadDeviceListFromXml()
{
    QString xmlPath = QCoreApplication::applicationDirPath() + "/config/canshu.xml";
    QFile file(xmlPath);
    if(!file.open(QIODevice::ReadOnly | QIODevice::Text))  return;
    QXmlStreamReader reader(&file);
    ui->tableWidget->setRowCount(0);
    int id = 101;//设置第一个id为101
    while(!reader.atEnd() && !reader.hasError())
    {
        if(reader.readNextStartElement() && reader.name() == "TreeNode")
        {
            if(reader.attributes().hasAttribute("profile"))
            {
                QString deviceName = reader.attributes().value("text").toString();
                QString ip = reader.attributes().value("ip").toString();
                QString checktime= reader.attributes().value("checktime").toString();
                int row = ui->tableWidget->rowCount();
                ui->tableWidget->insertRow(row);

                // 创建item并设置居中
                QTableWidgetItem *itemId = new QTableWidgetItem(QString::number(id++));
                QTableWidgetItem *itemIp = new QTableWidgetItem(ip);
                QTableWidgetItem *itemchecktime = new QTableWidgetItem(checktime);
                QTableWidgetItem *itemName = new QTableWidgetItem(deviceName);
                QTableWidgetItem *itemConfig = new QTableWidgetItem("配置");

                // 强制居中对齐
                itemId->setTextAlignment(Qt::AlignCenter);
                itemIp->setTextAlignment(Qt::AlignCenter);
                itemName->setTextAlignment(Qt::AlignCenter);
                itemConfig->setTextAlignment(Qt::AlignCenter);
                itemchecktime->setTextAlignment(Qt::AlignCenter);

                QFont font = itemConfig->font();
                font.setUnderline(true);  // 开启下划线
                itemConfig->setFont(font);
                itemConfig->setFlags(itemConfig->flags() | Qt::ItemIsSelectable | Qt::ItemIsEnabled);//允许点击

                ui->tableWidget->setItem(row, 0, itemId);
                ui->tableWidget->setItem(row, 2, itemIp);
                ui->tableWidget->setItem(row, 1, itemName);
                ui->tableWidget->setItem(row, 4, itemConfig);
                ui->tableWidget->setItem(row, 5, itemchecktime);
            }
        }
    }
    file.close();
}


// 点击事件槽函数
// void DialogInstruction::onTableItemClicked(QTableWidgetItem *item)
// {

//     if(item->column() == 4 && item->text() == "配置")
//     {
//         int row = item->row();
//         QTableWidgetItem *ipItem = ui->tableWidget->item(row,2);
//         if (!ipItem) {
//             qDebug() << "IP项为空！";
//             return;
//         }

//         QString ip = ipItem->text();
//         Ipconfig *ipDialog = new Ipconfig(this);
//         ipDialog->setWindowTitle("IP配置");
//         ipDialog->setOldIp(ip);
//         ipDialog->exec(); // 模态显示
//     }
// }


void DialogInstruction::onTableItemClicked(QTableWidgetItem *item)
{
    if(item->column() == 4 && item->text() == "配置")
    {
        int row = item->row();
        QTableWidgetItem *ipItem = ui->tableWidget->item(row,2);
        QTableWidgetItem *nameItem = ui->tableWidget->item(row,1);

        if (!ipItem) return;

        QString ip = ipItem->text();
        QString deviceName = nameItem ? nameItem->text() : "未知设备";

        //读取端口号
        QString port;
        QString xmlPath = QCoreApplication::applicationDirPath() + "/config/canshu.xml";
        QFile file(xmlPath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QXmlStreamReader reader(&file);
            while (!reader.atEnd() && !reader.hasError()) {
                if (reader.readNextStartElement() && reader.name() == "TreeNode") {
                    if (reader.attributes().hasAttribute("profile") &&
                        reader.attributes().value("text") == deviceName)
                    {
                        port = reader.attributes().value("port").toString();
                        break;
                    }
                }
            }
            file.close();
        }

        // 自定义 IP 配置窗口
        QDialog dlg(this);
        dlg.setWindowTitle("IP地址修改");
        dlg.setFixedSize(514, 273);

        // 主布局
        QVBoxLayout *mainLayout = new QVBoxLayout(&dlg);
        mainLayout->setSpacing(20);
        mainLayout->setContentsMargins(40,20,40,40);

        // 统一标签宽度
        const int labelWidth = 70;
        const int labelHeiget = 30;
        // 设备名称（整行）
        QHBoxLayout *layoutDevice = new QHBoxLayout;
        QLabel *labDevice = new QLabel("设备名称：");
        labDevice->setMinimumWidth(labelWidth);
        QLabel *labDeviceName = new QLabel(deviceName);
        labDeviceName->setStyleSheet("font-weight:bold; font-size:14px;");
        layoutDevice->addWidget(labDevice);
        layoutDevice->addWidget(labDeviceName);
        layoutDevice->addStretch();
        mainLayout->addLayout(layoutDevice);

        // ===================== 左右分栏布局 =====================
        QHBoxLayout *ipPortLayout = new QHBoxLayout; // 左右大布局
        QVBoxLayout *leftLayout = new QVBoxLayout;   // 左侧：IP
        QVBoxLayout *rightLayout = new QVBoxLayout;  // 右侧：端口
        ipPortLayout->addLayout(leftLayout);
        ipPortLayout->addSpacing(30); // 左右间距
        ipPortLayout->addLayout(rightLayout);
        ipPortLayout->addStretch();

        // -------------------- 左侧：IP 相关 --------------------
        // 原始IP
        QHBoxLayout *layoutOldIp = new QHBoxLayout;
        QLabel *labOldIp = new QLabel("原始IP地址：");
        labOldIp->setMinimumWidth(labelWidth);
        labOldIp->setMinimumHeight(labelHeiget);
        QLabel *labOldIpVal = new QLabel(ip);
        labOldIpVal->setStyleSheet("font-weight:bold; color:#d9534f;");
        layoutOldIp->addWidget(labOldIp);
        layoutOldIp->addWidget(labOldIpVal);
        layoutOldIp->addStretch();
        leftLayout->addLayout(layoutOldIp);

        // 修改IP
        QHBoxLayout *layoutNewIp = new QHBoxLayout;
        QLabel *labNewIp = new QLabel("修改IP地址：");
        labNewIp->setMinimumWidth(labelWidth);
        labOldIp->setMinimumHeight(labelHeiget);
        QLineEdit *editNewIp = new QLineEdit();
        layoutNewIp->addWidget(labNewIp);
        layoutNewIp->addWidget(editNewIp);
        layoutNewIp->addStretch();
        leftLayout->addLayout(layoutNewIp);

        // -------------------- 右侧：端口 相关 --------------------
        // 原始端口
        QHBoxLayout *layoutOldPort = new QHBoxLayout;
        QLabel *labOldPort = new QLabel("原始端口：");
        labOldPort->setMinimumWidth(labelWidth);
        labOldIp->setMinimumHeight(labelHeiget);
        QLabel *labOldPoVal = new QLabel(port);
        labOldPoVal->setStyleSheet("font-weight:bold; color:#d9534f;");
        layoutOldPort->addWidget(labOldPort);
        layoutOldPort->addWidget(labOldPoVal);
        layoutOldPort->addStretch();
        rightLayout->addLayout(layoutOldPort);

        // 修改端口
        QHBoxLayout *layoutNewPort = new QHBoxLayout;
        QLabel *labNewPort = new QLabel("修改端口：");
        labNewPort->setMinimumWidth(labelWidth);
        labOldIp->setMinimumHeight(labelHeiget);
        QLineEdit *editNewPort = new QLineEdit();
        layoutNewPort->addWidget(labNewPort);
        layoutNewPort->addWidget(editNewPort);
        layoutNewPort->addStretch();
        rightLayout->addLayout(layoutNewPort);

        // 加入主布局
        mainLayout->addLayout(ipPortLayout);

        // ===================== 按钮区域 =====================
        QHBoxLayout *btnLayout = new QHBoxLayout;
        QPushButton *btnOk = new QPushButton("确认");
        QPushButton *btnCancel = new QPushButton("取消");
        btnCancel->setObjectName("cancel");
        btnOk->setMinimumWidth(100);   // 最小宽度100
        btnCancel->setMinimumWidth(100);
        btnLayout->addStretch();
        btnLayout->addWidget(btnOk);
        btnLayout->addSpacing(20);
        btnLayout->addWidget(btnCancel);
        btnLayout->addStretch();
        mainLayout->addSpacing(20);
        mainLayout->addLayout(btnLayout);

        // 按钮绑定
        connect(btnCancel, &QPushButton::clicked, &dlg, &QDialog::reject);
        connect(btnOk, &QPushButton::clicked, [&](){
            QString newIp = editNewIp->text().trimmed();
            QString newPort = editNewPort->text().trimmed();

            if(newIp.isEmpty()) return;

            // 更新表格显示
            ui->tableWidget->item(row,2)->setText(newIp);

            // 保存到XML（自动替换IP + 端口）
            QString xmlPath = QCoreApplication::applicationDirPath() + "/config/canshu.xml";
            QFile file(xmlPath);
            if(file.open(QIODevice::ReadOnly | QIODevice::Text)){
                QString content = file.readAll();
                file.close();

                // 替换IP
                QRegularExpression rxIp(QStringLiteral(R"(<TreeNode text="%1"([^>]*?)ip="[^"]*")").arg(deviceName));
                content.replace(rxIp, QStringLiteral(R"(<TreeNode text="%1"\1ip="%2")").arg(deviceName).arg(newIp));

                // 替换端口（新增）
                if(!newPort.isEmpty()){
                    QRegularExpression rxPort(QStringLiteral(R"(<TreeNode text="%1"([^>]*?)port="[^"]*")").arg(deviceName));
                    content.replace(rxPort, QStringLiteral(R"(<TreeNode text="%1"\1port="%2")").arg(deviceName).arg(newPort));
                }

                if(file.open(QIODevice::WriteOnly | QIODevice::Text)){
                    file.write(content.toUtf8());
                    file.close();
                }
            }

            dlg.accept();
        });

        // 弹出窗口
        dlg.exec();
    }
}


//点击自检
void DialogInstruction::onCheckbtnClicked()
{
    // 获取选中行
    int row = ui->tableWidget->currentRow();
    if (row < 0) {
        return;
    }

    // 获取当前时间
    QString currentTime = QDateTime::currentDateTime().toString("yyyy/MM/dd HH:mm:ss");

    // 更新表格显示（居中）
    QTableWidgetItem *itemCheck = new QTableWidgetItem(currentTime);
    itemCheck->setTextAlignment(Qt::AlignCenter);
    ui->tableWidget->setItem(row, 5, itemCheck);

    // 获取设备名称
    QString deviceName = ui->tableWidget->item(row, 1)->text();
    QString xmlPath = QCoreApplication::applicationDirPath() + "/config/canshu.xml";

    // 读取XML
    QFile file(xmlPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }
    QString content = file.readAll();
    file.close();

    // 替换 checktime
    QRegularExpression rx(
        QStringLiteral(R"(<TreeNode text="%1"([^>]*?)checktime="[^"]*")").arg(deviceName)
        );
    content.replace(rx, QStringLiteral(R"(<TreeNode text="%1"\1checktime="%2")")
                            .arg(deviceName).arg(currentTime));

    // 如果没有 checktime
    QRegularExpression rx2(
        QStringLiteral(R"(<TreeNode text="%1"([^>]*?)(?=>))").arg(deviceName)
        );
    if (!rx.match(content).hasMatch()) {
        content.replace(rx2, QStringLiteral(R"(<TreeNode text="%1"\1 checktime="%2")")
                            .arg(deviceName).arg(currentTime));
    }

    // 保存回XML
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(content.toUtf8());
        file.close();
    }
}


// 点击全部自检
void DialogInstruction::onAllCheckbtnClicked()
{
    // 1. 获取当前时间
    QString currentTime = QDateTime::currentDateTime().toString("yyyy/MM/dd HH:mm:ss");
    int rowCount = ui->tableWidget->rowCount();

    if (rowCount <= 0)
        return;

    // 2. 更新表格所有行
    for (int i = 0; i < rowCount; i++)
    {
        QTableWidgetItem *itemCheck = new QTableWidgetItem(currentTime);
        itemCheck->setTextAlignment(Qt::AlignCenter);
        ui->tableWidget->setItem(i, 5, itemCheck);
    }

    // 3. 读取 XML
    QString xmlPath = QCoreApplication::applicationDirPath() + "/config/canshu.xml";
    QFile file(xmlPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;

    QString content = file.readAll();
    file.close();

    //更新 checktime
    QRegularExpression rxExist(R"(checktime="[^"]*")");
    content.replace(rxExist, QStringLiteral("checktime=\"%1\"").arg(currentTime));

    // ===================== 保存 XML =====================
    if (file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        file.write(content.toUtf8());
        file.close();
    }
}
