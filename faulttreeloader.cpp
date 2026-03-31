#include "faulttreeloader.h"
#include "TreeModel.h"
#include <QMessageBox>
#include <QIcon>
#include <QFile>
#include <QModelIndex>
#include <QDebug>
#include <QDir>


FaultTreeLoader::FaultTreeLoader(QObject *parent)
    : QObject{parent}
{

}

bool FaultTreeLoader::loadFaultTree(const QString &xmlFilePath, QTreeView *treeView)
{
    //校验
    if(!treeView || xmlFilePath.isEmpty()) return false;

    // 检查文件是否存在
    QFileInfo fileInfo(xmlFilePath);
    if(!fileInfo.exists())
    {
        qDebug() << "错误：XML文件不存在，路径：" << xmlFilePath
                 << "绝对路径：" << fileInfo.absoluteFilePath();
        return false;
    }

    //清空原有模型和节点
    m_expandItems.clear(); // 改为清空item列表
    if(treeView->model())
    {
        delete treeView->model();
    }

    //创建模型
    TreeModel *model = new TreeModel(treeView);

    //打开xml文件
    QFile file(xmlFilePath);
    if(!file.open(QIODevice::ReadOnly | QIODevice::Text)) // 修复：添加ReadOnly模式
    {
        qDebug()<<"无法打开XML文件"<<file.errorString()<<"路径："<<xmlFilePath;
        delete model;
        return false;
    }

    QXmlStreamReader xmlReader(&file);
    //遍历节点
    while(xmlReader.readNextStartElement())
    {
        if(xmlReader.name() == "FaultInjectorConfig")
        {
            while(xmlReader.readNextStartElement())
            {
                if(xmlReader.name() == "TreeStructure")
                {
                     parseTreeNode(xmlReader,model->invisibleRootItem(),model, "");
                    break;
                }
                else
                {
                    xmlReader.skipCurrentElement(); // 跳过非根节点的其他节点
                }
            }
            break;
        }
        else
        {
            xmlReader.skipCurrentElement();
        }
    }

    if(xmlReader.hasError())
    {
        qDebug() << "XML解析错误:" << xmlReader.errorString()
            << "行号:" << xmlReader.lineNumber();
        file.close();
        delete model;
        return false;
    }
    file.close();

    treeView->setModel(model);

    // 遍历存储的需要展开的item列表
    for(QStandardItem *item : m_expandItems)
    {
        QModelIndex index = model->indexFromItem(item);
        if(index.isValid()) // 验证index有效性
        {
            treeView->expand(index);
        }
    }


    return true;
}


void FaultTreeLoader::parseTreeNode(QXmlStreamReader &xmlReader, QStandardItem *parentItem, QStandardItemModel *model, QString parentProfile)
{
    if(!parentItem || !model) return;

    while (xmlReader.readNextStartElement())
    {
        if (xmlReader.name() == "TreeNode")
        {
            QStandardItem *item = new QStandardItem();//创建节点项
            QString text = xmlReader.attributes().value("text").toString();
            item->setText(text);

            // 设置图标
            QString iconPath = xmlReader.attributes().value("icon").toString();
            if(!iconPath.isEmpty())
            {
                item->setIcon(QIcon(iconPath));
                qDebug()<<"tu"<<iconPath;
            }

            // 储需要展开的item（index在此时无效）
            QString expanded = xmlReader.attributes().value("expanded").toString();
            if(expanded.compare("true", Qt::CaseInsensitive) == 0) // 不区分大小写比较
            {
                m_expandItems.append(item);
            }

            // faultKey存储逻辑
            QString faultKey = xmlReader.attributes().value("faultKey").toString();
            item->setData(faultKey, Qt::UserRole); // 无论是否为空都存储

            // 状态图标
            QString iconState1 = xmlReader.attributes().value("icon_state1").toString();
            QString iconState2 = xmlReader.attributes().value("icon_state2").toString();
            QString iconState3 = xmlReader.attributes().value("icon_state3").toString();
            item->setData(iconState1, Qt::UserRole + 1);
            item->setData(iconState2, Qt::UserRole + 2);
            item->setData(iconState3, Qt::UserRole + 3);

            // ========== 核心修复：继承父节点的profile ==========
            QString currentProfile = xmlReader.attributes().value("profile").toString();
            // 如果当前节点有profile，用自己的；否则继承父节点的
            if(currentProfile.isEmpty()) {
                currentProfile = parentProfile;
            }
            item->setData(currentProfile, Qt::UserRole + 4); // 存储最终的profile

            // 将当前项添加到父项中
            parentItem->appendRow(item);

            // 递归解析子TreeNode：传递当前节点的profile给子节点
            parseTreeNode(xmlReader, item, model, currentProfile);
        }
        else
        {
            // 跳过非TreeNode节点
            xmlReader.skipCurrentElement();
        }
    }
}


bool FaultTreeLoader::loadDeviceProfiles(const QString &xmlFilePath)// 加载设备参数配置
{
    m_deviceProfiles.clear();//清除所有配置
    QFileInfo QFileInfo(xmlFilePath);
    if(!QFileInfo.exists())
    {
        qDebug() << "错误：XML文件不存在，路径：" << xmlFilePath;
        return false;
    }
    QFile file(xmlFilePath);
    if(!file.open(QIODevice::ReadOnly| QIODevice::Text))
    {
        qDebug()<<"无法打开XML文件"<<file.errorString()<<"路径："<<xmlFilePath;
        return false;
    }
    QXmlStreamReader xmlReader(&file);
    while(xmlReader.readNextStartElement())
    {
        if(xmlReader.name() == "FaultInjectorConfig")
        {
            while(xmlReader.readNextStartElement())
            {
                if(xmlReader.name() == "DeviceProfiles")
                {
                    parseDeviceProfiles(xmlReader);
                    break;
                }
                else
                {
                    xmlReader.skipCurrentElement();
                }
            }
            break;
        }
        else
        {
            xmlReader.skipCurrentElement();
        }
    }
    if(xmlReader.hasError())
    {
        qDebug()<<"XML参数解析错误"<<xmlReader.errorString();
        file.close();
        return false;
    }
    file.close();
    return true;
}


