#include "customtreeview.h"
#include <QPainter>
#include <QDrag>
#include <QDataStream>
#include <QStandardItemModel>
#include <QModelIndex>
#include <QTimer>
#include <QStyledItemDelegate>

// 复制QStandardItem
QStandardItem* copyStandardItem(const QStandardItem *srcItem) {
    if (!srcItem) {
        return new QStandardItem("");
    }
    QStandardItem *newItem = new QStandardItem();
    newItem->setText(srcItem->text());
    newItem->setData(srcItem->data());

    newItem->setData(srcItem->data(Qt::UserRole), Qt::UserRole);
    newItem->setData(srcItem->data(Qt::UserRole + 1), Qt::UserRole + 1);  // faultKey
    newItem->setData(srcItem->data(Qt::UserRole + 2), Qt::UserRole + 2);  // profileKey
    newItem->setData(srcItem->data(Qt::UserRole + 3), Qt::UserRole + 3);  // fullPath
    newItem->setData(srcItem->data(Qt::UserRole + 4), Qt::UserRole + 4);

    // 递归复制子节点
    for (int row = 0; row < srcItem->rowCount(); ++row) {
        for (int col = 0; col < srcItem->columnCount(); ++col) {
            QStandardItem *child = srcItem->child(row, col);
            if (child) {
                newItem->setChild(row, col, copyStandardItem(child));
            }
        }
    }
    return newItem;
}

// 构造函数初始化成员变量
CustomTreeView::CustomTreeView(QWidget *parent)
    : QTreeView(parent)
    , m_draggedRow(-1)
    , m_dropIndicatorType(None)
    , m_indicatorRow(-1)
    , m_indicatorParent(QModelIndex())
    , m_draggedParent(QModelIndex())
    , m_highlightRow(-1)          // 初始化高亮行号为-1（无高亮）
    , m_highlightColor(QColor(255, 255, 153, 100)) // 浅黄色半透明高亮

{
    setAlternatingRowColors(true);
    setAcceptDrops(true);
    setDragEnabled(true);
    setDragDropOverwriteMode(false);
    setDefaultDropAction(Qt::MoveAction);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionBehavior(QAbstractItemView::SelectRows);

    QHeaderView *header = this->header();
    // header->setSectionResizeMode(QHeaderView::Stretch);
    header->setSectionResizeMode(QHeaderView::ResizeToContents);
    header->setDefaultAlignment(Qt::AlignCenter);

    setDragDropMode(QAbstractItemView::InternalMove);
    setIndentation(20);
    this->setItemDelegate(new CenterAlignDelegate(this));
}

// 更新层级内序号
void CustomTreeView::updateSerialNumbers(QStandardItemModel *model, const QModelIndex &parentIndex, const QString &parentPrefix)
{
    if (!model) {
        return;
    }

    int rowCount = model->rowCount(parentIndex);

    QStandardItem *parentItem = model->itemFromIndex(parentIndex);
    if (!parentItem) { // 若父索引无效使用隐形根节点
        parentItem = model->invisibleRootItem();
    }

    for (int row = 0; row < rowCount; ++row) {
        // 生成层级序号：根节点直接用行号，子节点拼接父前缀+行号
        QString serialNumber;
        if (parentPrefix.isEmpty()) {
            // 根节点：1, 2, 3...
            serialNumber = QString::number(row + 1);
        } else {
            // 子节点：父前缀.行号（如1.1, 1.2, 1.1.1...）
            serialNumber = QString("%1.%2").arg(parentPrefix).arg(row + 1);
        }

        // 从父项中获取指定行列的子项（序号列固定为第0列）
        QStandardItem *serialItem = parentItem->child(row, 0);

        // 核心修复：如果序号Item为空，自动创建并设置层级序号
        if (!serialItem) {
            serialItem = new QStandardItem(serialNumber);
            parentItem->setChild(row, 0, serialItem);
        } else {
            serialItem->setText(serialNumber);
        }

        // 递归更新子节点序号：传递当前节点的序号作为子节点的前缀
        QModelIndex childIndex = model->index(row, 0, parentIndex);
        if (childIndex.isValid()) {
            updateSerialNumbers(model, childIndex, serialNumber);
        }
    }
}

