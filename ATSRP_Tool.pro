QT       += core gui sql

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

# 包含分层架构源文件
SOURCES += \
    main.cpp \
    mainwindow.cpp \
    ui/apptheme.cpp \
    ui/playbackguarddialog.cpp \
    ui/scripteditordialog.cpp \
    ui/statusindicator.cpp \
    driver/eventanchor.cpp \
    driver/eventdriver.cpp \
    driver/hotkeymanager.cpp \
    driver/windowhelpers.cpp \
    data/datapaths.cpp \
    data/scriptdocument.cpp \
    data/scriptfileservice.cpp \
    data/scriptmanager.cpp \
    data/scriptmetadata.cpp \
    service/auditlog.cpp \
    service/diagnostics.cpp \
    service/playbacktiming.cpp \
    service/playbacksafety.cpp \
    service/inputfilters.cpp \
    service/taskscheduler.cpp \
    service/headlessrunner.cpp \
    service/coreservice.cpp

HEADERS += \
    mainwindow.h \
    ui/apptheme.h \
    ui/playbackguarddialog.h \
    ui/scripteditordialog.h \
    ui/statusindicator.h \
    driver/eventanchor.h \
    driver/eventdriver.h \
    driver/hotkeymanager.h \
    driver/windowhelpers.h \
    data/datapaths.h \
    data/scriptdocument.h \
    data/scriptfileservice.h \
    data/scriptmanager.h \
    data/scriptmetadata.h \
    data/playbackoptions.h \
    service/auditlog.h \
    service/diagnostics.h \
    service/playbacktiming.h \
    service/playbacksafety.h \
    service/inputfilters.h \
    service/taskscheduler.h \
    service/headlessrunner.h \
    service/coreservice.h

FORMS += \
    mainwindow.ui

RESOURCES += \
    resources/app.qrc

RC_FILE = resources/app.rc

# 包含路径
INCLUDEPATH += driver data service

# 添加Windows库链接
win32 {
    LIBS += -luser32
}

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
