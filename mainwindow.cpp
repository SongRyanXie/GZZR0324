#include "mainwindow.h"
#include "ui_mainwindow.h"

static QStandardItem* copyStandardItem(const QStandardItem *srcItem) {
    if (!srcItem) {
        return new QStandardItem("");
    }
    QStandardItem *newItem = new QStandardItem();
    newItem->setText(srcItem->text());
    newItem->setData(srcItem->data());
    newItem->setData(srcItem->data(Qt::UserRole + 1), Qt::UserRole + 1);
    newItem->setData(srcItem->data(Qt::UserRole + 2), Qt::UserRole + 2);
    newItem->setData(srcItem->data(Qt::UserRole + 3), Qt::UserRole + 3);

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


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , isExpanded(false)  // 默认收缩状态
    , m_treeLoader(new FaultTreeLoader(this)) // 故障树加载器成员变量
{

    ui->setupUi(this);
    this->showMaximized();//最大化
    //ui->tabWidget->setVisible(false);//隐藏右侧指令栏
    ui->paramtextEdit->setReadOnly(true);
    ui->command->setReadOnly(true);
    ui->format->setReadOnly(true);
    ui->infor->setReadOnly(true);

    QStandardItemModel *treeModel = new QStandardItemModel(this);
    QStringList headers = {"序号", "名称", "故障注入器", "故障模式", "通道", "故障应力", "故障方式"};
    treeModel->setColumnCount(7);
    treeModel->setHorizontalHeaderLabels(headers);
    ui->treeView_2->setModel(treeModel);
    m_isUndoing = false;


    //-------------------------------------------初始化TableWidge-------------------------------------------
    ui->logview->setColumnCount(2);
    ui->logview->setHorizontalHeaderLabels({"时间", "日志内容"});
    ui->logview->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed); // 时间列固定
    ui->logview->setColumnWidth(0, 180); // 时间列宽度设为180px
    ui->logview->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch); // 日志列自适应
    ui->logview->setEditTriggers(QAbstractItemView::NoEditTriggers); // 禁止编辑
    ui->logview->setSelectionBehavior(QAbstractItemView::SelectRows); // 整行选中
    ui->logview->setAlternatingRowColors(true);
    ui->logview->verticalHeader()->setVisible(false); // 隐藏行号
    QHeaderView* horizontalHeader = ui->logview->horizontalHeader();
    // 设置表头背景色
    horizontalHeader->setStyleSheet("QHeaderView::section { "
                                    "    background-color: #F0F0F0;  "
                                    "    color: #333333; /* 表头文字色（深灰色） */ "
                                    "    border: 1px solid #E0E0E0; /* 表头边框（可选） */ "
                                    "    height: 20px; /* 表头高度（可选） */ "
                                    "}");

    //-------------------------------------------初始化EasyLogger---------------------------------------------
    elog_init("information");
    elog_set_fmt(ELOG_LVL_INFO, ELOG_FMT_LVL|ELOG_FMT_TIME);
    elog_set_fmt(ELOG_LVL_WARN, ELOG_FMT_LVL|ELOG_FMT_TIME);
    elog_set_fmt(ELOG_LVL_ERROR, ELOG_FMT_LVL|ELOG_FMT_TIME);
    elog_start();//启动
    log_i("EasyLogger初始化成功");

    // -------------------------------------------隐藏dockWidget标题栏------------------------------------------
    QWidget *emptytitlebar = new QWidget();
    ui->dockWidget->setTitleBarWidget(emptytitlebar);
    QWidget *emptytitlebar2 = new QWidget();
    ui->dockWidget2->setTitleBarWidget(emptytitlebar2);

    // -----------------------------------------加载XML文件：设备树和参数------------------------------------------
    QString xmlPath = QCoreApplication::applicationDirPath() + "/config/ADWE.xml";
    ui->treeView->header()->hide();
    if (m_treeLoader->loadFaultTree(xmlPath, ui->treeView))
    {
        qDebug() << "XML树节点解析成功";
        if(m_treeLoader->loadDeviceProfiles(xmlPath))
            qDebug() << "XML参数配置解析成功";
        else
            qDebug() << "XML参数配置解析失败";
    }
    else
        qDebug() << "XML树节点解析失败";

    // --------------------------------------悬浮控件初始化---参数列表------------------------------------------
    ui->widget_7->setFixedHeight(300);
    ui->widget_7->setParent(this);
    ui->widget_7->setWindowFlags(Qt::Widget | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    ui->widget_7->setAttribute(Qt::WA_NoSystemBackground, false);
    ui->widget_7->setAttribute(Qt::WA_PaintOnScreen, false);
    syncWidget7WidthToTableView();// 初始化宽度：同步tableView宽度
    ui->pushButton_5->setIcon(QIcon(":/images/upup.png"));// 初始化按钮图标为向上
    ui->widget_7->setVisible(true);
    ui->widget_7->raise();

    // -------------------------------------------------安装事件过滤器----------------------------------------------

    ui->treeView_2->installEventFilter(this);

    // -------------------------------------------初始化在线设备集合和清理定时器---------------------------------------
    m_clearOnlineTimer = new QTimer(this);
    m_clearOnlineTimer->setSingleShot(true); // 单次触发
    m_clearOnlineTimer->setInterval(2500);   // 和心跳超时时间一致
    connect(m_clearOnlineTimer, &QTimer::timeout, this, &MainWindow::onClearOnlineTimeout);
    m_rowDurationTimer = new QTimer(this);
    m_rowDurationTimer->setSingleShot(true);
    connect(m_rowDurationTimer, &QTimer::timeout, this, &MainWindow::onRowDurationTimeout);
    m_isRowRunning = false;

    // ---------------------------------------------------Udp协议--------------------------------------------------
    udp = new UdpWorker(this);

    udp->setHeartbeatTimeout(2500);//设置超时时间
    udp->init(8888);
    udp->startAutoSendIdn("255.255.255.255", 8100, 1000);//ip，端口，1s心跳
    m_clearOnlineTimer->start(); // 启动超时清理定时器


    // ---------------------------------------------------定时器--------------------------------------------------
    // 在构造函数末尾添加
    m_autoRunTimer = new QTimer(this);
    m_autoRunTimer->setSingleShot(true); // 单次触发
    connect(m_autoRunTimer, &QTimer::timeout, this, &MainWindow::onAutoRunTimeout);


    // -------------------------------------------------信号槽------------------------------------------------------
    connect(ui->pushButton_5, &QPushButton::clicked, this, &MainWindow::toggleDrawer);//抽屉点击
    connect(ui->addbtn,&QPushButton::clicked,this,&MainWindow::onaddbtnclicked);//增加行按钮
    connect(ui->deletebtn,&QPushButton::clicked,this,&MainWindow::ondeletebtnclicked);//删除行按钮
    connect(ui->suojin,&QPushButton::clicked,this,&MainWindow::onSuojinClicked);//点击缩进treeview
    connect(ui->zhankai,&QPushButton::clicked,this,&MainWindow::onZhankaiClicked);//点击展开treeview
    connect(ui->suojin2,&QPushButton::clicked,this,&MainWindow::onSuojin2Clicked);//点击缩进treeview_2
    connect(ui->zhankai2,&QPushButton::clicked,this,&MainWindow::onZhankai2Clicked);//点击展开treeview_2
    connect(ui->upbutton,&QPushButton::clicked,this,&MainWindow::onUpButtonClicked);//点击向上treeview_2
    connect(ui->downbutton,&QPushButton::clicked,this,&MainWindow::onDownButtonClicked);//向下treeview_2
    connect(ui->leftbutton,&QPushButton::clicked,this,&MainWindow::onLeftButtonClicked);//向左treeview_2
    connect(ui->rightbutton,&QPushButton::clicked,this,&MainWindow::onRightButtonClicked);//向右treeview_2
    connect(ui->clearbutton,&QPushButton::clicked,this,&MainWindow::onClearButtonClicked);//点击清空treeview_2
    connect(QtLogger::getInstance(), &QtLogger::logUpdated,this, &MainWindow::onLogUpdated, Qt::QueuedConnection); // 连接日志信号到UI更新槽函数
    connect(udp,&UdpWorker::dataReceive, this, &MainWindow::onUdpDataReceived);//接收到数据
    connect(udp,&UdpWorker::heartbeatTimeout, this, &MainWindow::onUdpHeartbeatTimeout);//心跳超时处理
    connect(ui->stopbutton,&QPushButton::clicked, this, &MainWindow::onStopButtonClicked);//停止按钮
    connect(ui->treeView_2, &QTreeView::clicked, this, &MainWindow::onTreeView2Clicked);//点击更新treeview_2的值
    connect(ui->saveButton, &QPushButton::clicked, this, &MainWindow::onSavepushbuttonClicked);//点击保存
    connect(ui->confirmBtn, &QPushButton::clicked, this, &MainWindow::onConfirmParamBtnClicked); // 连接确认按钮信号
    connect(ui->refreshbutton,&QPushButton::clicked, this, &MainWindow::onRefreshBtnclicked);//点击刷新设备按钮
    connect(ui->serchbutton,&QPushButton::clicked, this, &MainWindow::onSearchButtonClicked);//点击查找树状图位置
    connect(ui->saveasbutton,&QPushButton::clicked, this, &MainWindow::onSaveasbuttonClicked); //点击另存按钮
    connect(ui->newpro,&QPushButton::clicked, this, &MainWindow::onNewprobuttonClicked); //点击新建按钮
    connect(ui->importButton, &QPushButton::clicked, this, &MainWindow::onImportbtnclicked);//导入按钮
    connect(ui->singlerunbutton, &QPushButton::clicked, this, &MainWindow::onSingleRunButtonClicked);//单次注入
    connect(ui->delaybutton,&QPushButton::clicked, this, &MainWindow::onDelayButtonClicked);//点击延时按钮
    connect(ui->runbutton, &QPushButton::clicked, this, &MainWindow::onRunButtonClicked);//点击运行
    connect(ui->copy, &QAction::triggered, this, &MainWindow::copyTreeViewRow);//copy事件
    connect(ui->undo, &QAction::triggered, this, &MainWindow::onUndoButtonClicked);// 撤销按钮
    connect(ui->remove, &QAction::triggered, this, &MainWindow::ondeletebtnclicked); // 删除按钮
    connect(ui->action_N, &QAction::triggered, this, &MainWindow::onNewprobuttonClicked);//点击新建qaction
    connect(ui->action_W, &QAction::triggered, this, &MainWindow::onImportbtnclicked);//点击打开（导入）qaction
    connect(ui->action_S, &QAction::triggered, this, &MainWindow::onSavepushbuttonClicked);//点击保存qaction
    connect(ui->action_A, &QAction::triggered, this, &MainWindow::onSaveasbuttonClicked);//点击另存qaction
    connect(ui->action_X, &QAction::triggered, this, &MainWindow::onQuitClicked);//点击另存qaction


    // Ctrl+Z 撤销快捷键
    QShortcut *undoShortcut = new QShortcut(QKeySequence("Ctrl+Z"), this);
    connect(undoShortcut, &QShortcut::activated, this, &MainWindow::onUndoButtonClicked);

    // Delete 或 Ctrl+D 删除快捷键
    QShortcut *deleteShortcut1 = new QShortcut(QKeySequence(Qt::Key_Delete), this);
    connect(deleteShortcut1, &QShortcut::activated, this, &MainWindow::ondeletebtnclicked);
    QShortcut *deleteShortcut2 = new QShortcut(QKeySequence("Ctrl+D"), this);
    connect(deleteShortcut2, &QShortcut::activated, this, &MainWindow::ondeletebtnclicked);


    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    connect(customTree, &CustomTreeView::dropCompleted, this, [this]() {
        this->toggleDrawer(true); // 强制展开抽屉
    });

    connect(customTree, &CustomTreeView::dropFinished, this, &MainWindow::onTreeView2Drop);// 连接拖拽


    // Ctrl+C 快捷键
    QShortcut *copyShortcut = new QShortcut(QKeySequence("Ctrl+C"), this);
    connect(copyShortcut, &QShortcut::activated, this, [this]() {
        // 仅当 treeView_2 获得焦点时触发
        if (ui->treeView_2->hasFocus()) {
            this->copyTreeViewRow();
        }
    });

    // 粘贴快捷键
    connect(ui->paste, &QAction::triggered, this, &MainWindow::pasteTreeViewRow);
    QShortcut *pasteShortcut = new QShortcut(QKeySequence("Ctrl+V"), this);
    connect(pasteShortcut, &QShortcut::activated, this, [this]() {
        if (ui->treeView_2->hasFocus()) {
            this->pasteTreeViewRow();
        }
    });


}

MainWindow::~MainWindow()
{
    elog_stop();
    // 停止自动执行定时器
        if (m_autoRunTimer) {
        m_autoRunTimer->stop();
    }

    // ========== 新增：释放撤销栈内存 ==========
    while (!m_undoStack.isEmpty()) {
        auto snapshot = m_undoStack.pop();
        delete snapshot.first; // 释放模型快照
    }
    delete ui;
}


// 抽屉展开/收起
void MainWindow::toggleDrawer(bool forceExpand)  // 已移除默认参数
{
    // 先同步宽度
    syncWidget7WidthToTableView();

    QRect widget6Rect = ui->widget_6->geometry();
    QPoint widget6GlobalPos = ui->widget_6->mapToGlobal(QPoint(0, 0));
    QPoint widget6LocalPos = this->mapFromGlobal(widget6GlobalPos);

    // tableView的x坐标（widget_7的x坐标和tableView一致）
    QPoint tableViewGlobalPos = ui->treeView_2->mapToGlobal(QPoint(0, 0));
    QPoint tableViewLocalPos = this->mapFromGlobal(tableViewGlobalPos);

    int widget6Height = widget6Rect.height();
    int widget7Height = ui->widget_7->height();

    ui->widget_7->setVisible(true);
    ui->widget_7->raise();
    QPropertyAnimation *animation = new QPropertyAnimation(ui->widget_7, "pos");
    animation->setDuration(300);
    animation->setEasingCurve(QEasingCurve::OutQuad);
    connect(animation, &QPropertyAnimation::finished, animation, &QPropertyAnimation::deleteLater);

    // 强制展开逻辑
    if (forceExpand || !isExpanded) {
        // 展开抽屉：x坐标和tableView一致，y坐标显示
        animation->setStartValue(ui->widget_7->pos());
        animation->setEndValue(QPoint(tableViewLocalPos.x(), widget6LocalPos.y() + widget6Height - widget7Height));
        isExpanded = true;
        ui->pushButton_5->setIcon(QIcon(":/images/downpup.png"));
    } else {

        // 收回抽屉：x坐标和tableView一致，y坐标隐藏（只露20px）
        animation->setStartValue(ui->widget_7->pos());
        animation->setEndValue(QPoint(tableViewLocalPos.x(), widget6LocalPos.y() + widget6Height - 0));
        isExpanded = false;
        ui->pushButton_5->setIcon(QIcon(":/images/upup.png"));
    }
    animation->start();
}


//同步widget7喝treeview
void MainWindow::syncWidget7WidthToTableView()
{
    if (!ui->widget_7 || !ui->treeView_2) return;

    // 同步宽度：和tableView一致
    int tableViewWidth = ui->treeView_2->width();
    ui->widget_7->setFixedWidth(tableViewWidth);

    // 同步x坐标：和tableView左对齐
    QPoint tableViewGlobalPos = ui->treeView_2->mapToGlobal(QPoint(0, 0));
    QPoint tableViewLocalPos = this->mapFromGlobal(tableViewGlobalPos);
    ui->widget_7->move(tableViewLocalPos.x(), ui->widget_7->y());
}


// 事件过滤器
bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // 处理tableView尺寸变化
    if (watched == ui->treeView_2 && event->type() == QEvent::Resize)
    {
        syncWidget7WidthToTableView();
    }
    return QMainWindow::eventFilter(watched, event);
}


// 悬浮控件初始化 + tabWidget样式设置
void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);

    // 初始化悬浮控件位置
    syncWidget7WidthToTableView();

    QRect widget6Rect = ui->widget_6->geometry();
    QPoint widget6GlobalPos = ui->widget_6->mapToGlobal(QPoint(0, 0));
    QPoint widget6LocalPos = this->mapFromGlobal(widget6GlobalPos);

    if (isExpanded) {
        int targetY = widget6LocalPos.y() + widget6Rect.height() - ui->widget_7->height();
        ui->widget_7->move(ui->widget_7->x(), targetY);
    } else {
        // 只露出20px
        int targetY = widget6LocalPos.y() + widget6Rect.height() - 20;
        ui->widget_7->move(ui->widget_7->x(), targetY);
    }

    // tabWidget样式设置
    // if (ui->tabWidget->count() == 0) return;
    int width = ui->dockWidget2->width();

    int tabwidth = width / 1;

    this->setStyleSheet(QString(
                            "QTabWidget#tabWidget QTabBar::tab{"
                            "    width:%1px; "
                            "    border: none; "
                            "    margin: 0px; "
                            "    padding: 0px; "
                            "    height: 30px; "
                            "    background-color: #DFE6E6; "
                            "    color: rgba(0, 0, 0, 0.9); "
                            "    font-size: 14px; "
                            "}"
                            "QTabWidget#tabWidget QTabBar::tab:hover{"
                            "    background-color: rgba(223, 230, 230, 0.6); "
                            "}"
                            "QTabWidget#tabWidget QTabBar::tab:selected{"
                            "    background-color: rgba(223, 230, 230, 0.4); "
                            "    border-bottom: 2px solid #2E86AB; "
                            "}"
                            "QTabWidget#tabWidget{"
                            "    border: 1px solid rgba(0, 0, 0, 0.9); "
                            "    border-top: none; "
                            "}"
                            "QTabWidget#tabWidget::pane {"
                            "    background-color: #F5F8F8; "
                            "    border-top: none; "
                            "    margin: 0px; "
                            "}"
                            "QTabWidget#tabWidget QTabBar{"
                            "    background-color: rgba(255, 255, 255, 0.8); "
                            "    outline: none; "
                            "}").arg(tabwidth));
}


