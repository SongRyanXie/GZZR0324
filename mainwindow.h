#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "ui_mainwindow.h"
#include <QShowEvent>
#include "faulttreeloader.h"
#include "QtLogger.h"
#include "treemodel.h"
#include "comboboxdelegate.h"
#include "elog.h"
#include "DialogInstruction.h"
#include "userconfig.h"
#include "customtreeview.h"
#include "SourceTreeView.h" // 自定义源端TreeView
#include "udpworker.h"

#include <QGridLayout>
#include <QVBoxLayout>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QDropEvent>
#include <QDragMoveEvent>
#include <QMouseEvent>
#include <QDir>
#include <QPropertyAnimation>
#include <QEasingCurve>
#include <QDebug>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QLabel>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QStyleFactory>
#include <QPoint>
#include <QRect>
#include <QMessageBox>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QBrush>
#include <QAbstractItemView>
#include <QRegularExpression>
#include <QTableWidgetItem>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QCoreApplication>
#include <QTimer>
#include <QColor>
#include <QCheckBox>
#include <QStack>
#include <QQueue>
#include <QThread>
#include <QHeaderView>
#include <QStyle>
#include <QFileDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QButtonGroup>
#include <QInputDialog>
#include <QClipboard>
#include <QShortcut>
#include <QDomDocument>

struct BitSegmentInfo {
    int byteIndex = 0;      // 字节索引（0基）
    int bitOffset = 0;      // 位偏移
    int bitLength = 0;      // 位长度
    QString fixedValue;     // 固定值
    QString paramKey;       // 参数Key
    QString mapKey;         // 映射表Key
};

struct ParamByteInfo {
    int index = 0;          // 起始字节索引（0基）
    int byteLength = 1;     // 字节长度
    QString paramKey;       // 参数Key
    QSysInfo::Endian endian = QSysInfo::BigEndian; // 端序
    double scale = 1.0;     // 缩放比例
};

struct CommandRuleInfo {
    QString faultKey;                       // 故障Key
    QMap<int, QByteArray> fixedBytes;       // 固定值字节 <索引, 字节数组>
    QList<BitSegmentInfo> bitSegments;      // 位段配置
    QList<ParamByteInfo> paramBytes;        // 参数字节配置
};

// 预览信息结构
struct DropPreviewInfo {
    QString fullPath;
    QString faultKey;
    QString profileKey;
    int targetRow = -1;
    QString sourceNodeId;
    QString currentFullPath;
    QString currentTopParentName;
    QString currentThirdLevelName;
    bool isPreview = false;
    bool isInsertAsChild = false;
    int parentAbsRow = -1;

    DropPreviewInfo() = default;
};

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE


class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();
    // 成员函数声明：
    QMap<QString, QMap<QString, CommandRuleInfo>> parseCommandRules(const QString &xmlPath);
    QMap<QString, QMap<QString, QMap<QString, QString>>> parseMappingTables(const QString &xmlPath);
    QMap<QString, QString> getInputParamValues(QMap<QString, QString> &paramTextMap);


private slots:
    void showEvent(QShowEvent *) override; // 重写显示

    void toggleDrawer(bool forceExpand = false);// 抽屉切换槽函数

    void onaddbtnclicked();//点击按钮增加表格行

    void ondeletebtnclicked();//点击按钮删除表格行

    void onLogUpdated(LogLevel level, const QString& time, const QString& content);// 接收日志信号，更新表格UI

    void on_instructconfig_triggered();//点击仪器配置

    void on_userconfig_triggered();//点击权限修改

    void onUdpDataReceived(const QString &data, const QString &ip, quint16 port);//Udp接收数据

    void setInjectorIconToState2(const QString &injectorName);//上线设置为图标

    void setInjectorIconToState1(const QString &injectorName); // 掉线恢复为图标

    void onUdpHeartbeatTimeout(const QString &ip);//心跳超时处理

    void onTreeView2Drop(const QString &fullPath, const QString &faultKey, const QString &profileKey, int row, const QString &sourceNodeId, const QModelIndex &dropParentIndex); // 拖拽完成接收信息

    void onConfirmParamBtnClicked(); // 确认参数并写入表格

    void onStopButtonClicked();//点击停止按钮

    void onTreeView2Clicked(const QModelIndex &index);

    void fillControlWithValue(QWidget *widget, const FaultControlInfo &control, const QVariantMap &paramValues, const QVariantMap &paramTextMap);

    void onSavepushbuttonClicked();//点击保存按钮

    void loadFaultDataFromJson(const QString &filePath);//点击导入json

    void onRefreshBtnclicked();//点击刷新树状图按钮

    void onSuojinClicked(); // 收缩treeview

    void onZhankaiClicked(); // 展开treeview

    void onSuojin2Clicked(); // 收缩treeview_2

    void onZhankai2Clicked(); // 展开treeview_2

    void onUpButtonClicked(); // 向上treeview_2

    void onDownButtonClicked(); // 向下treeview_2

    void onLeftButtonClicked(); // 向左treeview_2

    void onRightButtonClicked(); // 向右treeview_2

    void onClearButtonClicked(); // 清空treeview_2

    void onClearOnlineTimeout();//定时器清理设备

    void onSearchButtonClicked();//查找定位树状图设备

    void onSaveasbuttonClicked();//另存为

    void onNewprobuttonClicked();//新建

    void onImportbtnclicked();//导入

    void onSingleRunButtonClicked();//单次运行

    void onDelayButtonClicked();// 点击按钮弹出延时设置对话框

    void onAutoRunTimeout();//自动延时

    void onRunButtonClicked();//点击执行

    void startAutoRun();//自动开始

    void stopAutoRun();//自动结束

    void onRowDurationTimeout();//单行时长结束后自动跳转到下一行

    void copyTreeViewRow();//复制选中行

    void pasteTreeViewRow();//粘贴

    void onUndoButtonClicked();//撤销

    void onQuitClicked();//点击退出



