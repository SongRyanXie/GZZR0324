#include <QStyledItemDelegate>
#include <QComboBox>
#include <QApplication>

class ComboBoxDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit ComboBoxDelegate(QObject *parent = nullptr);

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        // 先调用父类绘制文本（保证文字正常显示）
        QStyledItemDelegate::paint(painter, option, index);

        // 非编辑状态下绘制下拉箭头
        if (!(option.state & QStyle::State_Editing)) {
            QStyleOptionComboBox comboOption;
            comboOption.rect = option.rect;
            comboOption.state = QStyle::State_Enabled | QStyle::State_ReadOnly;
            // 绘制下拉箭头（使用系统默认样式）
            QApplication::style()->drawComplexControl(QStyle::CC_ComboBox, &comboOption, painter);
        }
    }


};