//更新序列
void CustomTreeView::updateSerialNumbers(QStandardItemModel *model, const QModelIndex &parentIndex)
{
    // 调用3个参数的版本，默认父前缀为空字符串
    updateSerialNumbers(model, parentIndex, "");
}

// 更新整个模型的序号
void CustomTreeView::updateSerialNumbers(QStandardItemModel *model)
{
    if (!model) {
        return;
    }
    // 根节点的父前缀为空，调用重构后的函数
    updateSerialNumbers(model, QModelIndex(), "");
}

// 重写paintEvent手动绘制拖拽指示器
void CustomTreeView::paintEvent(QPaintEvent *event)
{
    QTreeView::paintEvent(event);

    // ========== 1. 绘制高亮行 ==========
    if (m_highlightRow >= 0) {
        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing);

        // 获取高亮行的索引
        QModelIndex highlightIndex = model()->index(m_highlightRow, 0, m_highlightParent);
        if (highlightIndex.isValid()) {
            QRect rowRect = visualRect(highlightIndex);
            rowRect.setWidth(viewport()->width()); // 整行高亮
            rowRect.setX(0);

            // 绘制高亮背景
            painter.fillRect(rowRect, m_highlightColor);
        }
    }

    // 拖拽中且有有效指示器时绘制
    if (m_dropIndicatorType == None || m_indicatorRow < 0) {
        return;
    }

    QPainter painter(viewport());
    painter.setPen(QPen(QColor(135, 206, 235), 2)); // 天蓝色，2px宽
    painter.setRenderHint(QPainter::Antialiasing);

    // 获取指示器所在行的视觉区域
    QModelIndex index = model()->index(m_indicatorRow, 0, m_indicatorParent);
    if (!index.isValid()) {
        return;
    }
    QRect rowRect = visualRect(index);

    // 根据类型绘制指示器
    rowRect.setWidth(viewport()->width());//整行
    rowRect.setX(0); // 从最左侧开始

    switch (m_dropIndicatorType) {
    case InsertAbove: {
        // 行上方：小圆点 + 水平线
        painter.drawEllipse(QPoint(10, rowRect.top()), 4, 4);
        painter.drawLine(QPoint(20, rowRect.top()), QPoint(viewport()->width() - 20, rowRect.top()));
        break;
    }
    case InsertBelow: {
        // 行下方：小圆点 + 水平线
        painter.drawEllipse(QPoint(10, rowRect.bottom()), 4, 4);
        painter.drawLine(QPoint(20, rowRect.bottom()), QPoint(viewport()->width() - 20, rowRect.bottom()));
        break;
    }
    case InsertAsChild: {
        // 子节点：缩进矩形框
        QRect childRect = rowRect.adjusted(0, 0, 0, 0); // 缩进25px，上下缩2px
        painter.drawRect(childRect);
        break;
    }
    default:
        break;
    }
}

