#include "treemodel.h"
#include <QDataStream>
#include <QDebug>
#include <QIODevice>
#include <QStandardItem>

// 定义自定义MIME类型（类内静态常量，确保全局唯一）
const QString TreeModel::CUSTOM_MIME_TYPE = "application/x-fault-tree-item";

TreeModel::TreeModel(QObject *parent)
    : QStandardItemModel(parent)
{
}

// 仅允许拖拽数据出去，禁止接收拖拽
Qt::ItemFlags TreeModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags defaultFlags = QStandardItemModel::flags(index);
    if (index.isValid()) {

        return (defaultFlags | Qt::ItemIsDragEnabled) & ~Qt::ItemIsDropEnabled;
    } else {
        return defaultFlags;
    }
}

// 声明支持的MIME类型（关键：只返回自定义类型，移除默认类型）
QStringList TreeModel::mimeTypes() const
{
    QStringList types;
    types << CUSTOM_MIME_TYPE;
    return types;
}

// 生成拖拽数据（强化版，确保只写入自定义数据）
QMimeData *TreeModel::mimeData(const QModelIndexList &indexes) const
{
    // 关键修改3：不调用父类的mimeData，完全自定义
    QMimeData *mimeData = new QMimeData();
    QByteArray encoded;
    QDataStream stream(&encoded, QIODevice::WriteOnly);

    if (indexes.isEmpty()) {
        qWarning() << "[源节点] 拖拽索引列表为空";
        return mimeData;
    }

    const QModelIndex &index = indexes.first();
    if (!index.isValid()) {
        qWarning() << "[源节点] 拖拽索引无效";
        return mimeData;
    }

    // 读取XML加载的节点数据（增加空值判断）
    QString text = data(index, Qt::DisplayRole).toString();
    QString faultKey = data(index, Qt::UserRole).toString();
    QString profileKey = data(index, Qt::UserRole + 4).toString();
    QString iconState1 = data(index, Qt::UserRole + 1).toString();
    QString iconState2 = data(index, Qt::UserRole + 2).toString();

    // 空值校验
    if (text.isEmpty() || faultKey.isEmpty() || profileKey.isEmpty()) {
        qWarning() << "[源节点] 核心数据为空，无法生成拖拽数据";
        return mimeData;
    }

    QString sourceNodeId = QString("%1_%2_%3").arg(faultKey).arg(profileKey).arg(text);

    // 写入数据流
    stream << text << faultKey << profileKey << iconState1 << iconState2 << sourceNodeId;

    // 设置自定义MIME数据
    mimeData->setData(CUSTOM_MIME_TYPE, encoded);

    // 关键验证：确认MIME格式设置成功
    mimeData->hasFormat(CUSTOM_MIME_TYPE);

    return mimeData;
}

// 关键新增：重写dropMimeData，禁止模型接收拖拽（源端不需要接收）
bool TreeModel::dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent)
{
    Q_UNUSED(data);
    Q_UNUSED(action);
    Q_UNUSED(row);
    Q_UNUSED(column);
    Q_UNUSED(parent);
    // 源端拒绝所有拖拽操作
    return false;
}