// 清空gridLayout中的所有控件
void MainWindow::clearGridLayout(QGridLayout *layout)
{
    if (!layout) return;

    QLayoutItem *item;
    while ((item = layout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            item->widget()->setParent(nullptr);
            item->widget()->deleteLater();
        }
        delete item;
    }

    // 强制清空布局，重置内部状态
    layout->invalidate();
}


//事件重写
void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);

    // 窗口缩放时，重新同步widget_7宽度和位置
    syncWidget7WidthToTableView();

    // 同时更新悬浮控件的y坐标（保持和widget_6对齐）
    if (ui->widget_7->isVisible()) {
        QRect widget6Rect = ui->widget_6->geometry();
        QPoint widget6GlobalPos = ui->widget_6->mapToGlobal(QPoint(0, 0));
        QPoint widget6LocalPos = this->mapFromGlobal(widget6GlobalPos);
        int targetY = isExpanded ? (widget6LocalPos.y() + widget6Rect.height() - ui->widget_7->height()) : (widget6LocalPos.y() + widget6Rect.height() - 0);
        ui->widget_7->move(ui->widget_7->x(), targetY);
    }
}


// 根据参数信息创建对应的输入控件
QWidget* MainWindow::createControlWidget(const FaultControlInfo &control)
{
    if (control.type == "enum") {
        QComboBox *combo = new QComboBox();
        // 给通道ComboBox设置标识，方便后续获取值
        if (control.name.contains("通道")) {
            combo->setObjectName("channelComboBox");
        }
        if (control.key == "inject_mode") { // 故障注入方式的key
            connect(combo, &QComboBox::currentTextChanged, this, [this](const QString &text) {
                updateDurationControlStatus(text); // 切换时更新持续时间控件状态
            });
        }
        // 添加枚举选项
        for (auto it = control.enumValues.begin(); it != control.enumValues.end(); ++it) {
            combo->addItem(it.value(), it.key());
        }
        // 设置默认值
        int defaultIndex = combo->findData(control.defaultValue);
        if (defaultIndex != -1) {
            combo->setCurrentIndex(defaultIndex);
        }
        return combo;
    }
    else if (control.type == "double") {
        QDoubleSpinBox *spin = new QDoubleSpinBox();

        double minVal = control.minValue.toDouble();
        double maxVal = control.maxValue.toDouble();
        double defaultVal = control.defaultValue.toDouble();

        if (minVal > maxVal) {
            qWarning() << "参数" << control.name << "的最小值大于最大值，已自动交换：min=" << minVal << ", max=" << maxVal;
            qSwap(minVal, maxVal);
        }

        // 设置取值范围
        spin->setMinimum(minVal);
        spin->setMaximum(maxVal);
        spin->setValue(defaultVal);

        // 根据数值范围自动调整小数位数
        if (maxVal - minVal < 10) {
            spin->setDecimals(2); // 小范围数值保留2位小数
        } else if (maxVal - minVal < 1000) {
            spin->setDecimals(1); // 中范围保留1位小数
        } else {
            spin->setDecimals(0); // 大范围整数
        }

        // 显示范围提示
        spin->setSuffix(QString("(%1 - %2)").arg(minVal).arg(maxVal));

        // 禁用超出范围的输入
        spin->setWrapping(false); // 禁止循环取值
        spin->setSpecialValueText(""); // 隐藏特殊值文本

        return spin;
    }
    else if(control.type == "int") {
        QSpinBox *spin = new QSpinBox();

        int minVal = control.minValue.toInt();
        int maxVal = control.maxValue.toInt();

        // 安全校验
        if (minVal > maxVal) {
            qWarning() << "参数" << control.name << "的最小值大于最大值，已自动交换：min=" << minVal << ", max=" << maxVal;
            qSwap(minVal, maxVal);
        }

        // 设置范围
        spin->setMinimum(minVal);
        spin->setMaximum(maxVal);
        spin->setValue(control.defaultValue.toInt());

        //显示范围提示（移除unit引用）
        spin->setSuffix(QString("(%1 - %2)").arg(minVal).arg(maxVal));

        // 禁用循环取值
        spin->setWrapping(false);

        return spin;
    }
    else if(control.type == "checkbox")
    {
        QWidget *checkboxWidget = new QWidget();
        QHBoxLayout *layout = new QHBoxLayout(checkboxWidget);
        layout->setContentsMargins(0, 0, 0, 0);
        if(control.checkboxValues.isEmpty())
        {
            QLabel *emptyTip = new QLabel("无可选选项");
            layout->addWidget(emptyTip);
            return checkboxWidget;
        }
        QButtonGroup *btngroup = new QButtonGroup(checkboxWidget);
        btngroup->setExclusive(true);//互斥选项

        for(auto it = control.checkboxValues.begin(); it != control.checkboxValues.end(); ++it)
        {
            QString value = it.key();
            QString text = it.value();
            bool isChecked = control.checkedValues.contains(value);

            QCheckBox *checkBox = new QCheckBox(text);
            checkBox->setObjectName(QString("%1_%2").arg(control.key).arg(value));
            checkBox->setProperty("checkboxValue",value);
            checkBox->setChecked(isChecked);
            btngroup->addButton(checkBox);
            layout->addWidget(checkBox);
        }
        return checkboxWidget;
    }

    QLabel *label = new QLabel(QString("不支持的控件类型：%1").arg(control.type));
    return label;
}


//点击按钮增加行
void MainWindow::onaddbtnclicked()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if(!model)return;
    int rowCount = model->rowCount();
    qDebug()<<rowCount;
    model->insertRow(rowCount);
    // 初始化新增行的所有列
    model->setItem(rowCount, 0, new QStandardItem(QString::number(rowCount + 1)));
    for(int j = 1; j < model->columnCount(); ++j) {
        model->setItem(rowCount, j, new QStandardItem(""));
    }
}


//点击按钮删除行
void MainWindow::ondeletebtnclicked()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if(!model)return;
    QModelIndex selectedIndex = ui->treeView_2->currentIndex();
    if(!selectedIndex.isValid())
    {
        QMessageBox::warning(this,"提示","请先选择要删除的行！");
        return;
    }
    //获取选中节点的父索引和相对行号
    QModelIndex parentIndex = selectedIndex.parent();
    int delRow = selectedIndex.row();
    QStandardItem *delItem = model->itemFromIndex(selectedIndex);
    QString delText = delItem ? delItem->text() : "当前节点";
    int ret = QMessageBox::question(this,"确认删除",QString("是否确认删除序号%1?").arg(delText),QMessageBox::Yes | QMessageBox::No);
    if(ret != QMessageBox::Yes)  return;
    bool removeOk = model->removeRow(delRow, parentIndex);
    if (!removeOk) {
        QMessageBox::warning(this, "错误", "删除节点失败！");
        return;
    }
    qtLogInfo("用户删除了节点%s",delText.toUtf8().data());

    // 全局更新层级序号（替代手动重置序号）
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) {
        customTree->updateSerialNumbers(model);
    }
    ui->treeView_2->selectionModel()->clearSelection();//清除选中状态
    ui->treeView_2->selectionModel()->clearCurrentIndex();
    // 删除后如果是高亮行，清除高亮
    CustomTreeView *customTree1 = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree1 && delRow == m_currentSendRow - 1) {
        customTree1->clearHighlight();
    }
}


//treeview缩进
void MainWindow::onSuojinClicked()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    if(!model) return;
    ui->treeView->collapseAll();
    qtLogInfo("故障注入器列表缩进");

}


//treeview展开
void MainWindow::onZhankaiClicked()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    if(!model) return;
    ui->treeView->expandAll();
    qtLogInfo("故障注入器列表展开");
}


//treeview_2缩进
void MainWindow::onSuojin2Clicked()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    if(!model) return;
    ui->treeView_2->collapseAll();
    qtLogInfo("仿真列表缩进");

}


//treeview_2展开
void MainWindow::onZhankai2Clicked()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    if(!model) return;
    ui->treeView_2->expandAll();
    qtLogInfo("仿真列表展开");
}


// 向上treeview_2
void MainWindow::onUpButtonClicked()
{

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if(!model) return;
    QModelIndex selectedIndex = ui->treeView_2->currentIndex();
    if(!selectedIndex.isValid()) return;

    //获取层级信息
    QModelIndex parentIndex = selectedIndex.parent();
    int currentRow = selectedIndex.row();
    //是否是当前层级的第一行
    if(currentRow <= 0) return;

    //复制所有列数据
    QList<QStandardItem*> rowItems;
    for(int col = 0; col < model->columnCount(); ++col)
    {
        QStandardItem *srcItem = model->itemFromIndex(selectedIndex.siblingAtColumn(col));
        QStandardItem *copyItem = copyStandardItem(srcItem);
        rowItems.append(copyItem);
    }
    //先删除原行，再插入
    bool removeOk = model->removeRow(currentRow, parentIndex);
    if(!removeOk)
    {
        qDeleteAll(rowItems); // 释放复制的内存，避免泄漏
        return;
    }
    bool insertOk = model->insertRow(currentRow - 1, parentIndex);
    if (!insertOk) {
        qDeleteAll(rowItems);
        return;
    }
    // 将复制的行数据设置到目标行
    QStandardItem *parentItem = parentIndex.isValid() ? model->itemFromIndex(parentIndex) : model->invisibleRootItem();
    if(parentItem)
    {
        for(int col = 0; col < rowItems.size(); ++col)
        {
             parentItem->setChild(currentRow - 1, col, rowItems[col]);
        }
    }
    //全局更新层级序号
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) {
        customTree->updateSerialNumbers(model);
    }
    //重新选中移动后的行
    QModelIndex newIndex = model->index(currentRow - 1,selectedIndex.column(), parentIndex);
    ui->treeView_2->setCurrentIndex(newIndex);
    //日志
    QString nodeText = rowItems[1] ? rowItems[1]->text() : "未知节点";
    qtLogInfo("节点%s从当前层级第%d行上移到第%d行",
              nodeText.toUtf8().data(), currentRow + 1, currentRow);
}


// 向下treeview_2
void MainWindow::onDownButtonClicked()
{

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if(!model) return;
    QModelIndex selectedIndex = ui->treeView_2->currentIndex();
    if(!selectedIndex.isValid()) return;
    //获取层级信息
    QModelIndex parentIndex = selectedIndex.parent();
    int currentRow = selectedIndex.row();
    int rowCount = model->rowCount(parentIndex);//子节点数
    //是否是最后一行
    if(currentRow >= rowCount -1)
    {
        QMessageBox::information(this,"提示","已是当前层级最后一行，无法下移！");
        return;
    }
    //复制数据
    QList<QStandardItem*> rowItems;
    for(int col = 0; col < model->columnCount(); ++col)
    {
        QStandardItem *srcItem = model->itemFromIndex(selectedIndex.siblingAtColumn(col));//获取与当前索引 “同属一行”、但列号为 column 的新索引
        QStandardItem *copyItem = copyStandardItem(srcItem);
        rowItems.append(copyItem);
    }
    //删除原行，插入新行
    model->removeRow(currentRow, parentIndex);
    model->insertRow(currentRow + 1, parentIndex);
    QStandardItem *parentItem = parentIndex.isValid() ? model->itemFromIndex(parentIndex) :model->invisibleRootItem();
    if(parentItem)
    {
        for(int col = 0; col < rowItems.size(); ++col)
            parentItem->setChild(currentRow + 1, col, rowItems[col]);
    }
    //更新序号，重新选中
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if(customTree)
        customTree->updateSerialNumbers(model);
    QModelIndex newIndex = model->index(currentRow + 1, selectedIndex.column(), parentIndex);
    ui->treeView_2->setCurrentIndex(newIndex);
    QString nodeText = rowItems[1] ? rowItems[1]->text() : "未知节点";
    qtLogInfo("节点%s从当前层级第%d行下移到第%d行", nodeText.toUtf8().data(), currentRow + 1, currentRow + 2);
}


// 向左treeview_2
void MainWindow::onLeftButtonClicked()
{

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if(!model) return;

    // 获取选中节点信息
    QModelIndex selectedIndex = ui->treeView_2->currentIndex();
    if(!selectedIndex.isValid())  return;

    // 检查是否是根节点
    QModelIndex parentIndex = selectedIndex.parent();
    if(!parentIndex.isValid())   return;

    // 获取选中节点的行号、父节点的父节点
    int currentRow = selectedIndex.row();          // 选中节点在父节点中的行号
    QModelIndex grandParentIndex = parentIndex.parent(); // 父节点的父节点（目标父节点）
    int targetRow = parentIndex.row() + 1;         // 插入到原父节点的下一行

    // 复制选中节点的所有列数据
    QList<QStandardItem*> rowItems;
    for(int col = 0; col < model->columnCount(); ++col)
    {
        QStandardItem *srcItem = model->itemFromIndex(selectedIndex.siblingAtColumn(col));
        QStandardItem *copyItem = copyStandardItem(srcItem);
        rowItems.append(copyItem);
    }

    //  删除原节点
    bool removeOk = model->removeRow(currentRow, parentIndex);
    if(!removeOk) {
        qDeleteAll(rowItems); // 释放复制的内存
        QMessageBox::warning(this, "错误", "移除原节点失败！");
        return;
    }

    // 插入节点到目标父节点下
    bool insertOk = model->insertRow(targetRow, grandParentIndex);
    if (!insertOk) {
        qDeleteAll(rowItems);
        QMessageBox::warning(this, "错误", "插入节点失败！");
        return;
    }

    // 将复制的节点数据设置到新位置
    QStandardItem *grandParentItem = grandParentIndex.isValid()
                                         ? model->itemFromIndex(grandParentIndex)
                                         : model->invisibleRootItem();
    if(grandParentItem) {
        for(int col = 0; col < rowItems.size(); ++col) {
            grandParentItem->setChild(targetRow, col, rowItems[col]);
        }
    }

    // 更新序号
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) {
        customTree->updateSerialNumbers(model);
    }

    // 选中移动后的节点
    QModelIndex newIndex = model->index(targetRow, selectedIndex.column(), grandParentIndex);
    ui->treeView_2->setCurrentIndex(newIndex);

}


// 向右treeview_2
void MainWindow::onRightButtonClicked()
{

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if(!model) return;

    QModelIndex selectedIndex = ui->treeView_2->currentIndex();
    if(!selectedIndex.isValid())  return;

    QModelIndex parentIndex = selectedIndex.parent();
    int currenRow = selectedIndex.row();
    if(parentIndex.isValid()) return;

    // 获取根节点下的总行数
    int rootRowCount = model->rowCount(model->invisibleRootItem()->index());
    if(currenRow >= rootRowCount - 1) return; // 最后一行不处理

    // 目标父节点：当前行的下一行节点
    QModelIndex targetParentIndex = model->index(currenRow + 1, 0, parentIndex);
    QStandardItem *targetParentItem = model->itemFromIndex(targetParentIndex);
    if(!targetParentItem) return;

    // 复制数据（深拷贝当前选中行的所有列）
    QList<QStandardItem*> rowItems;
    for(int col = 0; col < model->columnCount(); ++col)
    {
        QModelIndex srcIndex = selectedIndex.siblingAtColumn(col);
        QStandardItem *srcItem = model->itemFromIndex(srcIndex);
        if (!srcItem) {
            // 空列创建空item，保证列数一致
            rowItems.append(new QStandardItem(""));
            continue;
        }
        QStandardItem *copyItem = copyStandardItem(srcItem);
        rowItems.append(copyItem);
    }

    // 删除原节点
    bool remove = model->removeRow(currenRow, parentIndex);
    if(!remove)
    {
        qDeleteAll(rowItems); // 释放复制的内存
        return;
    }

    // 关键修复：使用带数据的 insertRow 重载，一步完成插入
    int targetChildRow = targetParentItem->rowCount();
    // 直接插入带数据的行，避免先插空行再赋值的问题
    targetParentItem->insertRow(targetChildRow, rowItems);

    ui->treeView_2->expand(targetParentIndex);

    // 更新序号
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if(customTree)
    {
        customTree->updateSerialNumbers(model);
    }

    // 重新选中新插入的节点
    QModelIndex newChildIndex = model->index(targetChildRow, selectedIndex.column(), targetParentIndex);
    ui->treeView_2->setCurrentIndex(newChildIndex);
}


