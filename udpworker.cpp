#include "udpworker.h"

UdpWorker::UdpWorker(QObject *parent):QObject(parent)
{
    m_udpSocket = new QUdpSocket(this);
    m_heartbeatTimer = new QTimer(this);
    m_idnTimer = new QTimer(this); // 先new，再connect！
    m_heartbeatTimer->setSingleShot(true);//单次触发
    connect(m_udpSocket, &QUdpSocket::readyRead, this, &UdpWorker::onReceive);
    connect(m_heartbeatTimer, &QTimer::timeout, this, &UdpWorker::onHeartbeatTimeout);//超时信号
    connect(m_idnTimer, &QTimer::timeout, this, &UdpWorker::sendIdn);
}

bool UdpWorker::init(quint16 localPort)
{
    // 绑定端口并打印结果
    bool bindOk = m_udpSocket->bind(QHostAddress::AnyIPv4, localPort);
    return bindOk;
}

//设置心跳超时时间
void UdpWorker::setHeartbeatTimeout(int timeoutMs)
{
    m_heartbeatTimeoutMs = timeoutMs;
}

//重置心跳定时器
void UdpWorker::resetHeartbeatTimer()
{
    if(m_heartbeatTimer)
    {
        m_heartbeatTimer->start(m_heartbeatTimeoutMs);
    }
}

//字符串指令
void UdpWorker::sendData(const QString &data, const QString &targetIp, quint16 targetPort)
{
    if (!m_udpSocket)  return;

    QHostAddress destIp(targetIp);

    if (destIp.isNull())  return;

    if (targetPort == 0 || targetPort > 65535)  return;

    if (data.isEmpty()) return;

    QByteArray sendData = data.toUtf8();

    // 发送UDP数据包
    qint64 sentBytes = m_udpSocket->writeDatagram(
        sendData,          // 要发送的字节数据
        destIp,            // 目标IP
        targetPort         // 目标端口
        );

    if (sentBytes == -1) {
        qDebug() << "[UDP错误] 发送失败：" << m_udpSocket->errorString();
    } else if (sentBytes != sendData.size()) {
        qDebug() << "[UDP警告] 数据未完全发送：发送" << sentBytes << "字节/总计" << sendData.size() << "字节";
    }
    m_targetIp = targetIp;
    resetHeartbeatTimer();
}


//字节指令30字节
bool UdpWorker::sendData(const QByteArray &data, const QString &targetIp, quint16 targetPort)
{
    if (!m_udpSocket)  return false;

    QHostAddress destIp(targetIp);
    if (destIp.isNull())  return false;

    if (targetPort == 0 || targetPort > 65535)  return false;

    if (data.isEmpty()) return false;

    // 发送原始字节数组（核心：直接发送QByteArray，无需编码转换）
    qint64 sentBytes = m_udpSocket->writeDatagram(
        data,          // 原始二进制数据
        destIp,        // 目标IP
        targetPort     // 目标端口
        );

    if (sentBytes == -1) {
        qDebug() << "[UDP错误] 发送失败：" << m_udpSocket->errorString();
        return false;
    } else if (sentBytes != data.size()) {
        qDebug() << "[UDP警告] 数据未完全发送：发送" << sentBytes << "字节/总计" << data.size() << "字节";
        return false;
    }

    m_targetIp = targetIp;
    m_targetPort = targetPort; // 补充：记录目标端口
    resetHeartbeatTimer();
    return true;
}


void UdpWorker::onReceive()
{
    while (m_udpSocket->hasPendingDatagrams()) {
        QByteArray buf;
        buf.resize(m_udpSocket->pendingDatagramSize());
        QHostAddress fromIp;  // 存储发送方IP
        quint16 fromPort;     // 存储发送方端口

        // 读取UDP数据到缓冲区
        m_udpSocket->readDatagram(buf.data(),buf.size(),&fromIp,&fromPort);
        buf = buf.replace('\0',"");//去掉空字符
        buf = buf.trimmed();//去掉首位换行/空格等
        QString recvStr = QString::fromUtf8(buf);
        emit dataReceive(recvStr, fromIp.toString(),fromPort);//发送信号
        resetHeartbeatTimer();//收到数据后重置心跳定时器
    }
}

void UdpWorker::onHeartbeatTimeout()
{
    emit heartbeatTimeout(m_targetIp);//发送超时信号
}

void UdpWorker::sendIdn()
{
    if (m_targetIp.isEmpty() || m_targetPort == 0)
        return;
    // 显式将const char[]转为QString，明确调用字符串版本
    sendData(QString("*IDN?"), m_targetIp, m_targetPort);
}

void UdpWorker::startAutoSendIdn(const QString &ip, quint16 port, int intervalMs)
{
    m_targetIp = ip;
    m_targetPort = port;
    m_idnTimer->start(intervalMs);
    sendIdn(); // 立即发一次
}
