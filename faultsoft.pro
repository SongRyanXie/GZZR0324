QT       += core gui xml network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000


SOURCES += \
    comboboxdelegate.cpp \
    customtreeview.cpp \
    dialoginstruction.cpp \
    faulttreeloader.cpp \
    login.cpp \
    main.cpp \
    mainwindow.cpp \
    qtlogger.cpp \
    treemodel.cpp \
    udpworker.cpp \
    userconfig.cpp


HEADERS += \
    SourceTreeView.h \
    comboboxdelegate.h \
    customtreeview.h \
    dialoginstruction.h \
    elog.h \
    elog/elog.h \
    elog/elog_file.h \
    elog/elog_file_cfg.h \
    elog/pthread.h \
    elog/sched.h \
    elog/semaphore.h \
    elog_port.h \
    elog_utils.h \
    faulttreeloader.h \
    login.h \
    mainwindow.h \
    qtlogger.h \
    treemodel.h \
    udpworker.h \
    userconfig.h

FORMS += \
    dialoginstruction.ui \
    login.ui \
    mainwindow.ui \
    userconfig.ui


# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    resource.qrc

# 定义config文件夹路径，复制XML文件到输出目录
CONFIG_DIR = $$PWD/config
config.files = $$CONFIG_DIR/canshu.xml
config.path = $$OUT_PWD/config
INSTALLS += config

# 将config文件加入项目视图（方便管理）
OTHER_FILES += $$CONFIG_DIR/canshu.xml

win32 {
    # 链接库路径（项目根目录，最稳定）
    LIBS += -L$$PWD/ -lElogDLL

    # 头文件路径（你已经有 elog 文件夹，直接包含）
    INCLUDEPATH += $$PWD/elog
    DEPENDPATH += $$PWD/elog

}

RC_ICONS = app.ico  # 图标文件名exe

CONFIG(release, debug|release): {
    QMAKE_POST_LINK += ren $$OUT_PWD/FaultManager.exe "故障管理软件.exe" $$escape_expand(\n\t)
}