//更新日志
void MainWindow::onLogUpdated(LogLevel level, const QString& time, const QString& content)
{
    int row = ui->logview->rowCount();
    ui->logview->insertRow(row);

    // 拼接日志内容
    QString levelPrefix;
    QColor textColor;
    switch (level) {
    case LogDebug:
        levelPrefix = "[DEBUG] ";
        textColor = QColor(128, 128, 128); // 灰色
        break;
    case LogInfo:
        levelPrefix = "[INFO] ";
        textColor = QColor(0, 0, 0); // 黑色
        break;
    case LogWarn:
        levelPrefix = "[WARN] ";
        textColor = QColor(255, 165, 0); // 橙色
        break;
    case LogError:
        levelPrefix = "[ERROR] ";
        textColor = QColor(255, 0, 0); // 红色
        break;
    default:
        levelPrefix = "";
        textColor = QColor(0, 0, 0); // 默认黑色
    }
    QString fullContent = levelPrefix + content; // 带级别标识的日志内容

    // 时间列
    QTableWidgetItem *timeItem = new QTableWidgetItem(time);
    ui->logview->setItem(row, 0, timeItem);

    //日志内容列
    QTableWidgetItem *contentItem = new QTableWidgetItem(fullContent);
    ui->logview->setItem(row, 1, contentItem);
    contentItem->setForeground(QBrush(textColor));

    // 表格最大行数
    if (ui->logview->rowCount() > 1000) {
        ui->logview->removeRow(0);
    }

    // 刷新表格
    ui->logview->scrollToBottom(); // 自动滚动到最新日志
    ui->logview->update();
}


//点击仪器配置
void MainWindow::on_instructconfig_triggered()
{
    DialogInstruction dialog(this);
    dialog.exec();
}


//点击权限
void MainWindow::on_userconfig_triggered()
{
    Userconfig dialog(this);
    dialog.exec();
}


//Udp接收数据
void MainWindow::onUdpDataReceived(const QString &data, const QString &ip, quint16 port)
{
    QString recvData  = data.trimmed();
    if (recvData  == "ARINC429")
    {
        m_onlineInjectors.insert("ARINC429总线故障注入器");
        setInjectorIconToState2("ARINC429总线故障注入器");
    }
    else if (recvData  == "ARINC825")
    {
        m_onlineInjectors.insert("ARINC825总线故障注入器");
        setInjectorIconToState2("ARINC825总线故障注入器");
    }
    else if (recvData  == "ARINC664")
    {
        m_onlineInjectors.insert("ARINC664总线故障注入器");
        setInjectorIconToState2("ARINC664总线故障注入器");
    }
    m_clearOnlineTimer->start(2500);//收到设备重置定时器
}


//上线切换状态图标
void MainWindow::setInjectorIconToState2(const QString &injectorName)
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    if (!model) return;

    QStandardItem *root = model->invisibleRootItem();

    // 遍历顶层节点
    for (int i = 0; i < root->rowCount(); ++i) {
        QStandardItem *item = root->child(i);
        if (!item) continue;

        QString text = item->text();

        if (text.contains(injectorName)) {
            // 取出XML里的 icon_state2
            QString icon2 = item->data(Qt::UserRole + 2).toString();
            if (!icon2.isEmpty()) {
                item->setIcon(QIcon(icon2));
            }
            break;
        }
    }
}


//掉线恢复状态图标
void MainWindow::setInjectorIconToState1(const QString &injectorName)
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    if(!model) return;
    QStandardItem *root = model->invisibleRootItem();
    for(int i = 0; i < root->rowCount(); ++i)
    {
        QStandardItem *item = root->child(i);
        if(!item) continue;
        QString text = item->text();
        if(text.contains(injectorName))
        {
            QString icon1 = item->data(Qt::UserRole + 1).toString();
            if(!icon1.isEmpty())
            {
                item->setIcon(QIcon(icon1));
            }
            break;
        }
    }
}


//心跳超时处理
void MainWindow::onUdpHeartbeatTimeout(const QString &ip)
{
    // if(ip == "255.255.255.255")
    // {
    //     setInjectorIconToState1("ARINC429总线故障注入器");
    //     setInjectorIconToState1("ARINC825总线故障注入器");
    //     setInjectorIconToState1("ARINC664总线故障注入器");
    // }
}


//获取节点名字树状
void MainWindow::parseNodeLevelNames(const QModelIndex &nodeIndex, QString &firstLevelName, QString &secondLevelName, QString &currentNodeName)
{
    // 初始化返回值
    firstLevelName.clear();
    secondLevelName.clear();
    currentNodeName.clear();

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    if (!model || !nodeIndex.isValid()) {
        qDebug() << "解析失败：model为空或节点索引无效";
        return;
    }

    // 当前节点（叶子节点）
    QStandardItem *currentItem = model->itemFromIndex(nodeIndex);
    if (currentItem) {
        currentNodeName = currentItem->text();
        qDebug() << "当前节点名称：" << currentNodeName;
    } else {
        qDebug() << "当前节点为空";
    }

    // 父节点（二级节点）
    QModelIndex parentIndex = nodeIndex.parent();
    QStandardItem *parentItem = model->itemFromIndex(parentIndex);
    if (parentItem) {
        secondLevelName = parentItem->text();
        qDebug() << "二级节点（父）名称：" << secondLevelName;

        // 祖父节点（一级节点）
        QModelIndex grandParentIndex = parentIndex.parent();
        QStandardItem *grandParentItem = model->itemFromIndex(grandParentIndex);
        if (grandParentItem) {
            firstLevelName = grandParentItem->text();
            qDebug() << "一级节点（祖父）名称：" << firstLevelName;
        } else {
            qDebug() << "无一级节点（祖父）";
        }
    } else {
        qDebug() << "无二级节点（父）";
    }
}


//找到节点key
QModelIndex MainWindow::findNodeByKeys(QStandardItemModel *model, const QModelIndex &parentIndex, const QString &faultKey, const QString &profileKey)
{
    // 递归终止条件
    if (!model)  return QModelIndex();

    // 处理根节点（parentIndex无效时，遍历根节点的子节点）
    QModelIndex realParentIndex = parentIndex.isValid() ? parentIndex : model->index(0, 0).parent();
    int rowCount = model->rowCount(realParentIndex);

    for (int row = 0; row < rowCount; ++row) {
        QModelIndex childIndex = model->index(row, 0, realParentIndex);
        QStandardItem *childItem = model->itemFromIndex(childIndex);

        if (!childItem)   continue;

        QString childName = childItem->text();
        QString itemFaultKey = childItem->data(Qt::UserRole).toString();
        QString itemProfileKey = childItem->data(Qt::UserRole + 4).toString();

        // 匹配faultKey和profileKey
        if (itemFaultKey == faultKey && itemProfileKey == profileKey) {
            // 获取顶级父节点（ ==========
            QModelIndex tempIndex = childIndex;
            // 向上遍历直到根节点的直接子节点
            while (tempIndex.parent().parent().isValid()) { // 父节点的父节点有效 → 还不是顶级
                tempIndex = tempIndex.parent();
            }
            QStandardItem *topParentItem = model->itemFromIndex(tempIndex);
            m_currentInjectorName = topParentItem ? topParentItem->text() : "未知故障注入器";

            m_currentFaultMode = childName; // 当前匹配节点就是故障模式节点

            return childIndex;
        }

        // 递归查找子节点
        QModelIndex foundIndex = findNodeByKeys(model, childIndex, faultKey, profileKey);
        if (foundIndex.isValid()) {
            return foundIndex;
        }
    }
    return QModelIndex();
}


//拖拽落下
void MainWindow::onTreeView2Drop(const QString &fullPath, const QString &faultKey, const QString &profileKey, int row, const QString &sourceNodeId, const QModelIndex &dropParentIndex)
{


    m_currentDropParentIndex = dropParentIndex;
    // 保存当前节点信息和表格行号
    m_currentFaultKey = faultKey;
    m_currentProfileKey = profileKey;
    m_currentTableRow = row;

    // 清空参数布局
    clearGridLayout(ui->gridLayout_4);

    // 获取treeView_2的模型
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if (!model) {
        qDebug() << "treeView_2模型为空";
        return;
    }

    if (faultKey.isEmpty() || profileKey.isEmpty()) {
        QLabel *tip = new QLabel("该节点暂无参数配置");
        ui->gridLayout_4->addWidget(tip, 0, 0);
        ui->label_13->setText("未选择有效故障节点");
        ui->label_13->setAlignment(Qt::AlignCenter);
        return;
    }

    // 2. 拆分完整路径，提取各级名称
    m_currentFullPath = fullPath; // 保存完整路径
    QStringList pathParts = fullPath.split("-"); // 拆分：["顶级", "第二级", "第三级"]

    // 提取顶级名称
    m_currentTopParentName = pathParts.isEmpty() ? "" : pathParts.first();

    // 提取第三级名称（故障模式列）
    if (pathParts.size() >= 3) {
        m_currentThirdLevelName = pathParts.at(2); // 索引2 = 第三级
    } else {
        m_currentThirdLevelName = pathParts.isEmpty() ? "" : pathParts.last();
    }

    ui->label_13->setText(fullPath);
    ui->label_13->setAlignment(Qt::AlignCenter);

    // 以下原有逻辑保持不变（仅获取故障注入器/故障模式名称）
    QStandardItemModel *treeModel = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    QModelIndex rootIndex = treeModel->index(0, 0);
    QModelIndex targetIndex = findNodeByKeys(treeModel, rootIndex, faultKey, profileKey);

    // 获取参数列表并生成控件（原有逻辑不变）
    QList<FaultControlInfo> controls = m_treeLoader->getFaultControls(profileKey, faultKey);
    if (controls.isEmpty()) {
        QLabel *tip = new QLabel("该故障类型暂无参数配置");
        ui->gridLayout_4->addWidget(tip, 0, 0);
        return;
    }

    int normalRow  = 0;
    int injectTypeRow = 0;

    for (int idx = 0; idx < controls.size(); ++idx) {
        const FaultControlInfo &control = controls[idx];
        if (control.key == "inject_type") {
            continue;
        }

        QLabel *label = new QLabel(control.name + ":");
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QWidget *widget = createControlWidget(control);

        int col = idx % 2;
        int labelCol = col * 2;
        int widgetCol = labelCol + 1;

        ui->gridLayout_4->addWidget(label, normalRow , labelCol);
        ui->gridLayout_4->addWidget(widget, normalRow , widgetCol);

        if (col == 1) {
            normalRow ++;
        }
    }

    injectTypeRow = normalRow + 1;
    for(int idx = 0; idx < controls.size(); ++idx)
    {
        const FaultControlInfo &control = controls[idx];
        if(control.key != "inject_type") continue;

        QLabel *label = new QLabel(control.name + ":");
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QWidget *widget = createControlWidget(control);

        ui->gridLayout_4->addWidget(label, injectTypeRow, 0);
        ui->gridLayout_4->addWidget(widget, injectTypeRow, 1, 1, 3);
        injectTypeRow++;
        break;
    }
    // 保存行元数据
    QVariantMap metadata;
    metadata["fullPath"] = fullPath;
    metadata["faultKey"] = faultKey;
    metadata["profileKey"] = profileKey;
    metadata["topParentName"] = m_currentTopParentName;
    metadata["thirdLevelName"] = m_currentThirdLevelName;
    // 初始参数值
    metadata["paramValues"] = QVariantMap();
    metadata["paramTextMap"] = QVariantMap();

    // m_rowMetadata[row] = metadata;
    QString metaKey = QString::number(row);
    m_rowMetadata[metaKey] = metadata;
}


//点击确定按钮
void MainWindow::onConfirmParamBtnClicked()
{
    if (m_currentFaultKey.isEmpty() || m_currentProfileKey.isEmpty()) {
        QMessageBox::warning(this, "提示", "请先选择故障节点！");
        return;
    }

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if (!model) return;

    // 获取参数
    QMap<QString, QString> paramTextMap;
    QMap<QString, QString> paramValues = getInputParamValues(paramTextMap);

    // ===================== 构建一行新数据(外部拖拽） =====================
    QList<QStandardItem*> rowItems;
    rowItems << new QStandardItem(""); // 第0列：序号
    rowItems << new QStandardItem(m_currentFullPath);             // 1
    rowItems << new QStandardItem(m_currentTopParentName);        // 2
    rowItems << new QStandardItem(m_currentThirdLevelName);       // 3

    QString channel = paramTextMap.value("channel", paramValues.value("channel", ""));
    rowItems << new QStandardItem(channel);                       // 4

    // 故障应力
    QString faultStress;//表格中文字
    QString faultStressDetail; // 右侧参数
    int paramIndex = 1;//从参数一开始
    QStringList exclude = {"channel", "inject_mode"};
    auto controls = m_treeLoader->getFaultControls(m_currentProfileKey, m_currentFaultKey);
    //表格参数
    for (auto& ctrl : controls) {
        if (exclude.contains(ctrl.key)) continue;
        QString name = ctrl.name;
        QString t = paramTextMap.value(ctrl.key, paramValues.value(ctrl.key, ""));
        if (!t.isEmpty())
        {
            faultStress += QString("%1：%2；").arg(ctrl.name).arg(t);//表格
        }
    }
    if (!faultStress.isEmpty()) faultStress.chop(1);
    rowItems << new QStandardItem(faultStress);                   // 5
    //文本框参数
    for(auto& ctrl : controls)
    {
        if(ctrl.key == "inject_mode") continue;
        QString name = ctrl.name;
        QString t = paramTextMap.value(ctrl.key, paramValues.value(ctrl.key,""));
        if(!t.isEmpty())
        {
            QString prefix = QString("参数%1").arg(paramIndex);
            faultStressDetail += QString("%1 _ %2 : %3\n").arg(prefix).arg(name).arg(t);
            paramIndex++;
        }
    }

    //参数写入文本框
    ui->paramtextEdit->clear();
    ui->paramtextEdit->setPlainText(faultStressDetail.trimmed());
    QTextBlockFormat blockFormat;
    blockFormat.setLineHeight(20,QTextBlockFormat::FixedHeight);
    QTextCursor cursor = ui->paramtextEdit->textCursor();
    cursor.select(QTextCursor::Document);
    cursor.mergeBlockFormat(blockFormat);

    // 故障方式
    QString mode = paramTextMap.value("inject_mode", paramValues.value("inject_mode", ""));
    if (mode.isEmpty()) {
        QMap<QString, QString> map = {{"1","定值"},{"2","持续"},{"3","脉冲"}};
        mode = map.value(paramValues.value("inject_mode"), mode);
    }
    rowItems << new QStandardItem(mode);                           // 6

    // ===================== 新增(外部） /更新（内部修改） =====================
    QModelIndex parentIndex = m_currentDropParentIndex;
    QStandardItem *parentItem = model->itemFromIndex(parentIndex);
    int targetRow = m_currentTableRow; // 重点：直接使用当前点击的行号

    if (targetRow >= 0) {
        ui->treeView_2->setUpdatesEnabled(false);    // 暂停界面刷新
        QModelIndex oldIndex = ui->treeView_2->currentIndex(); // 保存当前选中
        // 先保存子节点
        QList<QList<QStandardItem*>> childRows;
        QStandardItem* existingItem = nullptr;
        // 更新已有的行
        if (parentItem) {
            // 父节点下的行
            existingItem = parentItem->child(targetRow);
        } else {
            // 根节点下的行
            existingItem = model->item(targetRow);
        }
        // 保存原有子节点
        if (existingItem && existingItem->rowCount() > 0) {
            for (int r = 0; r < existingItem->rowCount(); r++) {
                QList<QStandardItem*> childRow;
                for (int c = 0; c < model->columnCount(); c++) {
                    childRow << copyStandardItem(existingItem->child(r, c));
                }
                childRows.append(childRow);
            }
        }
        bool isExpanded = false;
        QModelIndex oldRowIndex = model->index(targetRow, 0, parentIndex);
        if (oldRowIndex.isValid()) {
            isExpanded = ui->treeView_2->isExpanded(oldRowIndex);
        }
        // ============== 更新当前行 ==============
        if (parentItem) {
            parentItem->removeRow(targetRow);
            parentItem->insertRow(targetRow, rowItems);
        } else {
            model->removeRow(targetRow);
            model->insertRow(targetRow, rowItems);
        }
        QModelIndex newRowIndex = model->index(targetRow, 0, parentIndex);
        ui->treeView_2->setExpanded(newRowIndex, isExpanded);

        // ============== 恢复子节点 ==============
        QStandardItem* newItem = parentItem ? parentItem->child(targetRow) : model->item(targetRow);
        if (newItem && !childRows.isEmpty()) {
            for (auto& row : childRows) {
                newItem->appendRow(row);
            }
        }
        // 恢复选中
        if (oldIndex.isValid()) {
            QModelIndex newIndex = model->index(targetRow, 0, parentIndex);
            ui->treeView_2->setCurrentIndex(newIndex);
        }
        ui->treeView_2->setUpdatesEnabled(true);
    } else {
        // 拖拽进来的，添加新行
        if (parentItem) {
            parentItem->appendRow(rowItems);
        } else {
            model->appendRow(rowItems);
        }
        targetRow = parentItem ? parentItem->rowCount() - 1 : model->rowCount() - 1;
        QModelIndex newRowIndex = model->index(targetRow, 0, parentIndex);
        ui->treeView_2->setExpanded(newRowIndex, true);
    }

    // ===================== 把参数数据绑定到节点 =====================
    QStandardItem *firstItem = model->itemFromIndex(
        model->index(targetRow, 0, parentIndex)
        );
    if (firstItem) {
        firstItem->setData(m_currentFaultKey, Qt::UserRole + 1);
        firstItem->setData(m_currentProfileKey, Qt::UserRole + 2);
        firstItem->setData(m_currentFullPath, Qt::UserRole + 3);
        firstItem->setData(QVariant::fromValue(paramValues),  Qt::UserRole + 4);
        firstItem->setData(QVariant::fromValue(paramTextMap), Qt::UserRole + 5);
    }

    // ===================== 更新元数据 =====================
    QString key = QString::number(targetRow);
    QVariantMap meta;
    meta["fullPath"] = m_currentFullPath;
    meta["faultKey"] = m_currentFaultKey;
    meta["profileKey"] = m_currentProfileKey;
    meta["topParentName"] = m_currentTopParentName;
    meta["thirdLevelName"] = m_currentThirdLevelName;

    QVariantMap pv, pt;
    for (auto it = paramValues.begin(); it != paramValues.end(); ++it) pv[it.key()] = it.value();
    for (auto it = paramTextMap.begin(); it != paramTextMap.end(); ++it) pt[it.key()] = it.value();
    meta["paramValues"] = pv;
    meta["paramTextMap"] = pt;
    m_rowMetadata[key] = meta;

    // 重置状态
    m_editingRow = -1;

    // 刷新序号
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) {
        customTree->updateSerialNumbers(model);
    }
    ui->treeView_2->setCurrentIndex(model->index(targetRow, 0, parentIndex));

    //显示指令
    QModelIndex currentIndex = ui->treeView_2->currentIndex();
    updateCommandPreview(currentIndex);
    //显示指令格式
    showCommandFormat(m_currentProfileKey, m_currentFaultKey);
    //提示信息
    ui->infor->clear();
    auto ctrlList = m_treeLoader->getFaultControls(m_currentProfileKey, m_currentFaultKey);
    for (const auto& ctrl : ctrlList) {
        QString key = ctrl.key;
        if (paramValues.contains(key)) {
            bool ok;
            double val = paramValues[key].toDouble(&ok);
            if (ok) {
                generateParamCalcTip(m_currentProfileKey, key, val);
            }
        }
    }
}