// 触发内部拖拽
void CustomTreeView::startDrag(Qt::DropActions supportedActions)
{
    QModelIndex selectedIndex = currentIndex();

    if (!selectedIndex.isValid()) {
        QTreeView::startDrag(supportedActions);
        return;
    }

    // 记录拖拽行信息（完整路径）
    m_draggedRow = selectedIndex.row();
    m_draggedParent = selectedIndex.parent();

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(this->model());
    if (!model) {
        QTreeView::startDrag(supportedActions);
        return;
    }

    // ========== 关键修改：从源节点读取故障信息 ==========
    QStandardItem *sourceItem = model->itemFromIndex(selectedIndex);
    QString text = sourceItem ? sourceItem->text() : "";
    // 从Item的UserRole中读取faultKey和profileKey（和MainWindow中一致）
    QString faultKey = sourceItem ? sourceItem->data(Qt::UserRole).toString() : "";
    QString profileKey = sourceItem ? sourceItem->data(Qt::UserRole + 4).toString() : "";

    // 构造自定义MIME数据
    QMimeData *mimeData = new QMimeData();

    // 1. 序列化完整的内部拖拽信息（修复核心：保存父节点的完整路径）
    QByteArray internalData;
    QDataStream internalStream(&internalData, QIODevice::WriteOnly);
    internalStream << true; // 标记为内部拖拽
    internalStream << m_draggedRow; // 拖拽行号

    // 序列化父节点路径（递归保存所有层级的父节点行号）
    QModelIndex tempParent = m_draggedParent;
    QList<int> parentPath;
    while (tempParent.isValid()) {
        parentPath.append(tempParent.row());
        tempParent = tempParent.parent();
    }
    internalStream << parentPath; // 保存父节点路径

    // 2. 写入业务数据（关键修改：传递实际的text/faultKey/profileKey）
    QByteArray encodedData;
    QDataStream stream(&encodedData, QIODevice::WriteOnly);
    stream << text << faultKey << profileKey << "" << "" << QString("internal_%1").arg(m_draggedRow);

    // 设置MIME数据
    mimeData->setData(CUSTOM_MIME_TYPE, encodedData);
    mimeData->setData(INTERNAL_DRAG_FLAG, internalData);

    // 发起拖拽
    QDrag *drag = new QDrag(this);
    drag->setMimeData(mimeData);
    drag->setPixmap(style()->standardPixmap(QStyle::SP_FileIcon)); // 拖拽图标
    drag->exec(supportedActions, Qt::MoveAction);

    // 重置拖拽状态
    m_draggedRow = -1;
    m_draggedParent = QModelIndex();
}

