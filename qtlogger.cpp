#include "QtLogger.h"
#include <cstdarg>
#include <cstdio>

// 单例实现
QtLogger* QtLogger::getInstance()
{
    static QtLogger instance;
    return &instance;
}

QtLogger::QtLogger(QObject *parent)
    : QObject(parent)
{
}

// 调试日志（
void QtLogger::debug(QString format, ...)
{
    va_list args;
    va_start(args, format);
    log(LogDebug, format, args);
    va_end(args);
}

// 信息日志
void QtLogger::info(QString format, ...)
{
    va_list args;
    va_start(args, format);
    log(LogInfo, format, args);
    va_end(args);
}

// 警告日志
void QtLogger::warn(QString format, ...)
{
    va_list args;
    va_start(args, format);
    log(LogWarn, format, args);
    va_end(args);
}

// 错误日志
void QtLogger::error(QString format, ...)
{
    va_list args;
    va_start(args, format);
    log(LogError, format, args);
    va_end(args);
}

// 日志处理（格式化+发送信号）
void QtLogger::log(LogLevel level, QString format, va_list args)
{
    QMutexLocker locker(&m_mutex); // 保证多线程下日志安全

    // 格式化日志内容
    char buf[1024] = {0};
    vsnprintf(buf, sizeof(buf)-1, format.toUtf8().data(), args);
    QString content = QString::fromUtf8(buf);

    //  获取时间
    QString timeStr = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");

    // 发送信号更新UI（异步）
    emit logUpdated(level, timeStr, content);
}
