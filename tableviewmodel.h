#ifndef TABLEVIEWMODEL_H
#define TABLEVIEWMODEL_H

// 必须引入委托类头文件
#include <QStyledItemDelegate>
#include <QComboBox>
#include <QStringList>

// 正确继承 QStyledItemDelegate（委托类），而非 QObject
class Tableviewmodel : public QStyledItemDelegate
{
    Q_OBJECT
public:
    // 构造函数：支持传入目标列索引和枚举选项，灵活配置
    explicit TableViewModel(int targetColumn, const QStringList& comboItems, QObject *parent = nullptr);

    // 核心方法1：创建编辑器（下拉框）
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const override;

    // 核心方法2：将模型数据同步到编辑器
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;

    // 核心方法3：将编辑器数据保存到模型
    void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const override;

    // 辅助方法：更新编辑器位置
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
    int m_targetColumn;      // 要设置枚举的列索引（比如通道列：4）
    QStringList m_comboItems;// 枚举下拉框的选项列表
};

#endif // TABLEVIEWMODEL_H
