#ifndef UDPWORKER_H
#define UDPWORKER_H

#include <QObject>
#include <QUdpSocket>
#include <QTimer>

class UdpWorker : public QObject
{
    Q_OBJECT
public:
    explicit UdpWorker(QObject *parent = nullptr);
    bool init(quint16 localPort);
    void sendData(const QString &data, const QString &targetIp, quint16 targetPort);//字符串

    bool sendData(const QByteArray &data, const QString &targetIp, quint16 targetPort);//30字节

    void setHeartbeatTimeout(int timeoutMs);

    void startAutoSendIdn(const QString &ip, quint16 port, int intervalMs = 1000);

signals:
    void dataReceive(const QString &data, const QString &ip, quint16 port);
    void heartbeatTimeout(const QString &ip);

private slots:
    void onReceive();
    void onHeartbeatTimeout();
    void sendIdn();

private:

    void resetHeartbeatTimer();

private:

    QUdpSocket *m_udpSocket = nullptr;
    QTimer *m_heartbeatTimer = nullptr;
    QTimer *m_idnTimer = nullptr;       // 定时发IDN的定时器
    QString m_targetIp;                 // 目标IP
    quint16 m_targetPort = 0;           // 目标端口
    int m_heartbeatTimeoutMs = 1000;    // 默认超时5秒

};

#endif // UDPWORKER_H