//点击树表格
void MainWindow::onTreeView2Clicked(const QModelIndex &index)
{
    // ===================== 强制清空所有状态（核心修复） =====================
    m_currentFaultKey.clear();
    m_currentProfileKey.clear();
    m_currentFullPath.clear();
    m_currentTopParentName.clear();
    m_currentThirdLevelName.clear();
    m_currentTableRow = -1;
    m_currentDropParentIndex = QModelIndex();

    clearGridLayout(ui->gridLayout_4);
    ui->label_13->setText("未选择有效故障节点");
    ui->label_13->setAlignment(Qt::AlignCenter);

    if (!index.isValid()) {
        qDebug() << "【错误】index 无效，直接返回";
        return;
    }

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    QModelIndex index0 = model->index(index.row(), 0, index.parent());
    QStandardItem *item = model->itemFromIndex(index0);
    if (!item) return;

    // ===================== 从节点自带数据读取=====================
    QString faultKey    = item->data(Qt::UserRole + 1).toString();
    QString profileKey  = item->data(Qt::UserRole + 2).toString();
    QString fullPath    = item->data(Qt::UserRole + 3).toString();

    // ===================== 无参数直接返回 =====================
    if (faultKey.isEmpty() || profileKey.isEmpty()) {
        return;
    }

    // ===================== 赋值给当前状态（只在有效时赋值） =====================
    m_currentFaultKey = faultKey;
    m_currentProfileKey = profileKey;
    m_currentFullPath = fullPath;
    m_currentTableRow = index.row();
    m_currentDropParentIndex = index.parent();

    // ===================== 读取本行的表格数据 =====================
    QString name       = model->index(index.row(), 1, index.parent()).data().toString();
    QString injector   = model->index(index.row(), 2, index.parent()).data().toString();
    QString faultMode  = model->index(index.row(), 3, index.parent()).data().toString();
    QString channel    = model->index(index.row(), 4, index.parent()).data().toString();  // 通道
    QString stress     = model->index(index.row(), 5, index.parent()).data().toString();  // 故障应力
    QString mode       = model->index(index.row(), 6, index.parent()).data().toString();

    m_currentTopParentName = injector;
    m_currentThirdLevelName = faultMode;

    ui->label_13->setText(fullPath);
    ui->label_13->setAlignment(Qt::AlignCenter);

    // ===================== 加载参数 =====================
    QList<FaultControlInfo> controls = m_treeLoader->getFaultControls(profileKey, faultKey);
    if (controls.isEmpty()) {
        QLabel *tip = new QLabel("该故障类型暂无参数配置");
        ui->gridLayout_4->addWidget(tip, 0, 0);
        return;
    }

    // ===================== 读取本行保存的参数值 =====================
    QVariantMap paramValues   = item->data(Qt::UserRole + 4).toMap();
    QVariantMap paramTextMap  = item->data(Qt::UserRole + 5).toMap();

    int normalRow = 0;
    int injectTypeRow = 0;

    for (int idx = 0; idx < controls.size(); ++idx) {
        const FaultControlInfo &control = controls[idx];
        if (control.key == "inject_type") continue;

        QLabel *label = new QLabel(control.name + ":");
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QWidget *widget = createControlWidget(control);

        // ===================== 自动填充参数值 =====================
        fillControlWithValue(widget, control, paramValues, paramTextMap);

        int col = idx % 2;
        int labelCol = col * 2;
        int widgetCol = labelCol + 1;

        ui->gridLayout_4->addWidget(label, normalRow, labelCol);
        ui->gridLayout_4->addWidget(widget, normalRow, widgetCol);

        if (col == 1) normalRow++;
    }

    injectTypeRow = normalRow + 1;
    for(int idx = 0; idx < controls.size(); ++idx) {
        const FaultControlInfo &control = controls[idx];
        if(control.key != "inject_type") continue;

        QLabel *label = new QLabel(control.name + ":");
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QWidget *widget = createControlWidget(control);
        fillControlWithValue(widget, control, paramValues, paramTextMap);

        ui->gridLayout_4->addWidget(label, injectTypeRow, 0);
        ui->gridLayout_4->addWidget(widget, injectTypeRow, 1, 1, 3);
        break;
    }

    toggleDrawer(true);

    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) customTree->clearHighlight();

    // ===================== 点击行时，自动把详细参数显示到 paramTextEdit =====================
    QString detailText;
    QStringList exclude = {"inject_mode"};//只隐藏故障注入方式
    int paramIndex = 1; //参数一开始
    for(auto& ctrl : controls)
    {
        if(exclude.contains(ctrl.key)) continue;
        QString val = paramTextMap.value(ctrl.key).toString();
        if (val.isEmpty()) {
            val = paramValues.value(ctrl.key).toString();
        }
        if(!val.isEmpty())
        {
            QString prefix = QString("参数%1").arg(paramIndex);
            detailText += QString("%1 _ %2 : %3\n").arg(prefix, ctrl.name, val);
            paramIndex++;
        }
    }
    ui->paramtextEdit->clear();
    ui->paramtextEdit->setPlainText(detailText.trimmed());
    QTextBlockFormat blockFormat;
    blockFormat.setLineHeight(20,QTextBlockFormat::FixedHeight);
    QTextCursor cursor = ui->paramtextEdit->textCursor();
    cursor.select(QTextCursor::Document);
    cursor.mergeBlockFormat(blockFormat);
    updateCommandPreview(index); // 显示当前行指令
    showCommandFormat(profileKey, faultKey);//显示指令格式

    ui->infor->clear();
    for (const auto& ctrl : controls) {
        QString key = ctrl.key;
        if (paramValues.contains(key)) {
            bool ok;
            double val = paramValues[key].toDouble(&ok);
            if (ok) {
                generateParamCalcTip(profileKey, key, val);
            }
        }
    }

}


// 数值转指定字节数的16进制字节数组
QByteArray MainWindow::valueToHexBytes(qint64 value, int byteCount, bool bigEndian)
{
    QByteArray bytes;
    for (int i = 0; i < byteCount; i++) {
        if (bigEndian) {
            bytes.append((value >> ((byteCount - 1 - i) * 8)) & 0xFF);
        } else {
            bytes.append((value >> (i * 8)) & 0xFF);
        }
    }
    return bytes;
}


// 重写映射表解析函数
QMap<QString, QMap<QString, QMap<QString, QString>>> MainWindow::parseMappingTables(const QString &xmlPath)
{
    QMap<QString, QMap<QString, QMap<QString, QString>>> deviceMapping;
    QFile file(xmlPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "无法打开XML文件：" << xmlPath;
        return deviceMapping;
    }

    QXmlStreamReader xml(&file);
    QString currentProfileKey;
    while (!xml.atEnd() && !xml.hasError()) {
        QXmlStreamReader::TokenType token = xml.readNext();

        // 1. 匹配DeviceCommandRules节点（获取profileKey）
        if (token == QXmlStreamReader::StartElement && xml.name() == "DeviceCommandRules") {
            currentProfileKey = xml.attributes().value("profileKey").toString();
            continue;
        }

        // 2. 匹配MappingTable节点
        if (token == QXmlStreamReader::StartElement && xml.name() == "MappingTable" && !currentProfileKey.isEmpty()) {
            QString tableKey = xml.attributes().value("key").toString();
            QMap<QString, QString> table;

            while (!(xml.tokenType() == QXmlStreamReader::EndElement && xml.name() == "MappingTable")) {
                if (xml.tokenType() == QXmlStreamReader::StartElement && xml.name() == "Item") {
                    QString paramValue = xml.attributes().value("paramValue").toString();
                    QString cmdValue = xml.attributes().value("cmdValue").toString();
                    table[paramValue] = cmdValue;
                }
                xml.readNext();
            }
            deviceMapping[currentProfileKey][tableKey] = table;
        }

        // 3. 结束DeviceCommandRules节点
        if (token == QXmlStreamReader::EndElement && xml.name() == "DeviceCommandRules") {
            currentProfileKey.clear();
        }
    }

    if (xml.hasError()) {
        qWarning() << "XML解析错误：" << xml.errorString();
    }
    file.close();
    return deviceMapping;
}


// 重写解析函数
QMap<QString, QMap<QString, CommandRuleInfo>> MainWindow::parseCommandRules(const QString &xmlPath)
{
    QMap<QString, QMap<QString, CommandRuleInfo>> deviceRules;
    QFile file(xmlPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "无法打开XML文件：" << xmlPath;
        return deviceRules;
    }

    QXmlStreamReader xml(&file);
    QString currentProfileKey;
    while (!xml.atEnd() && !xml.hasError()) {
        QXmlStreamReader::TokenType token = xml.readNext();

        // 1. 匹配设备指令规则根节点（获取profileKey）
        if (token == QXmlStreamReader::StartElement && xml.name() == "DeviceCommandRules") {
            currentProfileKey = xml.attributes().value("profileKey").toString();
            continue;
        }

        // 2. 匹配CommandRule节点（按profileKey分类存储）
        if (token == QXmlStreamReader::StartElement && xml.name() == "CommandRule" && !currentProfileKey.isEmpty()) {
            CommandRuleInfo rule;
            rule.faultKey = xml.attributes().value("faultKey").toString();

            // 解析Byte/BitSegment逻辑（和原代码一致，此处省略）
            while (!(xml.tokenType() == QXmlStreamReader::EndElement && xml.name() == "CommandRule")) {
                if (xml.tokenType() == QXmlStreamReader::StartElement) {
                    if (xml.name() == "Byte") {
                        // 【原代码的Byte解析逻辑直接复用】
                        int index = xml.attributes().value("index").toInt() - 1;
                        QString fixedValue = xml.attributes().value("fixedValue").toString();
                        int byteLength = xml.attributes().value("byteLength").toInt();
                        QString paramKey = xml.attributes().value("paramKey").toString();
                        QString endian = xml.attributes().value("endian").toString();
                        double scale = xml.attributes().value("scale").toDouble();

                        if (!fixedValue.isEmpty()) {
                            QByteArray fixedBytes;
                            if (byteLength > 1) {
                                fixedBytes = QByteArray(byteLength, fixedValue.toInt(nullptr, 16));
                            } else {
                                fixedBytes = QByteArray(1, fixedValue.toInt(nullptr, 16));
                            }
                            rule.fixedBytes[index] = fixedBytes;
                        } else if (!paramKey.isEmpty()) {
                            ParamByteInfo paramByte;
                            paramByte.index = index;
                            paramByte.byteLength = byteLength > 0 ? byteLength : 1;
                            paramByte.paramKey = paramKey;
                            paramByte.endian = (endian == "big") ? QSysInfo::BigEndian : QSysInfo::LittleEndian;
                            paramByte.scale = scale > 0 ? scale : 1.0;
                            rule.paramBytes.append(paramByte);
                        }

                        // 解析BitSegment（原逻辑复用）
                        while (!(xml.tokenType() == QXmlStreamReader::EndElement && xml.name() == "Byte")) {
                            if (xml.tokenType() == QXmlStreamReader::StartElement && xml.name() == "BitSegment") {
                                int bitOffset = xml.attributes().value("bitOffset").toInt();
                                int bitLength = xml.attributes().value("bitLength").toInt();
                                QString fixedBitValue = xml.attributes().value("fixedValue").toString();
                                QString bitParamKey = xml.attributes().value("paramKey").toString();
                                QString mapKey = xml.attributes().value("mapKey").toString();

                                BitSegmentInfo bitSeg;
                                bitSeg.byteIndex = index;
                                bitSeg.bitOffset = bitOffset;
                                bitSeg.bitLength = bitLength;
                                bitSeg.fixedValue = fixedBitValue;
                                bitSeg.paramKey = bitParamKey;
                                bitSeg.mapKey = mapKey;

                                rule.bitSegments.append(bitSeg);
                            }
                            xml.readNext();
                        }
                    }
                }
                xml.readNext();
            }

            // 按profileKey + faultKey存储规则
            deviceRules[currentProfileKey][rule.faultKey] = rule;
        }

        // 3. 结束DeviceCommandRules节点时清空profileKey
        if (token == QXmlStreamReader::EndElement && xml.name() == "DeviceCommandRules") {
            currentProfileKey.clear();
        }
    }

    if (xml.hasError()) {
        qWarning() << "XML解析错误：" << xml.errorString();
    }
    file.close();
    return deviceRules;
}