void FaultTreeLoader::parseDeviceProfiles(QXmlStreamReader &xmlReader)// 解析DeviceProfiles节点
{
    while(xmlReader.readNextStartElement())
    {
        if(xmlReader.name() == "DeviceProfile")
        {
            DeviceProfileConfig deviceConfig;
            deviceConfig.name = xmlReader.attributes().value("name").toString();
            deviceConfig.profileKey = xmlReader.attributes().value("profileKey").toString();
            while (xmlReader.readNextStartElement())
            {
                if(xmlReader.name() == "FaultConfig")
                {
                    while(xmlReader.readNextStartElement())
                    {
                        if(xmlReader.name() == "FaultTypes")
                        {
                            parseFaultType(xmlReader, deviceConfig);
                        }
                    }
                }
                else
                {
                    xmlReader.skipCurrentElement();
                }
            }
            m_deviceProfiles[deviceConfig.profileKey] = deviceConfig; // 将设备配置存入map
        }
        else
        {
            xmlReader.skipCurrentElement();
        }
    }
}


void FaultTreeLoader::parseFaultType(QXmlStreamReader &xmlReader, DeviceProfileConfig &deviceConfig)
{
    while(xmlReader.readNextStartElement())
    {
        if(xmlReader.name() == "FaultType")
        {
            FaultTypeConfig faultConfig;
            faultConfig.name = xmlReader.attributes().value("name").toString();
            faultConfig.key = xmlReader.attributes().value("key").toString();

            while(xmlReader.readNextStartElement())
            {
                if(xmlReader.name() == "Controls")
                {
                    while(xmlReader.readNextStartElement())
                    {
                        if(xmlReader.name() == "Control")
                        {
                            FaultControlInfo control;
                            control.name = xmlReader.attributes().value("name").toString();
                            control.type = xmlReader.attributes().value("type").toString();
                            control.key = xmlReader.attributes().value("key").toString();
                            control.defaultValue = xmlReader.attributes().value("default").toString();
                            control.minValue = xmlReader.attributes().value("min").toString();
                            control.maxValue = xmlReader.attributes().value("max").toString();

                            if(control.type == "enum")
                            {
                                while(xmlReader.readNextStartElement())
                                {
                                    if(xmlReader.name() == "EnumValues")
                                    {
                                        while(xmlReader.readNextStartElement())
                                        {
                                            if(xmlReader.name() == "Enum")
                                            {
                                                QString value = xmlReader.attributes().value("value").toString();
                                                QString text = xmlReader.attributes().value("text").toString();
                                                control.enumValues[value] = text;
                                                xmlReader.readNext(); // 跳过Enum结束标签
                                            }
                                            else
                                            {
                                                xmlReader.skipCurrentElement();
                                            }
                                        }
                                    }
                                    else
                                    {
                                        xmlReader.skipCurrentElement();
                                    }
                                }
                            }
                            else if(control.type == "checkbox")
                            {
                                while(xmlReader.readNextStartElement())
                                {
                                    if(xmlReader.name() == "CheckboxValues")
                                    {
                                        while(xmlReader.readNextStartElement())
                                        {
                                            if(xmlReader.name() == "Checkbox")
                                            {
                                                QString value = xmlReader.attributes().value("value").toString();
                                                QString text = xmlReader.attributes().value("text").toString();
                                                QString checked = xmlReader.attributes().value("checked").toString();

                                                // 存储复选框选项
                                                control.checkboxValues[value] = text;
                                                // 记录默认勾选的value
                                                if(checked.compare("true", Qt::CaseInsensitive) == 0)
                                                {
                                                    control.checkedValues.append(value);
                                                }
                                                xmlReader.readNext(); // 跳过Checkbox结束标签
                                            }
                                            else
                                            {
                                                xmlReader.skipCurrentElement();
                                            }
                                        }
                                    }
                                    else
                                    {
                                        xmlReader.skipCurrentElement();
                                    }
                                }
                            }

                            faultConfig.controls.append(control);
                            xmlReader.readNext(); // 跳过Control结束标签
                        }
                        else
                        {
                            xmlReader.skipCurrentElement();
                        }
                    }
                }
                else
                {
                    xmlReader.skipCurrentElement();
                }
            }

            // 将故障类型配置存入设备配置
            deviceConfig.faultConfigs[faultConfig.key] = faultConfig;
            xmlReader.readNext(); // 跳过FaultType结束标签
        }
        else
        {
            xmlReader.skipCurrentElement();
        }
    }
}


QList<FaultControlInfo> FaultTreeLoader::getFaultControls(const QString &profileKey, const QString &faultKey)// 根据profileKey和faultKey获取参数列表
{
    // 直接按profileKey匹配
    if(!m_deviceProfiles.contains(profileKey))
    {
        qDebug() << "设备配置不存在：" << profileKey;
        return QList<FaultControlInfo>();
    }

    DeviceProfileConfig deviceConfig = m_deviceProfiles[profileKey];
    if(!deviceConfig.faultConfigs.contains(faultKey))
    {
        qDebug() << "故障类型配置不存在：" << faultKey << "（设备：" << profileKey << "）";
        return QList<FaultControlInfo>();
    }

    return deviceConfig.faultConfigs[faultKey].controls;
}
