#ifndef TREEMODEL_H
#define TREEMODEL_H

#include <QStandardItemModel>
#include <QMimeData>
// 新增：Qt::DropActions 需要此头文件
#include <Qt>

class TreeModel : public QStandardItemModel
{
    Q_OBJECT
public:
    explicit TreeModel(QObject *parent = nullptr);

    // 自定义MIME类型（保持不变）
    static const QString CUSTOM_MIME_TYPE;

    // ========== 原有方法：补充override关键字 ==========
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QModelIndexList &indexes) const override;
    // 修改1：为dropMimeData添加override关键字（必须，确保覆盖父类方法）
    bool dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) override;

};

#endif // TREEMODEL_H
