#ifndef DIALOGINSTRUCTION_H
#define DIALOGINSTRUCTION_H

#include <QDialog>
#include <QTableWidgetItem>
#include "udpworker.h"

namespace Ui {
class DialogInstruction;
}

class DialogInstruction : public QDialog
{
    Q_OBJECT

public:
    explicit DialogInstruction(QWidget *parent = nullptr);
    ~DialogInstruction();

private slots:
    void onTableItemClicked(QTableWidgetItem *item);
    void loadDeviceListFromXml();//加载xml
    void onCheckbtnClicked();//点击自检
    void onAllCheckbtnClicked();//点击全部自检


private:

    Ui::DialogInstruction *ui;

    UdpWorker *m_udpWorker;

    void updateOnlineStatus(const QString &ip, bool online);
};

#endif // DIALOGINSTRUCTION_H
