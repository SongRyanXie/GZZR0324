#ifndef QTLOGGER_H
#define QTLOGGER_H

#include <QObject>
#include <QString>
#include <QMutex>
#include <QDateTime>

// 日志级别枚举
enum LogLevel {
    LogDebug,
    LogInfo,
    LogWarn,
    LogError
};

class QtLogger : public QObject
{
    Q_OBJECT
public:
    // 单例模式
    static QtLogger* getInstance();

    void debug(QString format, ...);
    void info(QString format, ...);
    void warn(QString format, ...);
    void error(QString format, ...);

signals:
    // 日志更新信号
    void logUpdated(LogLevel level, const QString& time, const QString& content);

private:
    explicit QtLogger(QObject *parent = nullptr);
    ~QtLogger() = default;

    // 日志处理函数
    void log(LogLevel level, QString format, va_list args);

    QMutex m_mutex;
};

// 全局宏定义
#define qtLogDebug(...) QtLogger::getInstance()->debug(__VA_ARGS__)
#define qtLogInfo(...)  QtLogger::getInstance()->info(__VA_ARGS__)
#define qtLogWarn(...)  QtLogger::getInstance()->warn(__VA_ARGS__)
#define qtLogError(...) QtLogger::getInstance()->error(__VA_ARGS__)

#endif // QTLOGGER_H
