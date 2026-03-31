#ifndef SOURCETREEVIEW_H
#define SOURCETREEVIEW_H

#include <QTreeView>
#include <QDrag>
#include <QMouseEvent>
#include <QMimeData>
#include <QDebug>
#include <QApplication>
#include <QStyle>
#include <QStandardItemModel>

// 源端TreeView：手动触发自定义MIME拖拽
class SourceTreeView : public QTreeView
{
    Q_OBJECT
public:
    explicit SourceTreeView(QWidget *parent = nullptr) : QTreeView(parent)
    {
        setDragEnabled(true);       // 开启拖拽（但重写鼠标事件）
        setAcceptDrops(false);      // 禁止接收拖拽
        setSelectionMode(QAbstractItemView::SingleSelection); // 仅单选
    }

private:
    // 新增：获取节点的完整层级名称（顶级-父-子）
    QString getNodeFullPath(const QModelIndex &index)
    {
        if (!index.isValid())
            return "";

        // 先获取当前节点名称
        QString currentText = index.data().toString();

        // 递归获取父节点路径
        QString parentPath = getNodeFullPath(index.parent());

        // 拼接：父路径 + "-" + 当前节点（如果父路径非空）
        if (!parentPath.isEmpty())
            return parentPath + "-" + currentText;
        else
            return currentText;
    }


protected:
    // 记录拖拽起始位置和索引
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_startPos = event->pos();
            m_dragIndex = indexAt(m_startPos);
        }
        QTreeView::mousePressEvent(event);
    }

    // 手动触发自定义拖拽（核心：适配CustomTreeView的MIME格式）
    void mouseMoveEvent(QMouseEvent *event) override
    {
        // 校验：左键、有效索引、移动距离足够
        if (!(event->buttons() & Qt::LeftButton)) return;
        if (!m_dragIndex.isValid()) return;
        if ((event->pos() - m_startPos).manhattanLength() < QApplication::startDragDistance()) return;

        // ========== 关键修改：适配CustomTreeView的MIME格式 ==========
        QMimeData *mimeData = new QMimeData();
        const QString CUSTOM_MIME_TYPE = "application/x-fault-tree-item";

        // 1. 获取节点基础信息
        QString nodeText = m_dragIndex.data().toString();
        QString faultKey = m_dragIndex.data(Qt::UserRole).toString();
        QString profileKey = m_dragIndex.data(Qt::UserRole + 4).toString();
        QString iconState1 = m_dragIndex.data(Qt::UserRole + 1).toString(); // 原有字段
        QString iconState2 = m_dragIndex.data(Qt::UserRole + 2).toString(); // 原有字段
        QString nodeId = QString("external_%1_%2").arg(faultKey).arg(profileKey); // 标记外部拖拽
        QString fullPath = getNodeFullPath(m_dragIndex); // 完整层级名称

        // 2. 按CustomTreeView的格式序列化（必须和目标端解析顺序一致）
        QByteArray encodedData;
        QDataStream stream(&encodedData, QIODevice::WriteOnly);
        stream << fullPath;       // 字段1：完整层级名称（替代原nodeText）
        stream << faultKey;       // 字段2：故障key
        stream << profileKey;     // 字段3：配置key
        stream << iconState1;     // 字段4：图标状态1
        stream << iconState2;     // 字段5：图标状态2
        stream << nodeId;         // 字段6：节点ID

        // 3. 设置MIME数据
        mimeData->setData(CUSTOM_MIME_TYPE, encodedData);

        // 手动创建拖拽对象
        QDrag *drag = new QDrag(this);
        drag->setMimeData(mimeData);
        drag->setPixmap(style()->standardPixmap(QStyle::SP_FileIcon));

        // 执行拖拽
        Qt::DropAction dropAction = drag->exec(Qt::MoveAction);
        Q_UNUSED(dropAction);
    }

private:
    QPoint m_startPos;       // 拖拽起始位置
    QModelIndex m_dragIndex; // 拖拽的节点索引
};

#endif // SOURCETREEVIEW_H