// 基于XML指令规则组装30字节故障指令
QByteArray MainWindow::assembleFaultCommand(const QString &profileKey, const QString &faultKey)
{
    // 1. 初始化30字节指令
    QByteArray cmd(30, 0x00);

    // 2. 加载指令规则和映射表（按profileKey）
    QString xmlPath = QCoreApplication::applicationDirPath() + "/config/ADWE.xml";
    if (m_deviceCommandRules.isEmpty()) {
        m_deviceCommandRules = parseCommandRules(xmlPath);
        m_deviceMappingTables = parseMappingTables(xmlPath);
    }

    // 3. 获取当前设备+故障的指令规则（优先用设备专属规则，无则用default）
    CommandRuleInfo rule;
    if (m_deviceCommandRules.contains(profileKey)) {
        QMap<QString, CommandRuleInfo> &deviceRules = m_deviceCommandRules[profileKey];
        rule = deviceRules.value(faultKey, deviceRules.value("default"));
    } else {
        // 用ARINC429默认规则
        QMap<QString, CommandRuleInfo> &defaultRules = m_deviceCommandRules["ARINC429"];
        rule = defaultRules.value(faultKey, defaultRules.value("default"));
    }

    // 4. 读取用户输入参数
    QMap<QString, QString> paramTextMap;
    QMap<QString, QString> inputValues = getInputParamValues(paramTextMap);

    // 5. 填充固定值字节
    for (auto it = rule.fixedBytes.begin(); it != rule.fixedBytes.end(); ++it) {
        int index = it.key();
        QByteArray bytes = it.value();
        if (index >= 0 && index + bytes.size() <= 30) {
            cmd.replace(index, bytes.size(), bytes);
        } else {
            qDebug() << "固定字节索引" << index << "越界（30字节）";
        }
    }

    // 6. 处理位段配置
    for (const BitSegmentInfo &bitSeg : rule.bitSegments) {
        if (bitSeg.byteIndex < 0 || bitSeg.byteIndex >= 30) {
            continue;
        }

        uchar byteValue = cmd[bitSeg.byteIndex];
        uchar mask = ~(((1 << bitSeg.bitLength) - 1) << bitSeg.bitOffset);
        byteValue &= mask;

        QString valueStr;
        if (!bitSeg.fixedValue.isEmpty()) {
            valueStr = bitSeg.fixedValue;
        } else if (!bitSeg.paramKey.isEmpty()) {
            valueStr = inputValues.value(bitSeg.paramKey);

            // 按照设备加载映射
            if (!bitSeg.mapKey.isEmpty() && m_deviceMappingTables.contains(profileKey)
                && m_deviceMappingTables[profileKey].contains(bitSeg.mapKey)) {
                valueStr = m_deviceMappingTables[profileKey][bitSeg.mapKey].value(valueStr, valueStr);
            }
        }

        // 位值转换
        bool ok;
        int bitValue = valueStr.toInt(&ok, 2);
        if (!ok) {
            bitValue = valueStr.toInt(&ok);
        }
        if (ok) {
            byteValue |= (bitValue & ((1 << bitSeg.bitLength) - 1)) << bitSeg.bitOffset;
            cmd[bitSeg.byteIndex] = byteValue;
        } else {
            qDebug() << "位段值" << valueStr << "转换失败，跳过";
        }
    }

    // 7. 处理参数字节配置
    for (const ParamByteInfo &paramByte : rule.paramBytes) {
        if (paramByte.index < 0 || paramByte.index + paramByte.byteLength > 30)  continue;

        QString valueStr = inputValues.value(paramByte.paramKey);
        if (valueStr.isEmpty())  continue;

        double value = valueStr.toDouble();
        double codeValue = value;
        // 不同设备的参数转换规则
        if (profileKey == "ARINC825") {
            if (paramByte.paramKey == "high_amplitude") {
                            qDebug()<<"high_amplitude";
                codeValue = 8192 - (value * 10 / 107 * 8192);
            } else if (paramByte.paramKey == "low_amplitude") {
                double factor = value * 10.0 / 107.0;
                if (factor < 0)  factor = qAbs(factor);
                double vActual = 8192 + (factor * 8192);
                if (vActual > 16383)   vActual = 16383;
                codeValue = vActual;
            }
            else if (paramByte.paramKey == "slope") {
                QMap<int, int> slopeMap = {
                    {1, 7},    {2, 10},   {3, 13},   {4, 16},   {5, 20},
                    {6, 24},   {7, 28},   {8, 32},   {9, 36},   {10, 40},
                    {11, 44},  {12, 48},  {13, 52},  {14, 56},  {15, 60},
                    {16, 64},  {17, 68},  {18, 72},  {19, 76},  {20, 80},
                    {21, 84},  {22, 88},  {23, 92},  {24, 96},  {25, 100},
                    {26, 104}, {27, 108}, {28, 112}, {29, 116}, {30, 120},
                    {31, 240}, {32, 246}, {33, 252}, {34, 260}, {35, 270},
                    {36, 278}, {37, 286}, {38, 290}, {39, 300}, {40, 310},
                    {41, 327}, {42, 340}, {43, 353}, {44, 366}, {45, 368},
                    {46, 375}, {47, 381}, {48, 387}, {49, 392}, {50, 400}
                };

                int inputVal = qRound(value);
                codeValue = slopeMap[inputVal];
            }else if (paramByte.paramKey == "voltage_value") {
                double v_value = 8192 - value * 10.0 / 107.0 * 8192;
                codeValue = v_value;
            }else if(paramByte.paramKey == "noise_amplitude"){
                double vnoise = value * 10.0 / 107.0 * 8192;
                codeValue = vnoise;
            }
        }
        else if (profileKey == "ARINC429") {
            // 原ARINC429的转换逻辑
            if (paramByte.paramKey == "high_amplitude") {
                codeValue = 8192 - (value * 10 / 107 * 8192);
            } else if (paramByte.paramKey == "low_amplitude") {
                double factor = value * 10.0 / 107.0;
                if (factor < 0)  factor = qAbs(factor);
                double vActual = 8192 + (factor * 8192);
                if (vActual > 16383)   vActual = 16383;
                codeValue = vActual;
            }else if (paramByte.paramKey == "voltage_value") {
                double v_value = value * 10.0 / 107.0 * 8192 + 3300;
                codeValue = v_value;
            }else if(paramByte.paramKey == "noise_amplitude"){
                double vnoise = value * 10.0 / 107.0 * 8192 / 2;
                codeValue = vnoise;
            }else if (paramByte.paramKey == "slope") {
                int inputVal = qRound(value);
                int outputVal = inputVal * 7 + (inputVal + 1) / 2; // 核心映射公式
                codeValue = outputVal;
            }
        }

        // scale缩放 + 字节转换
        codeValue *= paramByte.scale;
        QByteArray bytes;
        if (paramByte.byteLength == 2) {
            quint16 val = static_cast<quint16>(qRound(codeValue));
            bytes.resize(2);
            bytes[0] = static_cast<char>(val & 0xFF);
            bytes[1] = static_cast<char>((val >> 8) & 0xFF);
        } else if (paramByte.byteLength == 4) {
            quint32 val = static_cast<quint32>(qRound(codeValue));
            bytes.resize(4);
            bytes[0] = static_cast<char>(val & 0xFF);
            bytes[1] = static_cast<char>((val >> 8) & 0xFF);
            bytes[2] = static_cast<char>((val >> 16) & 0xFF);
            bytes[3] = static_cast<char>((val >> 24) & 0xFF);
        } else if (paramByte.byteLength == 8) {
            quint64 val = static_cast<quint64>(qRound(codeValue));
            bytes.resize(8);
            for (int i = 0; i < 8; ++i) {
                bytes[i] = static_cast<char>((val >> (i * 8)) & 0xFF);
            }
        } else {
            quint8 val = static_cast<quint8>(qRound(codeValue));
            bytes = QByteArray(1, val);
        }

        if (paramByte.endian == QSysInfo::BigEndian && bytes.size() > 1) {
            std::reverse(bytes.begin(), bytes.end());
        }
        cmd.replace(paramByte.index, bytes.size(), bytes);
    }

    // 8. 计算校验和(Byte30)
    quint8 checkSum = 0;
    for (int i = 0; i < 29; i++) {
        checkSum += static_cast<quint8>(cmd[i]);
    }
    checkSum %= 255;
    cmd[29] = checkSum;
    return cmd;

}


// 下发指令到UDP设备
void MainWindow::sendCommandToDevice(const QByteArray &cmd)
{
    if (!udp) {
        QMessageBox::warning(this, "错误", "UDP模块未初始化！");
        return;
    }

    // 转换为16进制字符串用于日志
    QString hexCmd = cmd.toHex(' ').toUpper();
    qDebug() << QString("[故障指令下发] 目标IP:192.168.1.50:8100 | 指令长度:%1字节 | 内容:%2")
                    .arg(cmd.size()).arg(hexCmd);

    // 发送数据
    bool sendOk = udp->sendData(cmd, "192.168.1.50", 8100);

    if (sendOk) {
        qtLogInfo("指令下发成功：%s", hexCmd.toUtf8().constData());
        log_i("指令下发成功：%s", hexCmd.toUtf8().constData());
        udp->startAutoSendIdn("192.168.1.50", 8100, 2000);// 重启心跳检测
    } else {
        // 同步修改错误日志的占位符
        qtLogError("指令下发失败：%s", hexCmd.toUtf8().constData());
        QMessageBox::warning(this, "指令下发失败",
                             QString("无法发送指令到设备 192.168.1.50:8100\n指令内容：%1").arg(hexCmd));
    }
}


// 读取界面输入的参数值
QMap<QString, QString> MainWindow::getInputParamValues(QMap<QString, QString> &paramTextMap)
{
    QMap<QString, QString> inputValues;
    paramTextMap.clear();
    QLayoutItem *item = nullptr;
    int itemCount = ui->gridLayout_4->count();

    for (int i = 0; i < itemCount; i++) {
        item = ui->gridLayout_4->itemAt(i);
        if (!item || !item->widget())   continue;

        QLabel *label = qobject_cast<QLabel*>(item->widget());
        if (label) {
            QString labelText = label->text().trimmed();
            if (labelText.endsWith("：") || labelText.endsWith(":")) {
                labelText.chop(1);
            }

            // 找到对应的ControlKey
            QString controlKey = "";
            QList<FaultControlInfo> controls = m_treeLoader->getFaultControls(m_currentProfileKey, m_currentFaultKey);
            for (const FaultControlInfo &ctrl : controls) {
                if (ctrl.name == labelText) {
                    controlKey = ctrl.key;
                    break;
                }
            }
            if (controlKey.isEmpty()) {
                qDebug() << "标签" << labelText << "未匹配到controlKey";
                continue;
            }

            // 读取控件值
            i++;
            if (i >= itemCount) {
                qDebug() << "标签" << labelText << "无对应输入控件";
                break;
            }

            QWidget *ctrlWidget = ui->gridLayout_4->itemAt(i)->widget();
            if (!ctrlWidget) {
                qDebug() << "标签" << labelText << "对应控件为空";
                continue;
            }

            QString inputValue = "";
            QString inputText = "";
            if (QComboBox *combo = qobject_cast<QComboBox*>(ctrlWidget)) {
                inputValue = combo->currentData().toString();
                inputText = combo->currentText();
            } else if (QDoubleSpinBox *spin = qobject_cast<QDoubleSpinBox*>(ctrlWidget)) {
                inputValue = QString::number(spin->value());
                inputText = inputValue;
            } else if (QSpinBox *spin = qobject_cast<QSpinBox*>(ctrlWidget)) {
                inputValue = QString::number(spin->value());
                inputText = inputValue;
            }
            // ========== 修复：inject_type参数读取逻辑 ==========
            else if (controlKey == "inject_type") {
                QList<QCheckBox*> checkBoxes = ctrlWidget->findChildren<QCheckBox*>();
                int selectedValue = 0;
                QStringList selectedTexts;
                for (QCheckBox *cb : checkBoxes) {
                    if (cb->isChecked()) {
                        QString valStr = cb->property("checkboxValue").toString();
                        selectedValue += valStr.toInt(); // 累加选中值
                        selectedTexts.append(cb->text());
                    }
                }
                inputValue = QString::number(selectedValue);
                inputText = selectedTexts.join("、");
            }
            else {
                qDebug() << "未识别的控件类型：" << ctrlWidget->metaObject()->className();
            }

            inputValues[controlKey] = inputValue;
            paramTextMap[controlKey] = inputText;
        }
    }
    // group固定为00
    inputValues["group"] = "00";
    paramTextMap["group"] = "默认组";

    return inputValues;
}


//单步执行
void MainWindow::onSingleRunButtonClicked()
{
    if (m_isSingleRunning) {
        QMessageBox::warning(this, "提示", "正在执行中，请稍候！");
        return;
    }

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if (!model) {
        QMessageBox::warning(this, "错误", "获取故障列表模型失败！");
        return;
    }

    int rowCount = model->rowCount();
    if (rowCount == 0) {
        QMessageBox::information(this, "提示", "故障列表为空，无指令可发送！");
        return;
    }

    if (m_currentSendRow == -1) {
        m_currentSendRow = 0;
    }

    if (m_currentSendRow >= rowCount) {
        QMessageBox::information(this, "完成", "所有故障指令已发送完毕！");
        m_currentSendRow = -1;
        CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
        if (customTree) {
            customTree->clearHighlight();
        }
        return;
    }

    m_isSingleRunning = true;

    // 收集整组所有节点
    QList<QModelIndex> executeList;
    std::function<void(const QModelIndex&)> collectChildren;
    collectChildren = [&](const QModelIndex& parent) {
        executeList.append(parent);
        int childCount = model->rowCount(parent);
        for (int i = 0; i < childCount; ++i) {
            collectChildren(model->index(i, 0, parent));
        }
    };

    QModelIndex rootIndex = model->index(m_currentSendRow, 0);
    collectChildren(rootIndex);

    if (executeList.isEmpty()) {
        m_currentSendRow++;
        m_isSingleRunning = false;
        return;
    }

    // 全局延时后 同步执行整组
    qtLogInfo("单步：等待 %d ms 后执行第 %d 组（同步执行所有节点）", m_delayTime, m_currentSendRow+1);
    QTimer::singleShot(m_delayTime, this, [=]() {
        executeNodeWithDelay(executeList, model);
    });
}



// 同步执行一组所有节点，一起启动，各自定时停止
void MainWindow::executeNodeWithDelay(const QList<QModelIndex>& executeList, QStandardItemModel* model)
{
    if (executeList.isEmpty()) {
        m_currentSendRow++;
        m_isSingleRunning = false;
        return;
    }

    // ===================== 高亮整组（视觉上标记正在执行的组）=====================
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) {
        customTree->clearHighlight();
        // 高亮根节点
        auto rootIdx = executeList.first();
        customTree->setHighlightRow(rootIdx.row(), rootIdx.parent());
    }
    ui->treeView_2->scrollTo(executeList.first());
    QApplication::processEvents();

    // ===================== 同步发送所有节点指令 =====================
    for (const QModelIndex& idx : executeList) {
        if (!idx.isValid()) continue;

        QStandardItem* item = model->itemFromIndex(idx);
        if (!item) continue;

        QString faultKey = item->data(Qt::UserRole + 1).toString();
        QString profileKey = item->data(Qt::UserRole + 2).toString();
        QString fullPath = item->data(Qt::UserRole + 3).toString();
        QVariantMap paramValues = item->data(Qt::UserRole + 4).toMap();

        if (faultKey.isEmpty() || profileKey.isEmpty())
            continue;

        // 发送指令
        QByteArray cmd = assembleFaultCommand(profileKey, faultKey);
        sendCommandToDevice(cmd);
        QByteArray safePath = fullPath.toUtf8();
        qtLogInfo("已启动：%s", safePath.constData());
        // qtLogInfo("已启动：%s", qPrintable(fullPath));

        // ===================== 每个节点按自己时间停止 =====================
        int duration = 1000;
        if (paramValues.contains("duration"))
            duration = paramValues["duration"].toInt() * 1000;
        if (duration < 500) duration = 500;

        QByteArray pathBytes = fullPath.toUtf8();
        QTimer::singleShot(duration, this, [=]() {
            qtLogInfo("已停止：%s", pathBytes.constData());
        });
    }

    // ===================== 等组内最长时间结束后，进入下一组 =====================
    int maxDuration = 0;
    for (const QModelIndex& idx : executeList) {
        QStandardItem* item = model->itemFromIndex(idx);
        if (!item) continue;
        QVariantMap paramValues = item->data(Qt::UserRole + 4).toMap();
        int d = 1000;
        if (paramValues.contains("duration"))
            d = paramValues["duration"].toInt() * 1000;
        if (d > maxDuration) maxDuration = d;
    }

    QTimer::singleShot(maxDuration, this, [=]() {
        m_currentSendRow++;
        m_isSingleRunning = false;
        if (customTree) {
            customTree->clearHighlight();
        }
    });
}



//点击停止按钮
void MainWindow::onStopButtonClicked()
{
    QDialog* stopdialog = new QDialog(this);
    stopdialog->setWindowTitle("请选择停止的通道");
    stopdialog->setModal(true);//模态对话框，阻塞其他
    stopdialog->resize(200,180);

    // 主垂直布局（控制整体上下结构）
    QVBoxLayout *mainlayout = new QVBoxLayout(stopdialog);
    mainlayout->setSpacing(12);
    mainlayout->setContentsMargins(20,20,20,20);

    QHBoxLayout *colLayout = new QHBoxLayout();

    // 第二歩：创建第一列垂直布局（放通道1、2）
    QVBoxLayout *col1Layout = new QVBoxLayout();
    col1Layout->setSpacing(12); // 通道1、2的上下间距
    QCheckBox *channel1 = new QCheckBox("通道1",stopdialog);
    QCheckBox *channel2 = new QCheckBox("通道2",stopdialog);
    col1Layout->addWidget(channel1);
    col1Layout->addWidget(channel2);

    // 第三步：创建第二列垂直布局（放通道3、4）
    QVBoxLayout *col2Layout = new QVBoxLayout();
    col2Layout->setSpacing(12); // 通道3、4的上下间距
    QCheckBox *channel3 = new QCheckBox("通道3",stopdialog);
    QCheckBox *channel4 = new QCheckBox("通道4",stopdialog);
    col2Layout->addWidget(channel3);
    col2Layout->addWidget(channel4);

    colLayout->addLayout(col1Layout);
    colLayout->addLayout(col2Layout);

    mainlayout->addLayout(colLayout);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    QPushButton *confirmBtn = new QPushButton("确定", stopdialog);
    QPushButton *cancelBtn = new QPushButton("取消", stopdialog);
    btnLayout->addStretch(); // 按钮靠右对齐
    btnLayout->addWidget(confirmBtn);
    btnLayout->addSpacing(15);
    btnLayout->addWidget(cancelBtn);
    mainlayout->addLayout(btnLayout);

    // 按钮点击事件关联
    connect(confirmBtn, &QPushButton::clicked, stopdialog, &QDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, stopdialog, &QDialog::reject);

    // 显示对话框并处理选择结果
    if (stopdialog->exec() == QDialog::Accepted) {
        QStringList selectedChannels;
        if (channel1->isChecked()) selectedChannels << "1";
        if (channel2->isChecked()) selectedChannels << "2";
        if (channel3->isChecked()) selectedChannels << "3";
        if (channel4->isChecked()) selectedChannels << "4";

        if (selectedChannels.isEmpty()) {
            QMessageBox::information(this, "提示", "未选择任何通道！");
        } else {
            // 遍历选中的每个通道，生成并下发对应指令
            for (const QString &channel : selectedChannels) {
                //初始化30字节指令，默认全0
                QByteArray stopCmd(30, 0x00);

                //  设置第1字节
                int channelNum = channel.toInt();
                if (channelNum == 1 || channelNum == 2) {
                    stopCmd[0] = 0x00; // 1/2通道：第1字节00
                } else if (channelNum == 3 || channelNum == 4) {
                    stopCmd[0] = 0x01; // 3/4通道：第1字节01
                }

                //设置第2字节
                switch (channelNum) {
                case 1: stopCmd[1] = 0x00; break; // 00
                case 2: stopCmd[1] = 0x01; break; // 01
                case 3: stopCmd[1] = 0x00; break; // 10 (二进制10 = 十进制2)
                case 4: stopCmd[1] = 0x01; break; // 11 (二进制11 = 十进制3)
                default: stopCmd[1] = 0x00;
                }

                // 计算第30字节
                quint8 checkSum = 0;
                for (int i = 0; i < 29; i++) {
                    checkSum += static_cast<quint8>(stopCmd[i]);
                }
                checkSum %= 255;
                stopCmd[29] = checkSum;
                // 下发停止指令
                sendCommandToDevice(stopCmd);

                // // 日志记录
                // QString hexCmd = stopCmd.toHex(' ').toUpper();
                // qtLogInfo("停止通道%d指令下发成功：%s", channelNum, hexCmd.toUtf8().constData());
            }

            QString tip = QString("已选择停止通道：%1，指令已下发！").arg(selectedChannels.join("、"));
            QMessageBox::information(this, "提示", tip);
        }
    }

    // 释放对话框内存（避免泄漏）
    stopdialog->deleteLater();
}