// 拖拽进入事件
void CustomTreeView::dragEnterEvent(QDragEnterEvent *event)
{
    const QMimeData *mime = event->mimeData();
    if (!mime) {
        QTreeView::dragEnterEvent(event);
        return;
    }

    // 兼容内部/外部拖拽
    if (mime->hasFormat(CUSTOM_MIME_TYPE) || mime->hasFormat("application/x-qabstractitemmodeldatalist")) {
        event->setDropAction(Qt::MoveAction);
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

// 拖拽移动事件
void CustomTreeView::dragMoveEvent(QDragMoveEvent *event)
{
    const QMimeData *mime = event->mimeData();
    if (!mime || (!mime->hasFormat(CUSTOM_MIME_TYPE) && !mime->hasFormat("application/x-qabstractitemmodeldatalist"))) {
        m_dropIndicatorType = None; // 重置指示器
        event->ignore();
        viewport()->update(); // 刷新绘制
        return;
    }

    QModelIndex hoverIndex = indexAt(event->position().toPoint());

    if (hoverIndex.isValid()) {
        QRect rowRect = visualRect(hoverIndex);

        int y = event->position().y();
        int rowHeight = rowRect.height();

        // 根据鼠标位置判断指示器类型
        if (y < rowRect.top() + rowHeight/3) {
            m_dropIndicatorType = InsertAbove;
            m_indicatorRow = hoverIndex.row();
            m_indicatorParent = hoverIndex.parent();
        } else if (y > rowRect.bottom() - rowHeight/3) {
            m_dropIndicatorType = InsertBelow;
            m_indicatorRow = hoverIndex.row();
            m_indicatorParent = hoverIndex.parent();
        } else {
            // 中间区域：判断是否作为子节点（核心：保留层级拖拽逻辑）
            int x = event->position().x();

            if (x > indentation() * 1.5) {
                m_dropIndicatorType = InsertAsChild;
                m_indicatorRow = hoverIndex.row();
                m_indicatorParent = hoverIndex.parent();
            } else {
                m_dropIndicatorType = InsertAbove;
                m_indicatorRow = hoverIndex.row();
                m_indicatorParent = hoverIndex.parent();
            }
        }
    } else {
        // 空白区域：无指示器
        m_dropIndicatorType = None;
        m_indicatorRow = -1;
    }

    event->setDropAction(Qt::MoveAction);
    event->acceptProposedAction();
    viewport()->update(); // 刷新绘制指示器
}

// 拖拽放下事件
void CustomTreeView::dropEvent(QDropEvent *event)
{
    const QMimeData *mimeData = event->mimeData();
    if (!mimeData) {
        event->ignore();
        return;
    }

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(this->model());
    if (!model) {
        event->ignore();
        return;
    }

    // ================= 内部拖拽 ====================
    bool isInternalDrag = false;
    int draggedRow = -1;
    QModelIndex draggedParent = QModelIndex(); // 完整的父节点索引
    // 保存故障信息
    QString text, faultKey, profileKey, sourceNodeId;

    // 优先通过内部标识判断
    if (mimeData->hasFormat(INTERNAL_DRAG_FLAG)) {
        QByteArray internalData = mimeData->data(INTERNAL_DRAG_FLAG);
        if (internalData.isEmpty()) {
            event->ignore();
            return;
        }

        QDataStream internalStream(&internalData, QIODevice::ReadOnly);
        internalStream >> isInternalDrag >> draggedRow;

        // 还原父节点路径
        QList<int> parentPath;
        internalStream >> parentPath;

        // 反向遍历路径，还原完整的父节点索引
        QModelIndex tempParent = QModelIndex();
        for (int i = parentPath.size() - 1; i >= 0; --i) {
            int row = parentPath[i];
            if (row < 0 || row >= model->rowCount(tempParent)) {
                tempParent = QModelIndex();
                break;
            }
            tempParent = model->index(row, 0, tempParent);
            if (!tempParent.isValid()) {
                break;
            }
        }
        draggedParent = tempParent;

        // 从CUSTOM_MIME_TYPE中读取故障信息 ==========
        if (mimeData->hasFormat(CUSTOM_MIME_TYPE)) {
            QByteArray encoded = mimeData->data(CUSTOM_MIME_TYPE);
            QDataStream stream(&encoded, QIODevice::ReadOnly);
            QString iconState1, iconState2;
            stream >> text >> faultKey >> profileKey >> iconState1 >> iconState2 >> sourceNodeId;
        }
    }
    // 2. 兼容原有的sourceNodeId判断
    else if (mimeData->hasFormat(CUSTOM_MIME_TYPE)) {
        QString iconState1, iconState2;
        QByteArray encoded = mimeData->data(CUSTOM_MIME_TYPE);
        if (encoded.isEmpty()) {
            event->ignore();
            return;
        }
        QDataStream stream(&encoded, QIODevice::ReadOnly);
        stream >> text >> faultKey >> profileKey >> iconState1 >> iconState2 >> sourceNodeId;

        isInternalDrag = sourceNodeId.startsWith("internal_") && m_draggedRow >= 0;
        draggedRow = m_draggedRow;
        draggedParent = m_draggedParent;
    }

    // 3. 获取目标位置
    int targetRow = -1;
    QModelIndex parentIndex = QModelIndex(); // 默认根节点
    QModelIndex originalTargetParent = QModelIndex(); // 保存拖拽前的目标父节点
    bool isInsertAsChild = false; // 标记是否是子节点插入

    if (m_dropIndicatorType != None && m_indicatorRow >= 0) {
        // 校验指示器索引有效性
        if (m_indicatorRow < 0 || m_indicatorRow >= model->rowCount(m_indicatorParent)) {
            m_dropIndicatorType = None;
            targetRow = model->rowCount(parentIndex);
        } else {
            QModelIndex baseIndex = model->index(m_indicatorRow, 0, m_indicatorParent);
            if (!baseIndex.isValid()) {
                targetRow = model->rowCount(parentIndex);
            } else {
                switch (m_dropIndicatorType) {
                case InsertAbove:
                    parentIndex = m_indicatorParent;
                    targetRow = m_indicatorRow;
                    break;
                case InsertBelow:
                    parentIndex = m_indicatorParent;
                    targetRow = m_indicatorRow + 1;
                    break;
                case InsertAsChild:
                    // 核心1：先保存原始的目标父节点（删除前的索引）
                    originalTargetParent = baseIndex;
                    parentIndex = baseIndex;
                    targetRow = model->rowCount(baseIndex);
                    isInsertAsChild = true;
                    break;
                default:
                    targetRow = model->rowCount(parentIndex);
                    break;
                }
            }
        }
    } else {
        targetRow = model->rowCount(parentIndex);
    }

    // 边界检查
    if (targetRow < 0) {
        targetRow = 0;
    }
    int parentRowCount = model->rowCount(parentIndex);
    if (targetRow > parentRowCount) {
        targetRow = parentRowCount;
    }

    // ======================== 处理内部拖拽 =====================
    if (isInternalDrag && draggedRow >= 0) {
        // 原行必须存在
        QModelIndex originalIndex = model->index(draggedRow, 0, draggedParent);
        if (!originalIndex.isValid()) {
            event->ignore();
            return;
        }

        // 先复制数据，再删除原行
        // 仅复制序号列（第0列），删除其他列的复制逻辑
        QStandardItem *srcParentItem = draggedParent.isValid()
                                           ? model->itemFromIndex(draggedParent)
                                           : model->invisibleRootItem();
        if (!srcParentItem) {
            event->ignore();
            return;
        }
        QList<QStandardItem*> rowItems;
        for (int col = 0; col < model->columnCount(); ++col)
        {
            QStandardItem *srcItem = srcParentItem->child(draggedRow, col);
            QStandardItem *copyItem = copyStandardItem(srcItem);
            rowItems.append(copyItem);
        }
        // ========== 删除原行 ==========
        bool removeOk = model->removeRow(draggedRow, draggedParent);
        if (!removeOk) {
            qDeleteAll(rowItems);
            event->ignore();
            return;
        }

        // 校准InsertAsChild的目标父节点
        if (isInsertAsChild && originalTargetParent.isValid()) {
            // 重新计算目标父节点：删除原行后，若原行号 < 目标父节点原行号，目标父节点行号-1
            int originalTargetRow = originalTargetParent.row();
            QModelIndex originalTargetGrandParent = originalTargetParent.parent();

            int correctedTargetRow = originalTargetRow;
            // 只有当拖拽源和目标父节点在同一级，且拖拽源行号 < 目标父节点行号时，才校准
            if (draggedParent == originalTargetGrandParent && draggedRow < originalTargetRow) {
                correctedTargetRow = originalTargetRow - 1;
            }

            // 重新获取校准后的目标父节点
            parentIndex = model->index(correctedTargetRow, 0, originalTargetGrandParent);
            // 重新计算目标行（子节点的最后一行）
            targetRow = model->rowCount(parentIndex);
        }

        // ========== 目标行偏移计算（仅同级移动时生效） ==========
        int actualTargetRow = targetRow;
        if (!isInsertAsChild && draggedParent == parentIndex) {
            if (draggedRow < actualTargetRow) {
                actualTargetRow--;
            } else if (draggedRow == actualTargetRow) {
                event->ignore();
                return;
            }
        } else {
            // 子节点插入时，直接用校准后的targetRow
            actualTargetRow = targetRow;
        }

        // ========== 插入完整的Item到目标位置 ==========
        QStandardItem *dstParentItem = parentIndex.isValid()
                                           ? model->itemFromIndex(parentIndex)
                                           : model->invisibleRootItem();
        if (!dstParentItem) {
            qDeleteAll(rowItems);
            event->ignore();
            return;
        }

        // 仅插入序号列（第0列）
        dstParentItem->insertRow(actualTargetRow, rowItems);

        // ========== 核心修复：内部拖拽后，把业务数据写入新节点 ==========
        QModelIndex newIndex = model->index(actualTargetRow, 0, parentIndex);
        QStandardItem *newItem = model->itemFromIndex(newIndex);
        if (newItem && !text.isEmpty() && !faultKey.isEmpty() && !profileKey.isEmpty())
        {
            newItem->setData(faultKey, Qt::UserRole + 1);
            newItem->setData(profileKey, Qt::UserRole + 2);
            newItem->setData(text, Qt::UserRole + 3); // fullPath
        }

        // 更新所有层级的序号
        updateSerialNumbers(model);

        // 发射实际的故障信息
        emit dropFinished(text, faultKey, profileKey, actualTargetRow, QString("internal_%1").arg(draggedRow),parentIndex);

        event->setDropAction(Qt::MoveAction);
        event->accept();

        // 重置状态
        m_dropIndicatorType = None;
        m_indicatorRow = -1;
        m_draggedRow = -1;
        m_draggedParent = QModelIndex();
        viewport()->update();
        return;
    }

    // ======================== 外部拖拽 ========================
    // 外部拖拽 —— 修复版
    if (mimeData->hasFormat(CUSTOM_MIME_TYPE)) {
        QString iconState1, iconState2;
        QByteArray encoded = mimeData->data(CUSTOM_MIME_TYPE);
        if (encoded.isEmpty()) {
            event->ignore();
            return;
        }
        QDataStream stream(&encoded, QIODevice::ReadOnly);
        stream >> text >> faultKey >> profileKey >> iconState1 >> iconState2 >> sourceNodeId;

        // ===================== 修复核心 =====================
        // 外部拖拽不需要删除原行，直接使用计算好的 targetRow
        int realTargetRow = targetRow;

        // 父节点行号 + 子节点
        QString childFlag = isInsertAsChild ? QString("_child_%1").arg(realTargetRow) : "";

        // ===================== 真正插入节点到目标行 =====================
        QStandardItem *dstParentItem = parentIndex.isValid()
                                           ? model->itemFromIndex(parentIndex)
                                           : model->invisibleRootItem();
        if (!dstParentItem) {
            event->ignore();
            return;
        }

        // 创建新节点（按你的业务字段）
        QList<QStandardItem*> rowItems;
        QStandardItem *newItem = new QStandardItem(text);
        newItem->setData(faultKey, Qt::UserRole + 1);
        newItem->setData(profileKey, Qt::UserRole + 2);
        newItem->setData(text, Qt::UserRole + 3); // fullPath
        rowItems.append(newItem);

        // 插入到行（中间/上方/下方）
        dstParentItem->insertRow(realTargetRow, rowItems);

        // 更新序号
        updateSerialNumbers(model);

        // 发射信号
        emit dropFinished(text, faultKey, profileKey, realTargetRow, sourceNodeId + childFlag, parentIndex);
        emit dropCompleted();

        setHighlightRow(realTargetRow, parentIndex);
        QTimer::singleShot(10000, this, &CustomTreeView::clearHighlight);

        event->setDropAction(Qt::MoveAction);
        event->accept();

        // 重置状态
        m_dropIndicatorType = None;
        m_indicatorRow = -1;
        m_draggedRow = -1;
        m_draggedParent = QModelIndex();
        viewport()->update();
        return;
    }
    event->ignore();
}

// 拖拽离开事件
void CustomTreeView::dragLeaveEvent(QDragLeaveEvent *event)
{
    m_dropIndicatorType = None;
    m_indicatorRow = -1;
    viewport()->update();
    QTreeView::dragLeaveEvent(event);
}

// 窗口缩放事件
void CustomTreeView::resizeEvent(QResizeEvent *event)
{
    QTreeView::resizeEvent(event);
    emit resized();
    viewport()->update(); // 窗口缩放时刷新指示器，保证位置准确
}

//设置高亮行
void CustomTreeView::setHighlightRow(int row, const QModelIndex &parent)
{
    m_highlightRow = row;
    m_highlightParent = parent;
    viewport()->update();//重绘
}

//清除所有高亮
void CustomTreeView::clearHighlight()
{
    m_highlightRow = -1;
    m_highlightParent = QModelIndex();
    viewport()->update();//重绘
}