private:
    Ui::MainWindow *ui;

    UdpWorker *udp = nullptr;

    bool isExpanded; // 标记抽屉是否展开

    FaultTreeLoader *m_treeLoader; // 故障树加载器

    DropPreviewInfo m_previewDropInfo;

    QWidget* createControlWidget(const FaultControlInfo &control); // 创建参数输入控件

    TreeModel *m_customTreeModel;       // 自定义TreeModel（适配拖拽）

    QString m_currentFaultKey;       // 当前拖拽节点的faultKey

    QString m_currentProfileKey;     // 当前拖拽节点的profileKey

    int m_currentTableRow = -1;      // 当前拖拽节点在表格中的行号

    QString m_currentInjectorName;// 存储当前拖拽节点的顶级父节点名称（故障注入器）

    QString m_currentFaultMode; // 存储故障模式（短路/断路等）

    QString m_currentFullPath;       // 完整路径（ARINC419总线故障注入器-电气层-共模电压调节）

    QString m_currentTopParentName;  // 顶级父节点名称（ARINC419总线故障注入器）

    QString m_currentThirdLevelName; // 第三级名称（故障模式列）

    int m_editingRow = -1;// 保存当前选中的行号

    QMap<QString, QVariantMap> m_rowMetadata; // 保存每行的元数据（行号 → 故障信息）treeview_2的

    QSet<QString> m_onlineInjectors; // 存储当前在线的故障注入器标识

    QModelIndex m_currentDropParentIndex;  // 拖拽时的父节点索引

    QTimer* m_clearOnlineTimer;      // 超时清理定时器（替代原心跳超时的全掉线逻辑）

    QMap<QString, QMap<QString, CommandRuleInfo>> m_deviceCommandRules; // 按设备分类的指令规则（profileKey -> faultKey -> 规则）

    QMap<QString, QMap<QString, QMap<QString, QString>>> m_deviceMappingTables;    // 按设备分类的映射表（profileKey -> mapKey -> paramValue -> cmdValue）

    QList<QModelIndex> m_matchNodeList; // 缓存所有匹配的节点索引

    int m_currentMatchIndex; // 当前定位的节点索引

    QString m_lastSaveFilePath;//记录最后一次导入/保存的文件路径

    int m_currentSendRow = -1; // 当前发送到第几行（初始为-1，未开始）

    int m_delayTime = 0;//延时时间

    QTimer *m_autoRunTimer;      // 自动执行定时器

    int m_autoRunCurrentRow;     // 自动执行当前行号

    bool m_isAutoRunning = false;// 自动执行状态标记

    QMap<int, int> m_rowDurationMap; // 存储每行的持续时间（行号 -> 持续时间ms）

    QTimer *m_rowDurationTimer;      // 单行持续时间定时器

    bool m_isRowRunning;             // 单行是否正在执行

    bool m_isFirstRun = true;          // 是否是首次执行

    QStack<QPair<QStandardItemModel*, QVariantMap>> m_undoStack; // 撤销栈

    bool m_isUndoing = false;// 记录是否正在执行撤销

    using UndoItem = std::pair<QStandardItemModel*, QPersistentModelIndex>;


    int m_lastDeletedRow; // 单次删除的行缓存（用于撤销）

    QVariantMap m_lastDeletedMetadata;

    QList<QStandardItem*> m_lastDeletedRowData;

    QQueue<QModelIndex> m_autoRunQueue;

    bool m_isSingleRunning = false; // 防止重复点击

    void syncWidget7WidthToTableView(); // 同步widget_7宽度到tableView

    void initLogTable();// 初始化日志表格

    void clearGridLayout(QGridLayout *layout); // 清空gridLayout控件

    void resizeEvent(QResizeEvent *event) override;// 重写窗口缩放事件

    bool eventFilter(QObject *watched, QEvent *event) override; // 事件过滤器

    void parseNodeLevelNames(const QModelIndex &nodeIndex, QString &firstLevelName, QString &secondLevelName, QString &currentNodeName);

    QModelIndex findNodeByKeys(QStandardItemModel *model, const QModelIndex &parentIndex, const QString &faultKey, const QString &profileKey); // 根据faultKey/profileKey查找原节点

    QByteArray assembleFaultCommand(const QString &profileKey, const QString &faultKey);

    void sendCommandToDevice(const QByteArray &cmd);

    QByteArray valueToHexBytes(qint64 value, int byteCount, bool bigEndian = true);

    bool searchTreeNodes(QStandardItem *parentItem, const QString &searchText, QModelIndex &targetIndex); // 递归搜索节点

    void collectAllMatchNodes(QStandardItem *parentItem, const QString &searchText);

    void locateToNode(const QModelIndex &nodeIndex);

    void showMultiMatchDialog(const QString &searchText);

    void updateDurationControlStatus(const QString &injectTypeText);

    int getAbsoluteRow(const QModelIndex &index);

    QString getTreeItemUniqueKey(const QModelIndex &idx);

    void clearAllProjectData();//清空内部数据

    void executeNodeWithDelay(const QList<QModelIndex>& executeList, QStandardItemModel* model);// 用于按顺序执行每个节点

    void saveUndoSnapshot();       // 保存快照

    void updateCommandPreview(const QModelIndex &index);//显示指令

    void showCommandFormat(const QString &profileKey, const QString &faultKey);//指令格式

    void generateParamCalcTip(const QString &profileKey, const QString &paramKey, double inputValue);// 生成参数计算提示

};

#endif // MAINWINDOW_H
