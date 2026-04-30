#ifndef CUSTOMTREEVIEW_H
#define CUSTOMTREEVIEW_H

#include <QTreeView>
#include <QStandardItemModel>
#include <QDrag>
#include <QMimeData>
#include <QDataStream>
#include <QPainter>
#include <QStyle>
#include <QHeaderView>
#include <QDebug>
#include <QStandardItem>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QDragLeaveEvent>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QStyledItemDelegate>
const QString CUSTOM_MIME_TYPE = "application/x-fault-tree-item";
const QString INTERNAL_DRAG_FLAG = "application/x-internal-drag-flag";

// 枚举定义（建议放在头文件）
enum DropIndicatorType {
    None,
    InsertAbove,
    InsertBelow,
    InsertAsChild
};

class CenterAlignDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt = option;
        opt.displayAlignment = Qt::AlignCenter;  // 设置居中对齐
        QStyledItemDelegate::paint(painter, opt, index);
    }
};

class CustomTreeView : public QTreeView
{
    Q_OBJECT
public:
    explicit CustomTreeView(QWidget *parent = nullptr);
    void updateSerialNumbers(QStandardItemModel *model, const QModelIndex &parentIndex, const QString &parentPrefix);
    void updateSerialNumbers(QStandardItemModel *model, const QModelIndex &parentIndex);
    void updateSerialNumbers(QStandardItemModel *model);

    void setHighlightRow(int row, const QModelIndex &parent = QModelIndex()); // 设置高亮行
    void clearHighlight();// 清除高亮行

signals:
    //void dropFinished(const QString &text, const QString &faultKey,
    //                   const QString &profileKey, int targetRow, const QString &sourceNodeId);
    void dropFinished(const QString &, const QString &, const QString &, int, const QString &, const QModelIndex &);
    void resized();
    void dropCompleted();//抽屉打开


protected:

    void paintEvent(QPaintEvent *event) override;
    void startDrag(Qt::DropActions supportedActions) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;


private:
    int m_draggedRow;
    DropIndicatorType m_dropIndicatorType;
    int m_indicatorRow;
    QModelIndex m_indicatorParent;
    QModelIndex m_draggedParent; // 记录拖拽前原行的父节点

    int m_highlightRow;          // 高亮行号
    QModelIndex m_highlightParent;// 高亮行的父索引
    QColor m_highlightColor;     // 高亮背景色
};

#endif // CUSTOMTREEVIEW_H