//填充控件值
void MainWindow::fillControlWithValue(QWidget *widget, const FaultControlInfo &control, const QVariantMap &paramValues, const QVariantMap &paramTextMap)
{
    if (!widget) return;

    QString key = control.key;
    QString value = paramValues.value(key).toString();
    QString text = paramTextMap.value(key).toString();

    if (QComboBox *combo = qobject_cast<QComboBox*>(widget)) {

        if (!text.isEmpty()) {
            int idx = combo->findText(text);
            if (idx != -1) {
                combo->setCurrentIndex(idx);
                return;
            }
        }
        if (!value.isEmpty()) {
            int idx = combo->findData(value);
            if (idx != -1) {
                combo->setCurrentIndex(idx);
            }
        }
    } else if (QDoubleSpinBox *spin = qobject_cast<QDoubleSpinBox*>(widget)) {
        if (!value.isEmpty()) {
            spin->setValue(value.toDouble());
        }
    } else if (QSpinBox *spin = qobject_cast<QSpinBox*>(widget)) {
        if (!value.isEmpty()) {
            spin->setValue(value.toInt());
        }
    } else if (control.key == "inject_type") {
        // 处理复选框组
        QList<QCheckBox*> checkBoxes = widget->findChildren<QCheckBox*>();
        if (value.isEmpty()) return;

        int targetValue = value.toInt();
        for (QCheckBox *cb : checkBoxes) {
            QString valStr = cb->property("checkboxValue").toString();
            int cbValue = valStr.toInt();
            // 按位匹配选中状态
            cb->setChecked((targetValue & cbValue) == cbValue);
        }
    }
}


//新建
void MainWindow::onNewprobuttonClicked()
{
    // 新建项目提示（中文按钮：是、否、取消）
    QMessageBox msgBox;
    msgBox.setWindowTitle("新建项目");
    msgBox.setText("是否保存当前故障列表数据？\n未保存的修改将会丢失！");

    // 添加中文按钮
    QAbstractButton* btnYes = msgBox.addButton("是", QMessageBox::YesRole);
    QAbstractButton* btnNo = msgBox.addButton("否", QMessageBox::NoRole);
    QAbstractButton* btnCancel = msgBox.addButton("取消", QMessageBox::RejectRole);

    msgBox.exec();

    // 判断按钮
    if (msgBox.clickedButton() == btnCancel) {
        return;
    }
    if (msgBox.clickedButton() == btnYes) {
        onSavepushbuttonClicked();
    }

    // 否：直接执行清空
    clearAllProjectData();
    QMessageBox::information(this, "成功", "已创建空白新项目！");
    qtLogInfo("用户创建了新的空白故障项目");
}


//保存json--保存功能
void MainWindow::onSavepushbuttonClicked()
{
    // ========== 优先使用最后一次保存/导入的路径 ==========
    QString filePath = m_lastSaveFilePath;
    bool isFirstSave = filePath.isEmpty();

    // 首次保存/无原路径时，弹出对话框选择路径
    if (isFirstSave) {
        filePath = QFileDialog::getSaveFileName(
            this,
            "保存故障列表数据",
            QCoreApplication::applicationDirPath() + "/fault_data.json",
            "JSON文件 (*.json);;所有文件 (*.*)"
            );
        if (filePath.isEmpty()) {
            return; // 用户取消保存
        }
        // 记录首次保存的路径
        m_lastSaveFilePath = filePath;
    }

    // 2. 获取treeView_2的模型数据
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if (!model) {
        QMessageBox::warning(this, "错误", "获取表格模型失败！");
        return;
    }

    // ===================== 递归保存节点 =====================
    QJsonArray rootArray;

    // 保存
    std::function<void(QStandardItem*, QJsonArray&)> saveItemRecursive;
    saveItemRecursive = [&](QStandardItem *parentItem, QJsonArray &parentArray) {
        if (!parentItem) return;

        int rowCount = parentItem->rowCount();
        for (int row = 0; row < rowCount; ++row) {
            QStandardItem *firstCol = parentItem->child(row, 0);
            if (!firstCol) continue;

            // 保存当前行
            QJsonObject faultObj;
            QStringList headers = {"序号", "名称", "故障注入器", "故障模式", "通道", "故障应力", "故障方式"};
            for (int col = 0; col < 7; ++col) {
                QStandardItem *item = parentItem->child(row, col);
                faultObj[headers[col]] = item ? item->text() : "";
            }

            // 保存关键数据
            faultObj["faultKey"]   = firstCol->data(Qt::UserRole + 1).toString();
            faultObj["profileKey"] = firstCol->data(Qt::UserRole + 2).toString();
            faultObj["fullPath"]   = firstCol->data(Qt::UserRole + 3).toString();
            QVariantMap paramValues = firstCol->data(Qt::UserRole + 4).toMap();
            QVariantMap paramTextMap = firstCol->data(Qt::UserRole + 5).toMap();
            faultObj["paramValues"] = QJsonObject::fromVariantMap(paramValues);
            faultObj["paramTextMap"] = QJsonObject::fromVariantMap(paramTextMap);

            // ========== 递归保存子节点 ==========
            QJsonArray childrenArray;
            saveItemRecursive(firstCol, childrenArray);
            if (!childrenArray.isEmpty()) {
                faultObj["children"] = childrenArray;
            }

            parentArray.append(faultObj);
        }
    };

    // 从根节点开始保存
    saveItemRecursive(model->invisibleRootItem(), rootArray);

    // 4. 构建最终的JSON文档
    QJsonObject rootObj;
    rootObj["saveTime"] = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    rootObj["proname"] = ui->proname->text().trimmed();
    rootObj["creater"] = ui->creater->text().trimmed();
    rootObj["savepath"] = filePath;
    rootObj["notes"] = ui->notes->text().trimmed();
    rootObj["faultList"] = rootArray;

    QJsonDocument doc(rootObj);
    QByteArray jsonData = doc.toJson(QJsonDocument::Indented);

    // 5. 写入文件
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "错误", "无法打开文件：" + file.errorString());
        return;
    }

    file.write(jsonData);
    file.close();

    if (isFirstSave) {
        QMessageBox::information(this, "成功", QString("数据已保存到：\n%1").arg(filePath));
    } else {
        QMessageBox::information(this, "成功", QString("数据已覆盖保存到：\n%1").arg(filePath));
    }
}


//加载json--导入功能
void MainWindow::loadFaultDataFromJson(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "错误", "无法读取文件：" + file.errorString());
        return;
    }

    QByteArray jsonData = file.readAll();
    file.close();

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        QMessageBox::warning(this, "错误", "JSON解析失败：" + parseError.errorString());
        return;
    }

    QJsonObject rootObj = doc.object();
    QJsonArray faultArray = rootObj["faultList"].toArray();
    ui->proname->clear();
    ui->creater->clear();
    ui->notes->clear();
    ui->savepath->clear();
    ui->proname->setText(rootObj["proname"].toString().trimmed());
    ui->creater->setText(rootObj["creater"].toString().trimmed());
    ui->notes->setText(rootObj["notes"].toString().trimmed());
    ui->savepath->setText(rootObj["savepath"].toString().trimmed());

    // 清空现有数据
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if (!model) return;
    model->removeRows(0, model->rowCount());
    m_rowMetadata.clear();

    // ===================== 修复核心：递归加载节点 + 完整参数数据 =====================
    std::function<void(QJsonArray, QStandardItem*)> loadItemRecursive;
    loadItemRecursive = [&](QJsonArray arr, QStandardItem *parentItem) {
        for (int i = 0; i < arr.size(); ++i) {
            QJsonObject obj = arr[i].toObject();

            // 创建一行
            QList<QStandardItem*> row;
            QStringList headers = {"序号", "名称", "故障注入器", "故障模式", "通道", "故障应力", "故障方式"};
            for (int c = 0; c < 7; ++c) {
                row << new QStandardItem(obj[headers[c]].toString());
            }

            // 恢复关键数据（你原来的代码）
            row[0]->setData(obj["faultKey"].toString(),   Qt::UserRole + 1);
            row[0]->setData(obj["profileKey"].toString(), Qt::UserRole + 2);
            row[0]->setData(obj["fullPath"].toString(),   Qt::UserRole + 3);

            // ===================== 新增：恢复参数值和参数文本（修复点击不匹配） =====================
            QVariantMap paramValues = obj["paramValues"].toObject().toVariantMap();
            QVariantMap paramTextMap = obj["paramTextMap"].toObject().toVariantMap();
            row[0]->setData(paramValues, Qt::UserRole + 4);    // 参数值
            row[0]->setData(paramTextMap, Qt::UserRole + 5);   // 参数显示文本

            // 添加到父节点
            parentItem->appendRow(row);

            // 递归加载子节点
            if (obj.contains("children")) {
                loadItemRecursive(obj["children"].toArray(), row[0]);
            }
        }
    };

    // 从根节点开始加载
    loadItemRecursive(faultArray, model->invisibleRootItem());

    // 刷新序号
    CustomTreeView *tree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (tree) tree->updateSerialNumbers(model);

    m_lastSaveFilePath = filePath;
    QMessageBox::information(this, "成功", "树形数据加载完成！");
}


//导入
void MainWindow::onImportbtnclicked()
{
    // 先创建对话框对象
    QMessageBox msgBox;
    msgBox.setWindowTitle("导入项目");
    msgBox.setText("导入新项目会覆盖当前数据，是否保存当前故障列表？");

    // 自定义中文按钮：是、否、取消
    QAbstractButton* btnYes = msgBox.addButton("是", QMessageBox::YesRole);
    QAbstractButton* btnNo = msgBox.addButton("否", QMessageBox::NoRole);
    QAbstractButton* btnCancel = msgBox.addButton("取消", QMessageBox::RejectRole);

    msgBox.exec();

    if (msgBox.clickedButton() == btnCancel) {
        return;
    }
    if (msgBox.clickedButton() == btnYes) {
        onSavepushbuttonClicked();
    }
    QString filePath = QFileDialog::getOpenFileName(
        this,
        "导入故障列表数据",
        QCoreApplication::applicationDirPath(),
        "JSON文件 (*.json);;所有文件 (*.*)"
        );
    if (!filePath.isEmpty()) {
        this->loadFaultDataFromJson(filePath);
    }
}


//另存为
void MainWindow::onSaveasbuttonClicked()
{
    QString newFilePath = QFileDialog::getSaveFileName(
        this,
        "另存为故障列表数据",
        QCoreApplication::applicationDirPath() + "/fault_data_copy.json",
        "JSON文件 (*.json);;所有文件 (*.*)"
        );

    if (newFilePath.isEmpty()) return;

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if (!model) {
        QMessageBox::warning(this, "错误", "获取表格模型失败！");
        return;
    }

    // ===================== 递归保存 =====================
    QJsonArray rootArray;
    std::function<void(QStandardItem*, QJsonArray&)> saveItemRecursive;
    saveItemRecursive = [&](QStandardItem *parentItem, QJsonArray &parentArray) {
        if (!parentItem) return;
        int rowCount = parentItem->rowCount();
        for (int row = 0; row < rowCount; ++row) {
            QStandardItem *firstCol = parentItem->child(row, 0);
            if (!firstCol) continue;

            QJsonObject faultObj;
            QStringList headers = {"序号", "名称", "故障注入器", "故障模式", "通道", "故障应力", "故障方式"};
            for (int col = 0; col < 7; ++col) {
                QStandardItem *item = parentItem->child(row, col);
                faultObj[headers[col]] = item ? item->text() : "";
            }

            faultObj["faultKey"]   = firstCol->data(Qt::UserRole + 1).toString();
            faultObj["profileKey"] = firstCol->data(Qt::UserRole + 2).toString();
            faultObj["fullPath"]   = firstCol->data(Qt::UserRole + 3).toString();


            QJsonArray childrenArray;
            saveItemRecursive(firstCol, childrenArray);
            if (!childrenArray.isEmpty()) {
                faultObj["children"] = childrenArray;
            }
            parentArray.append(faultObj);
        }
    };

    saveItemRecursive(model->invisibleRootItem(), rootArray);

    QJsonObject rootObj;
    rootObj["saveTime"] = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    rootObj["proname"] = ui->proname->text().trimmed();
    rootObj["creater"] = ui->creater->text().trimmed();
    rootObj["savepath"] = newFilePath;
    rootObj["notes"] = ui->notes->text().trimmed();
    rootObj["faultList"] = rootArray;

    QJsonDocument doc(rootObj);
    QByteArray jsonData = doc.toJson(QJsonDocument::Indented);

    QFile file(newFilePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "错误", "无法打开文件：" + file.errorString());
        return;
    }

    file.write(jsonData);
    file.close();

    QMessageBox::information(this, "成功", "数据已另存为！");
}


// 清空treeview_2的所有数据
void MainWindow::onClearButtonClicked()
{
    QMessageBox msgBox;
    msgBox.setWindowTitle("确认清空");
    msgBox.setText("是否确定清空故障列表的所有数据？此操作不可恢复！");

    QAbstractButton* btnYes = msgBox.addButton("确定", QMessageBox::YesRole);
    QAbstractButton* btnNo = msgBox.addButton("取消", QMessageBox::NoRole);

    msgBox.exec();

    if (msgBox.clickedButton() != btnYes)  return;

    // 获取treeView_2的模型
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if (!model) {
        QMessageBox::warning(this, "错误", "获取表格模型失败，无法清空数据！");
        return;
    }

    // 清空表格所有行数据
    model->removeRows(0, model->rowCount());

    // 清空元数据
    m_rowMetadata.clear();

    // 清空参数布局
    clearGridLayout(ui->gridLayout_4);
    ui->label_13->setText("故障列表已清空");
    ui->label_13->setAlignment(Qt::AlignCenter);

    // 重置相关状态变量
    m_currentTableRow = -1;
    m_currentFaultKey.clear();
    m_currentProfileKey.clear();
    m_currentFullPath.clear();
    m_currentTopParentName.clear();
    m_currentThirdLevelName.clear();
    m_editingRow = -1;

    QMessageBox::information(this, "操作成功", "故障列表数据已全部清空！");
    // 清空后清除高亮
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) {
        customTree->clearHighlight();
    }
}


//清空表格
void MainWindow::onClearOnlineTimeout()
{
    // 所有设备列表（基准）
    QStringList allInjectors = {
        "ARINC429总线故障注入器",
        "ARINC825总线故障注入器",
        "ARINC664总线故障注入器"
    };

    // 遍历所有设备，没在在线列表里的就设为离线
    for (const QString& injector : allInjectors)
    {
        if (!m_onlineInjectors.contains(injector))
        {
            setInjectorIconToState1(injector); // 没收到标识 = 掉线
        }
    }

    // 清空在线列表，等待下一轮心跳
    m_onlineInjectors.clear();
    // 重启定时器，继续检测
    m_clearOnlineTimer->start(2500);
}


//清空项目
void MainWindow::clearAllProjectData()
{
    //清空故障列表
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if(model) model->removeRows(0,model->rowCount());
    //清空项目信息
    ui->proname->clear();
    ui->creater->clear();
    ui->notes->clear();
    ui->savepath->clear();
    //清空内部数据
    m_rowMetadata.clear();  //行元数据
    m_lastSaveFilePath.clear(); // 上次保存路径
    m_currentSendRow = -1; // 运行行号
    //清空参数面板
    clearGridLayout(ui->gridLayout_4);
    ui->label_13->setText("新建空白项目就绪");
    ui->label_13->setAlignment(Qt::AlignCenter);
    //重置状态变量
    m_currentTableRow = -1;
    m_currentFaultKey.clear();
    m_currentProfileKey.clear();
    m_currentFullPath.clear();
    m_currentTopParentName.clear();
    m_currentThirdLevelName.clear();
    m_editingRow = -1;
    //清除高亮
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) customTree->clearHighlight();
    //停止自动运行
    stopAutoRun();

}


//点击刷新树状图
void MainWindow::onRefreshBtnclicked()
{
    QStandardItemModel *oldmodel = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    if(oldmodel)
    {
        oldmodel->clear();
        ui->treeView->setModel(oldmodel);//重新绑定避免失效
    }
    //重新加载xml
    QString xmlPath = QCoreApplication::applicationDirPath() + "/config/ADWE.xml";
    bool treeload = m_treeLoader->loadFaultTree(xmlPath,ui->treeView);
    bool profileload = m_treeLoader->loadDeviceProfiles(xmlPath);
    //重置指令规则喝映射表
    m_deviceCommandRules.clear();
    m_deviceMappingTables.clear();
    m_deviceCommandRules = parseCommandRules(xmlPath);
    m_deviceMappingTables = parseMappingTables(xmlPath);
    //反馈
    if(treeload && profileload)
    {
        qtLogInfo("故障树刷新成功：重新读取XML配置文件");
        log_i("故障树刷新成功，XML路径：%s", xmlPath.toUtf8().data());
        QMessageBox::information(this, "刷新成功", "故障树已重新加载最新XML配置！");
    }else {
        qtLogError("故障树刷新失败：XML文件读取或解析错误");
        QMessageBox::warning(this, "刷新失败",
                             QString("故障树刷新失败！\n请检查XML文件：%1").arg(xmlPath));
    }
    ui->treeView->header()->hide();
}


