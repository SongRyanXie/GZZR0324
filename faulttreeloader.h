#ifndef FAULTTREELOADER_H
#define FAULTTREELOADER_H
#include <QObject>
#include <QTreeView>
#include <QStandardItemModel>
#include <QXmlStreamReader>

struct FaultControlInfo
{
    QString name;       // 参数名称（如"通道选择"）
    QString type;       // 参数类型（enum/double）
    QString key;        // 参数标识
    QString defaultValue; // 默认值
    QString minValue;   // 最小值（double类型有效）
    QString maxValue;   // 最大值（double类型有效）
    QMap<QString, QString> enumValues; // 枚举值（value->text）
    QMap<QString, QString> checkboxValues;//复选框类型（ value = text）
    QStringList checkedValues; //默认勾选的列表
};
struct FaultTypeConfig
{
    QString name;               // 故障类型名称（如"断路"）
    QString key;                // 故障类型key（如"open_circuit"）
    QList<FaultControlInfo> controls; // 参数列表
};

struct DeviceProfileConfig {
    QString name;               // 设备名称（如"1号故障注入器"）
    QString profileKey;         // 设备标识（如"device1"）
    QMap<QString, FaultTypeConfig> faultConfigs; // faultKey -> 故障参数
};

class FaultTreeLoader : public QObject
{
    Q_OBJECT
public:
    FaultTreeLoader(QObject *parent = nullptr);

    bool loadFaultTree(const QString &xmlPath,QTreeView *treeView);//加载树节点
    bool loadDeviceProfiles(const QString &xmlFilePath);
    QList<FaultControlInfo> getFaultControls(const QString &profileKey, const QString &faultKey);

private:
    void parseTreeNode(QXmlStreamReader &xmlReader, QStandardItem *parentItem, QStandardItemModel *model, QString parentProfile = "");

    void parseDeviceProfiles(QXmlStreamReader &xmlReader);// 解析DeviceProfiles

    void parseFaultType(QXmlStreamReader &xmlReader, DeviceProfileConfig &deviceConfig);// 解析单个故障类型的参数

private:
    QList<QStandardItem*> m_expandItems; // 存储需要展开的item，不是index（index在item加入模型前无效）

    QMap<QString, DeviceProfileConfig> m_deviceProfiles; // 存储设备参数配置profileKey -> 设备配置
};

#endif // FAULTTREELOADER_H
