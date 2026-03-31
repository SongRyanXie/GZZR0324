#include "dialoginstruction.h"
#include "ui_dialoginstruction.h"
#include "ipconfig.h"
#include <QFont>

DialogInstruction::DialogInstruction(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::DialogInstruction)
{
    ui->setupUi(this);
    setWindowFlags(Qt::FramelessWindowHint | Qt::Dialog);
    ui->tableWidget->setColumnCount(6);
    ui->tableWidget->setHorizontalHeaderLabels({"设备ID","设备名称","IP地址","在线状态","配置","上次自检"});
    ui->tableWidget->setAlternatingRowColors(true);
    ui->tableWidget->setRowCount(10);
    ui->tableWidget->verticalHeader()->setVisible(false);
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers); // 禁止编辑
    ui->tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    for(int i = 0; i < 10; ++i)
    {
        QTableWidgetItem *item = new QTableWidgetItem("配置");
        QFont font;
        font.setUnderline(true);
        item->setFont(font);
        ui->tableWidget->setItem(i,4,item);
        // 补充：填充IP地址列（第2列），否则取ip会报错
        QString ip = QString("192.168.1.%1").arg(100 + i);
        ui->tableWidget->setItem(i, 2, new QTableWidgetItem(ip));

    }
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

    connect(ui->tableWidget,&QTableWidget::itemClicked,this,&DialogInstruction::onTableItemClicked);//点击配置按钮弹窗
    connect(ui->exit,&QPushButton::clicked,this,&DialogInstruction::close);

}

DialogInstruction::~DialogInstruction()
{
    delete ui;
}


// 点击事件槽函数
void DialogInstruction::onTableItemClicked(QTableWidgetItem *item)
{

    if(item->column() == 4 && item->text() == "配置")
    {
        int row = item->row();
        QTableWidgetItem *ipItem = ui->tableWidget->item(row,2);
        if (!ipItem) {
            qDebug() << "IP项为空！";
            return;
        }

        QString ip = ipItem->text();
        Ipconfig *ipDialog = new Ipconfig(this);
        ipDialog->setWindowTitle("IP配置");
        ipDialog->setOldIp(ip);
        ipDialog->exec(); // 模态显示
    }
}