// 搜索treeView节点
void MainWindow::onSearchButtonClicked()
{
    QInputDialog inputDialog(this);
    inputDialog.setWindowTitle("故障节点搜索");
    inputDialog.setLabelText("请输入要查找的节点名称（支持模糊匹配）：");
    inputDialog.setTextEchoMode(QLineEdit::Normal); // 正常输入模式
    inputDialog.setInputMode(QInputDialog::TextInput); // 文本输入模式

    inputDialog.setOkButtonText("确定");
    inputDialog.setCancelButtonText("取消");

    // 设置对话框居中显示
    inputDialog.setModal(true);
    inputDialog.move(this->geometry().center() - inputDialog.rect().center());

    // 显示对话框并获取结果
    bool isOk = (inputDialog.exec() == QDialog::Accepted);
    QString searchText = inputDialog.textValue().trimmed();

    if (!isOk || searchText.isEmpty()) {
        m_matchNodeList.clear(); // 清空缓存
        m_currentMatchIndex = -1;
        return;
    }

    // 获取treeView模型
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView->model());
    if (!model) {
        QMessageBox::warning(this, "错误", "故障树模型为空，无法搜索！");
        return;
    }
    // 3. 清空旧的匹配缓存，重新收集所有匹配节点
    m_matchNodeList.clear();
    m_currentMatchIndex = -1;
    collectAllMatchNodes(model->invisibleRootItem(), searchText);

    // 4. 处理搜索结果
    if (m_matchNodeList.isEmpty()) {
        qtLogWarn("未搜索到包含关键词「%s」的节点", searchText.toUtf8().data());
        QMessageBox::information(this, "搜索结果", QString("未找到包含「%1」的故障节点！").arg(searchText));
    } else if (m_matchNodeList.size() == 1) {
        locateToNode(m_matchNodeList[0]);
        QString nodeText = model->itemFromIndex(m_matchNodeList[0])->text();
        QMessageBox::information(this, "搜索成功", QString("找到1个匹配节点：\n%1").arg(nodeText));
    } else {
        m_currentMatchIndex = 0; // 从第一个开始
        showMultiMatchDialog(searchText);//弹出对话框
    }
}


// 收集所有匹配的节点
void MainWindow::collectAllMatchNodes(QStandardItem *parentItem, const QString &searchText)
{
    if (!parentItem) return;

    // 遍历当前节点的所有子节点
    for (int row = 0; row < parentItem->rowCount(); ++row) {
        QStandardItem *childItem = parentItem->child(row);
        if (!childItem) continue;

        // 模糊匹配（忽略大小写）
        if (childItem->text().contains(searchText, Qt::CaseInsensitive)) {
            m_matchNodeList.append(childItem->index()); // 缓存匹配节点索引
        }

        // 递归搜索子节点的子节点
        collectAllMatchNodes(childItem, searchText);
    }
}


// 定位到指定节点（展开+选中+滚动）
void MainWindow::locateToNode(const QModelIndex &nodeIndex)
{
    if (!nodeIndex.isValid()) return;

    // 1. 展开所有父节点
    QModelIndex parentIndex = nodeIndex.parent();
    while (parentIndex.isValid()) {
        ui->treeView->expand(parentIndex);
        parentIndex = parentIndex.parent();
    }

    // 2. 选中并滚动到目标节点（确保可视）
    ui->treeView->setCurrentIndex(nodeIndex);
    ui->treeView->scrollTo(nodeIndex, QAbstractItemView::EnsureVisible);

    // 3. 日志记录
    QStandardItem *item = qobject_cast<QStandardItemModel*>(ui->treeView->model())->itemFromIndex(nodeIndex);
    qtLogInfo("定位到节点：%s（第%d/%d个匹配结果）",
              item->text().toUtf8().data(),
              m_currentMatchIndex + 1,
              m_matchNodeList.size());
}


// 显示匹配节点的对话框
void MainWindow::showMultiMatchDialog(const QString &searchText)
{
    // 创建自定义对话框
    QDialog *multiDialog = new QDialog(this);
    multiDialog->setWindowTitle(QString("找到%1个匹配节点").arg(m_matchNodeList.size()));
    multiDialog->setModal(true);
    multiDialog->resize(350, 130);

    // 布局
    QVBoxLayout *mainLayout = new QVBoxLayout(multiDialog);

    // 提示标签
    QStandardItem *firstItem = qobject_cast<QStandardItemModel*>(ui->treeView->model())
                                   ->itemFromIndex(m_matchNodeList[m_currentMatchIndex]);
    QLabel *tipLabel = new QLabel(QString("共找到 %1 个包含「%2」的节点（当前：%3/%4）")
                                      .arg(m_matchNodeList.size())
                                      .arg(searchText)
                                      .arg(m_currentMatchIndex + 1)
                                      .arg(m_matchNodeList.size())
                                      .arg(firstItem->text()));
    tipLabel->setWordWrap(true);
    tipLabel->setAlignment(Qt::AlignCenter);
    tipLabel->setStyleSheet("font-size: 14px; margin-bottom: 20px;");

    // 按钮布局
    QHBoxLayout *btnLayout = new QHBoxLayout();
    QPushButton *prevBtn = new QPushButton("上一个");
    QPushButton *nextBtn = new QPushButton("下一个");

    // 设置按钮样式
    prevBtn->setMinimumWidth(80);
    nextBtn->setMinimumWidth(80);

    btnLayout->addStretch();
    btnLayout->addWidget(prevBtn);
    btnLayout->addSpacing(20);
    btnLayout->addWidget(nextBtn);
    btnLayout->addSpacing(20);

    btnLayout->addStretch();

    mainLayout->addWidget(tipLabel);
    mainLayout->addLayout(btnLayout);
    mainLayout->setContentsMargins(30, 30, 30, 30);

    // 首次定位到第一个节点
    locateToNode(m_matchNodeList[m_currentMatchIndex]);

    // 上一个按钮点击事件
    connect(prevBtn, &QPushButton::clicked, this, [=]() {
        // 切换到上一个节点（循环：0 → 最后一个）
        m_currentMatchIndex--;
        if (m_currentMatchIndex < 0) {
            m_currentMatchIndex = m_matchNodeList.size() - 1;
        }
        // 定位到上一个节点
        locateToNode(m_matchNodeList[m_currentMatchIndex]);
        // 更新提示文本
        QStandardItem *currentItem = qobject_cast<QStandardItemModel*>(ui->treeView->model())
                                         ->itemFromIndex(m_matchNodeList[m_currentMatchIndex]);
        tipLabel->setText(QString("共找到 %1 个包含「%2」的节点（当前：%3/%4）")
                              .arg(m_matchNodeList.size())
                              .arg(searchText)
                              .arg(m_currentMatchIndex + 1)
                              .arg(m_matchNodeList.size())
                              .arg(currentItem->text()));
    });

    // 下一个按钮点击事件
    connect(nextBtn, &QPushButton::clicked, this, [=]() {
        // 切换到下一个节点（循环）
        m_currentMatchIndex = (m_currentMatchIndex + 1) % m_matchNodeList.size();
        locateToNode(m_matchNodeList[m_currentMatchIndex]);
        // 更新提示文本
        QStandardItem *currentItem = qobject_cast<QStandardItemModel*>(ui->treeView->model())
                                         ->itemFromIndex(m_matchNodeList[m_currentMatchIndex]);
        tipLabel->setText(QString("共找到 %1 个包含「%2」的节点（当前：%3/%4）")
                              .arg(m_matchNodeList.size())
                              .arg(searchText)
                              .arg(m_currentMatchIndex + 1)
                              .arg(m_matchNodeList.size())
                              .arg(currentItem->text()));
    });

    // 对话框关闭时清空缓存
    connect(multiDialog, &QDialog::finished, this, [=]() {
        m_matchNodeList.clear();
        m_currentMatchIndex = -1;
        multiDialog->deleteLater();
    });

    // 显示对话框
    multiDialog->exec();
}


// 根据故障方式更新持续时间控件状态
void MainWindow::updateDurationControlStatus(const QString &injectTypeText)
{

    // 1. 遍历gridLayout_4中的所有控件，找到持续时间相关控件
    QWidget *durationWidget = nullptr;
    int itemCount = ui->gridLayout_4->count();

    for (int i = 0; i < itemCount; i++) {
        QLayoutItem *item = ui->gridLayout_4->itemAt(i);
        if (!item || !item->widget()) continue;

        // 找到持续时间的标签
        QLabel *label = qobject_cast<QLabel*>(item->widget());
        if (label && (label->text().contains("持续时间"))) {
            i++;
            if (i < itemCount) {
                durationWidget = ui->gridLayout_4->itemAt(i)->widget();
                break;
            }
        }
    }

    if (!durationWidget) {
        qDebug() << "未找到持续时间控件";
        return;
    }

    // 2. 根据故障方式设置启用/禁用
    if (injectTypeText.contains("定值注入")) {
        durationWidget->setEnabled(false); // 定时注入：禁用持续时间
    } else if (injectTypeText.contains("持续注入")) {
        durationWidget->setEnabled(true);  // 持续注入：启用持续时间
    }
}


//延迟按钮
void MainWindow::onDelayButtonClicked()
{
    QDialog delayDialog(this);
    delayDialog.setWindowTitle("设置指令延时时间");
    delayDialog.setModal(true); // 模态对话框，阻塞其他操作
    delayDialog.setFixedSize(350, 180);
    QVBoxLayout *mainLayout = new QVBoxLayout(&delayDialog);
    mainLayout->setSpacing(20);
    mainLayout->setContentsMargins(30, 30, 30, 30);

    QLabel *tipLabel = new QLabel("请输入指令下发的延时时间（单位：毫秒）：", &delayDialog);
    tipLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(tipLabel);

    // 2.2 延时输入框（限制输入范围：0ms ~ 30000ms）
    QSpinBox *delaySpinBox = new QSpinBox(&delayDialog);
    delaySpinBox->setRange(0, 30000); // 最小100ms，最大30秒
    delaySpinBox->setSingleStep(100);   // 步长100ms
    delaySpinBox->setValue(m_delayTime > 0 ? m_delayTime : 1000); // 默认1秒，或上次设置值
    delaySpinBox->setSuffix(" ms");    // 显示单位
    delaySpinBox->setAlignment(Qt::AlignCenter);
    delaySpinBox->setFixedWidth(200);
    mainLayout->addWidget(delaySpinBox, 0, Qt::AlignCenter);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    QPushButton *confirmBtn = new QPushButton("确认", &delayDialog);
    QPushButton *cancelBtn = new QPushButton("取消", &delayDialog);
    btnLayout->addStretch();
    btnLayout->addWidget(confirmBtn);
    btnLayout->addSpacing(20);
    btnLayout->addWidget(cancelBtn);
    btnLayout->addStretch();
    mainLayout->addLayout(btnLayout);

    connect(confirmBtn, &QPushButton::clicked, &delayDialog, &QDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, &delayDialog, &QDialog::reject);

    if (delayDialog.exec() == QDialog::Accepted) {
        // 保存设置的延时时间
        m_delayTime = delaySpinBox->value();
        // 提示用户设置成功
        QMessageBox::information(this, "设置成功",
                                 QString("指令延时时间已设置为：%1 毫秒").arg(m_delayTime));
        // 日志记录
        qtLogInfo("指令延时时间设置为：%d 毫秒", m_delayTime);
        log_i("指令延时时间设置为：%d 毫秒", m_delayTime);
    }
}


// 自动执行超时处理
void MainWindow::onAutoRunTimeout()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if (!model || !m_isAutoRunning || m_autoRunQueue.isEmpty()) {
        stopAutoRun();
        QMessageBox::information(this, "完成", "所有故障指令已执行完毕！");
        return;
    }
    if (m_isFirstRun) {
        m_isFirstRun = false;
        qtLogInfo("首次全局延时%dms结束，开始按行持续时间执行", m_delayTime);
    }
    if (m_isRowRunning)
        return;

    // ===================== 从队列取一个节点 =====================
    QModelIndex currentIndex = m_autoRunQueue.head();
    if (!currentIndex.isValid()) {
        m_autoRunQueue.dequeue();
        QTimer::singleShot(0, this, &MainWindow::onAutoRunTimeout);
        return;
    }

    // 高亮
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) {
        customTree->clearHighlight();
        customTree->setHighlightRow(currentIndex.row(), currentIndex.parent());
    }
    ui->treeView_2->scrollTo(currentIndex);

    QStandardItem *item = model->itemFromIndex(currentIndex);
    if (!item) {
        m_autoRunQueue.dequeue();
        QTimer::singleShot(0, this, &MainWindow::onAutoRunTimeout);
        return;
    }

    // ===================== 读取节点保存的参数 =====================
    QString faultKey    = item->data(Qt::UserRole + 1).toString();
    QString profileKey  = item->data(Qt::UserRole + 2).toString();
    QString fullPath    = item->data(Qt::UserRole + 3).toString();
    QVariantMap paramValues   = item->data(Qt::UserRole + 4).toMap();
    QVariantMap paramTextMap  = item->data(Qt::UserRole + 5).toMap();

    if (faultKey.isEmpty() || profileKey.isEmpty()) {
        qtLogInfo("跳过无参数节点：%s", qPrintable(fullPath));
        m_autoRunQueue.dequeue();
        QTimer::singleShot(0, this, &MainWindow::onAutoRunTimeout);
        return;
    }

    // ===================== 加载参数界面 =====================
    m_currentTableRow = currentIndex.row();
    m_currentFaultKey = faultKey;
    m_currentProfileKey = profileKey;
    m_currentFullPath = fullPath;

    clearGridLayout(ui->gridLayout_4);
    ui->label_13->setText(fullPath);
    ui->label_13->setAlignment(Qt::AlignCenter);

    QList<FaultControlInfo> controls = m_treeLoader->getFaultControls(profileKey, faultKey);
    if (controls.isEmpty()) {
        m_autoRunQueue.dequeue();
        QTimer::singleShot(0, this, &MainWindow::onAutoRunTimeout);
        return;
    }

    int normalRow = 0, injectTypeRow = 0;
    int idx = 0; // 循环下标
    for (auto &c : controls) {
        if (c.key == "inject_type") continue;

        QLabel *label = new QLabel(c.name + ":");
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QWidget *w = createControlWidget(c);
        fillControlWithValue(w, c, paramValues, paramTextMap);

        int col = idx % 2;
        ui->gridLayout_4->addWidget(label, normalRow, col*2);
        ui->gridLayout_4->addWidget(w, normalRow, col*2+1);

        idx++; //循环计数
        if (col == 1)
            normalRow++; //满2列才换行
    }

    injectTypeRow = normalRow + 1;
    for (auto &c : controls) {
        if (c.key != "inject_type") continue;
        QLabel *label = new QLabel(c.name + ":");
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QWidget *w = createControlWidget(c);
        fillControlWithValue(w, c, paramValues, paramTextMap);
        ui->gridLayout_4->addWidget(label, injectTypeRow, 0);
        ui->gridLayout_4->addWidget(w, injectTypeRow, 1, 1, 3);
        break;
    }

    toggleDrawer(true);

    // ===================== 读取参数并发送指令 =====================
    QMap<QString, QString> dummy;
    auto values = getInputParamValues(dummy);
    QByteArray cmd = assembleFaultCommand(profileKey, faultKey);
    sendCommandToDevice(cmd);

    // ===================== 获取持续时间 =====================
    int duration = 1000;
    if (values.contains("duration"))
        duration = values["duration"].toInt() * 1000;
    if (duration < 100) duration = 100;

    m_isRowRunning = true;
    m_rowDurationTimer->start(duration);
}


// 单行持续时间超时处理
void MainWindow::onRowDurationTimeout()
{
    if (!m_isAutoRunning || !m_isRowRunning)
        return;

    m_isRowRunning = false;

    // 执行完成，出队
    if (!m_autoRunQueue.isEmpty())
        m_autoRunQueue.dequeue();

    if (m_autoRunQueue.isEmpty()) {
        stopAutoRun();
        return;
    }

    // 继续下一个
    if (m_isAutoRunning && !m_autoRunQueue.isEmpty())
        m_autoRunTimer->start(0);
}


// 启动自动执行
void MainWindow::startAutoRun()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    if (!model) {
        QMessageBox::warning(this, "错误", "获取故障列表模型失败！");
        return;
    }

    int rowCount = model->rowCount();
    if (rowCount == 0) {
        QMessageBox::information(this, "提示", "故障列表为空，无指令可执行！");
        return;
    }

    // 如果正在执行，先停止
    if (m_isAutoRunning) {
        stopAutoRun();
    }

    // ===================== 关键修改：生成执行队列（深度优先遍历整棵树）=====================
    m_autoRunQueue.clear();

    std::function<void(QModelIndex)> traverse;
    traverse = [&](QModelIndex parent) {
        int rows = model->rowCount(parent);
        for (int i = 0; i < rows; ++i) {
            QModelIndex idx = model->index(i, 0, parent);
            m_autoRunQueue.enqueue(idx);      // 加入执行队列
            traverse(idx);                    // 递归子节点
        }
    };

    traverse(QModelIndex()); // 遍历整棵树

    if (m_autoRunQueue.isEmpty()) {
        QMessageBox::information(this, "提示", "没有可执行的故障节点！");
        return;
    }

    // 初始化自动执行状态
    m_isAutoRunning = true;
    m_isFirstRun = true;
    m_isRowRunning = false;

    // 首次全局延时
    m_autoRunTimer->start(m_delayTime);

    ui->runbutton->setIcon(QIcon(":/images/stop1.png"));
}


