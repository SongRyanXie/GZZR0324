#include "TableViewModel.h"
#include <QWidget>

// 构造函数初始化成员变量
Tableviewmodel::TableViewModel(int targetColumn, const QStringList& comboItems, QObject *parent)
    : QStyledItemDelegate(parent), m_targetColumn(targetColumn), m_comboItems(comboItems)
{

}

// 创建编辑器：仅目标列显示下拉框
QWidget *Tableviewmodel::createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    // 只对指定列（比如通道列4）创建下拉框，其他列用默认编辑器
    if (index.column() == m_targetColumn) {
        QComboBox *comboBox = new QComboBox(parent);
        comboBox->addItems(m_comboItems); // 添加枚举选项
        return comboBox;
    }
    // 其他列使用默认编辑器（输入框）
    return QStyledItemDelegate::createEditor(parent, option, index);
}

// 同步模型数据到下拉框
void Tableviewmodel::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    if (index.column() == m_targetColumn) {
        QComboBox *comboBox = static_cast<QComboBox*>(editor);
        // 获取单元格现有值，匹配下拉框选项
        QString currentValue = index.model()->data(index, Qt::EditRole).toString();
        int idx = comboBox->findText(currentValue);
        comboBox->setCurrentIndex(idx >= 0 ? idx : 0); // 无匹配则选第一个
        return;
    }
    QStyledItemDelegate::setEditorData(editor, index);
}

// 保存下拉框选中值到模型
void Tableviewmodel::setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const
{
    if (index.column() == m_targetColumn) {
        QComboBox *comboBox = static_cast<QComboBox*>(editor);
        model->setData(index, comboBox->currentText(), Qt::EditRole);
        return;
    }
    QStyledItemDelegate::setModelData(editor, model, index);
}

// 更新编辑器位置（和单元格对齐）
void Tableviewmodel::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    editor->setGeometry(option.rect);
}