// 停止自动执行
void MainWindow::stopAutoRun()
{
    m_isAutoRunning = false;
    m_autoRunTimer->stop();

    // 新增：停止单行定时器
    m_isRowRunning = false;
    m_rowDurationTimer->stop();
    m_rowDurationMap.clear();

    // 清除高亮
    CustomTreeView *customTree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if (customTree) {
        customTree->clearHighlight();
    }

    // 重置按钮状态
    ui->runbutton->setIcon(QIcon(":/images/run.png"));
    qtLogInfo("自动执行已停止，当前执行到第%d行", m_autoRunCurrentRow + 1);
}


//运行
void MainWindow::onRunButtonClicked()
{
    if (m_isAutoRunning) {
        stopAutoRun();
    } else {
        startAutoRun();
    }
}


//复制
void MainWindow::copyTreeViewRow()
{
    QModelIndex selectedIndex = ui->treeView_2->currentIndex();
    if (!selectedIndex.isValid()) {
        QMessageBox::warning(this, "提示", "未选中任何行，无法复制！");
        return;
    }

    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    int row = selectedIndex.row();
    QModelIndex parent = selectedIndex.parent();

    QStandardItem *firstItem = model->itemFromIndex(model->index(row,0,parent));
    if(!firstItem) return;

    // 复制核心数据
    QString faultKey = firstItem->data(Qt::UserRole+1).toString();
    QString profileKey = firstItem->data(Qt::UserRole+2).toString();
    QString fullPath = firstItem->data(Qt::UserRole+3).toString();
    QVariantMap paramValues   = firstItem->data(Qt::UserRole + 4).toMap();
    QVariantMap paramTextMap  = firstItem->data(Qt::UserRole + 5).toMap();

    QVariantList columnData;
    for(int col=0;col<7;col++){
        QStandardItem *item = model->itemFromIndex(model->index(row,col,parent));
        columnData.append(item?item->text():"");
    }

    QVariantMap meta;
    meta["faultKey"] = faultKey;
    meta["profileKey"] = profileKey;
    meta["fullPath"] = fullPath;
    meta["paramValues"]  = QJsonObject::fromVariantMap(paramValues);
    meta["paramTextMap"] = QJsonObject::fromVariantMap(paramTextMap);

    QJsonObject obj;
    obj["columnData"] = QJsonArray::fromVariantList(columnData);
    obj["meta"] = QJsonObject::fromVariantMap(meta);

    QJsonDocument doc(obj);
    QApplication::clipboard()->setText(doc.toJson());
    qtLogInfo("复制一行故障数据成功");
}


// 粘贴
void MainWindow::pasteTreeViewRow()
{
    QString text = QApplication::clipboard()->text();
    if(text.isEmpty()) return;

    QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    if(doc.isNull()) return;

    QJsonObject obj = doc.object();
    QJsonArray columnData = obj["columnData"].toArray();
    //QVariantMap meta = obj["meta"].toObject().toVariantMap();
    QJsonObject metaObj = obj["meta"].toObject();

    QString faultKey = metaObj["faultKey"].toString();
    QString profileKey = metaObj["profileKey"].toString();
    QString fullPath = metaObj["fullPath"].toString();
    QVariantMap paramValues = metaObj["paramValues"].toObject().toVariantMap();
    QVariantMap paramTextMap = metaObj["paramTextMap"].toObject().toVariantMap();


    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    QModelIndex sel = ui->treeView_2->currentIndex();
    int row = sel.isValid() ? sel.row()+1 : model->rowCount();
    QModelIndex parent = sel.parent();

    model->insertRow(row,parent);

    for(int col=0;col<7 && col<columnData.size();col++){
        model->setItem(row,col,new QStandardItem(columnData[col].toString()));
    }

    // ========== 粘贴时必须存这3个值 ==========
    QStandardItem *firstItem = model->itemFromIndex(model->index(row,0,parent));
    if(firstItem){
        firstItem->setData(faultKey,        Qt::UserRole + 1);
        firstItem->setData(profileKey,      Qt::UserRole + 2);
        firstItem->setData(fullPath,        Qt::UserRole + 3);
        firstItem->setData(paramValues,     Qt::UserRole + 4);   // 参数值
        firstItem->setData(paramTextMap,    Qt::UserRole + 5);   // 参数显示文本
    }

    CustomTreeView *tree = qobject_cast<CustomTreeView*>(ui->treeView_2);
    if(tree) tree->updateSerialNumbers(model);

    qtLogInfo("粘贴一行故障数据成功");
}


// 保存当前treeView_2的完整数据快照到撤销栈
void MainWindow::saveUndoSnapshot()
{

}


// 撤销按钮点击事件
void MainWindow::onUndoButtonClicked()
{

}


//点击退出程序
void MainWindow::onQuitClicked()
{
    QMessageBox msgBox(this);
    msgBox.setWindowTitle("退出程序");
    msgBox.setText("程序即将退出，是否保存当前故障列表项目？");
    msgBox.setIcon(QMessageBox::Question);

    QPushButton *btnSave = msgBox.addButton("保存并退出", QMessageBox::AcceptRole);
    QPushButton *btnDontSave = msgBox.addButton("不保存", QMessageBox::RejectRole);
    QPushButton *btnCancel = msgBox.addButton("取消", QMessageBox::RejectRole);
    msgBox.exec();

    if (msgBox.clickedButton() == btnCancel) {
        // 取消退出
        return;
    }
    else if (msgBox.clickedButton() == btnSave) {
        // 先保存
        onSavepushbuttonClicked();
    }
    else if (msgBox.clickedButton() == btnDontSave) {
        // 不保存，直接退出
    }

    // 最后确认是否退出
    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        "确认退出",
        "确定要关闭故障注入系统吗？",
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
        );

    if (reply == QMessageBox::Yes) {
        qApp->quit();
    }
}


void MainWindow::updateCommandPreview(const QModelIndex &index)
{
    if(!index.isValid())
    {
        ui->command->clear();
        return;
    }
    QStandardItemModel *model = qobject_cast<QStandardItemModel*>(ui->treeView_2->model());
    QStandardItem *item = model->itemFromIndex(index.siblingAtColumn(0));
    if(!item) return;
    QString faultkey = item->data(Qt::UserRole + 1).toString();
    QString profilekey = item->data(Qt::UserRole + 2).toString();
    if(faultkey.isEmpty() || profilekey.isEmpty())
    {
        ui->command->clear();
        return;
    }
    QByteArray cmd = assembleFaultCommand(profilekey, faultkey);
    QString cmdHex = cmd.toHex(' ').toUpper();
    ui->command->setText(cmdHex);
}

//格式字符串
QString generateCommandFormat(const QString &profileKey, const QString &faultKey)
{
    auto paramToChinese = [](const QString &key) -> QString
    {
        static QMap<QString, QString> map =
            {
                {"group", "组号"},
                {"channel", "通道"},
                {"resistance", "电阻值"},
                {"high_amplitude", "高电平幅度"},
                {"low_amplitude", "低电平幅度"},
                {"voltage_value", "共模电压值"},
                {"slope", "输出斜率"},
                {"noise_type", "噪声类型"},
                {"noise_amplitude", "噪声幅度"},
                {"noise_Frequency", "噪声频率"},
                {"Baud_rate", "波特率"},
                {"delay_time", "延迟时间"},
                {"regulation_ratio", "调节比例"},
                {"fault_position", "故障位置"},
                {"fault_mode", "故障模式"},
                {"fault_index", "故障索引"},
                {"fault_length", "故障长度"},
                {"fault_value", "故障值"},
                {"data_length", "数据帧长度"},
                {"inject_type", "故障类型"}
            };
        return map.value(key, key);
    };

    // 层编码 → 层名称
    auto getLayerName = [](const QString &val) -> QString {
        if (val == "01") return "物理层";
        if (val == "10") return "电气层";
        if (val == "11") return "协议层";
        return "固定" + val;
    };

    QString cmdText;
    QString xmlPath = QCoreApplication::applicationDirPath() + "/config/ADWE.xml";
    QFile file(xmlPath);

    if (!file.open(QIODevice::ReadOnly)) return "无法打开配置文件";

    QDomDocument doc;
    doc.setContent(&file);
    file.close();

    QDomNodeList rules = doc.elementsByTagName("DeviceCommandRules");
    for(int i = 0; i < rules.size(); i++)
    {
        QDomElement ruleEle = rules.item(i).toElement();
        if(ruleEle.attribute("profileKey") != profileKey) continue;

        QDomNodeList cmds = ruleEle.elementsByTagName("CommandRule");
        for(int j = 0; j < cmds.size(); j++)
        {
            QDomElement cmdEle = cmds.item(j).toElement();
            if(cmdEle.attribute("faultKey") != faultKey) continue;

            QStringList parts;
            QDomNodeList bytes = cmdEle.elementsByTagName("Byte");

            for(int b = 0; b < bytes.size(); b++)
            {
                QDomElement byteEle = bytes.item(b).toElement();
                int idx = byteEle.attribute("index").toInt();
                int len = byteEle.attribute("byteLength", "1").toInt();
                QString desc;

                QDomNodeList bits = byteEle.elementsByTagName("BitSegment");
                if(!bits.isEmpty())
                {
                    QStringList bitParts;
                    QString layerCode;

                    for(int k = 0; k < bits.size(); k++)
                    {
                        QDomElement bitEle = bits.item(k).toElement();
                        int offset = bitEle.attribute("bitOffset").toInt();
                        int length = bitEle.attribute("bitLength").toInt();
                        QString p = bitEle.attribute("paramKey");
                        QString f = bitEle.attribute("fixedValue");
                        QString bitText;

                        if (!p.isEmpty()) {
                            bitText = paramToChinese(p);
                        } else if (!f.isEmpty()) {
                            // 判断是不是层编码
                            if (offset == 1 && length == 2) {
                                layerCode = f;
                                bitText = getLayerName(f);
                            } else {
                                // 物理层 → 故障类型，其他 → 故障模式
                                if (layerCode == "01") {
                                    bitText = "故障类型";
                                } else {
                                    bitText = "故障模式";
                                }
                            }
                        } else {
                            bitText = "保留";
                        }

                        if (length == 1)
                            bitParts << QString("%1(bit%2)").arg(bitText).arg(offset);
                        else
                            bitParts << QString("%1(bit%2-%3)").arg(bitText).arg(offset).arg(offset + length - 1);
                    }
                    desc = bitParts.join("+");
                }
                else if(!byteEle.attribute("fixedValue").isEmpty())
                {
                    desc = "固定" + byteEle.attribute("fixedValue");
                }
                else if(!byteEle.attribute("paramKey").isEmpty())
                {
                    desc = paramToChinese(byteEle.attribute("paramKey"));
                }
                else
                {
                    desc = "参数";
                }

                if (len == 1)
                    parts << QString("%1(Byte%2)").arg(desc).arg(idx);
                else
                    parts << QString("%1(Byte%2~%3)").arg(desc).arg(idx).arg(idx+len-1);
            }

            parts << "校验和(Byte30)";
            cmdText = parts.join("\n");
            return cmdText;
        }
    }
    return "无指令格式";
}


void MainWindow::showCommandFormat(const QString &profileKey, const QString &faultKey)
{
    QString cmdText = generateCommandFormat(profileKey, faultKey);
    ui->format->setText(cmdText);
}


void MainWindow::generateParamCalcTip(const QString &profileKey, const QString &paramKey, double inputValue)
{

    if(profileKey == "ARINC429")
    {
        if(paramKey == "high_amplitude")
        {
            double realValue = 8192 - (inputValue * 10 / 107 * 8192);
            ui->infor->append(QString("实际下发高幅值 = 8192 - (设置值 × 10 ÷ 107 × 8192)"));
            ui->infor->append(QString("输入值：%1    计算结果：%2").arg(inputValue).arg(realValue, 0, 'f', 2));
            ui->infor->append("");
        }
        if (paramKey == "low_amplitude") {
            double temp = qAbs(inputValue * 10 / 107);
            double realValue = 8192 + temp * 8192;
            ui->infor->append(QString("实际下发低幅值 = 8192 + |设置值 × 10 ÷ 107| × 8192"));
            ui->infor->append(QString("输入值：%1    计算结果：%2").arg(inputValue).arg(realValue, 0, 'f', 2));
            ui->infor->append("");
        }
        if (paramKey == "voltage_value") {
            double realValue = inputValue * 10 / 107 * 8192 + 3300;
            ui->infor->append(QString("实际下发电压值 = 设置值 × 10 ÷ 107 × 8192 + 3300"));
            ui->infor->append(QString("输入值：%1    计算结果：%2").arg(inputValue).arg(realValue, 0, 'f', 2));
            ui->infor->append("");
        }
        if (paramKey == "noise_amplitude") {
            double realValue = (inputValue * 10 / 107 * 8192) / 2;
            ui->infor->append(QString("实际下发噪声幅值 = (设置值 × 10 ÷ 107 × 8192) ÷ 2"));
            ui->infor->append(QString("输入值：%1    计算结果：%2").arg(inputValue).arg(realValue, 0, 'f', 2));
            ui->infor->append("");
        }
        if (paramKey == "slope") {
            QMap<int, int> slopeMap = {
                {1, 7},    {2, 10},   {3, 13},   {4, 16},   {5, 20},
                {6, 24},   {7, 28},   {8, 32},   {9, 36},   {10, 40},
                {11, 44},  {12, 48},  {13, 52},  {14, 56},  {15, 60},
                {16, 64},  {17, 68},  {18, 72},  {19, 76},  {20, 80},
                {21, 84},  {22, 88},  {23, 92},  {24, 96},  {25, 100},
                {26, 104}, {27, 108}, {28, 112}, {29, 116}, {30, 120},
                {31, 240}, {32, 246}, {33, 252}, {34, 260}, {35, 270},
                {36, 278}, {37, 286}, {38, 290}, {39, 300}, {40, 310},
                {41, 327}, {42, 340}, {43, 353}, {44, 366}, {45, 368},
                {46, 375}, {47, 381}, {48, 387}, {49, 392}, {50, 400}
            };
            int key = qRound(inputValue); // 转成整数查表
            int realValue = slopeMap.value(key, -1); // 找不到返回-1
            ui->infor->append(QString("实际下发斜率 = 查询内部映射表"));
            ui->infor->append("------------------- 斜率映射表 -------------------");
            for (auto it = slopeMap.begin(); it != slopeMap.end(); ++it) {
                ui->infor->append(QString("key = %1\t →\t value = %2")
                                      .arg(it.key(), 2)   // 占2位对齐
                                      .arg(it.value()));
            }
            ui->infor->append(QString("输入值：%1    查表结果：%2").arg(inputValue).arg(realValue));
            ui->infor->append("");
        }
    }
    else if (profileKey == "ARINC825")
    {
        if (paramKey == "high_amplitude") {
            double realValue = 8192 - (inputValue * 10 / 107 * 8192);
            ui->infor->append(QString("实际下发高幅值 = 8192 - (设置值 × 10 ÷ 107 × 8192)"));
            ui->infor->append(QString("输入值：%1    计算结果：%2").arg(inputValue).arg(realValue, 0, 'f', 2));
            ui->infor->append("");
        }
        if (paramKey == "low_amplitude") {
            double temp = qAbs(inputValue * 10 / 107);
            double realValue = 8192 + temp * 8192;
            ui->infor->append(QString("实际下发低幅值 = 8192 + |设置值 × 10 ÷ 107| × 8192"));
            ui->infor->append(QString("输入值：%1    计算结果：%2").arg(inputValue).arg(realValue, 0, 'f', 2));
            ui->infor->append("");
        }
        if (paramKey == "voltage_value") {
            double realValue = 8192 - inputValue * 10 / 107 * 8192;
            ui->infor->append(QString("实际下发电压值 = 8192 - 设置值 × 10 ÷ 107 × 8192"));
            ui->infor->append(QString("输入值：%1    计算结果：%2").arg(inputValue).arg(realValue, 0, 'f', 2));
            ui->infor->append("");
        }
        if (paramKey == "noise_amplitude") {
            double realValue = inputValue * 10 / 107 * 8192;
            ui->infor->append(QString("实际下发噪声幅值 = 设置值 × 10 ÷ 107 × 8192"));
            ui->infor->append(QString("输入值：%1    计算结果：%2").arg(inputValue).arg(realValue, 0, 'f', 2));
            ui->infor->append("");
        }
        if (paramKey == "fault_position") {
            double realValue = inputValue + 1;
            ui->infor->append(QString("实际下发故障位置 = 设置值 + 1"));
            ui->infor->append(QString("输入值：%1    计算结果：%2").arg(inputValue).arg(realValue, 0, 'f', 0));
        }
    }
    else if (profileKey == "ARINC664")
    {
        if (paramKey == "fault_position") {
            double realValue = inputValue;
            ui->infor->append(QString("实际下发故障位置：%1").arg(inputValue));
        }
    }
}
