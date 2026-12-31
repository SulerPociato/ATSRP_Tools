QT += core gui widgets sql testlib

CONFIG += c++17 testcase console
CONFIG -= app_bundle

TARGET = tst_atsrp_tool
TEMPLATE = app

INCLUDEPATH += .. ../driver ../data ../service
LIBS += -luser32

SOURCES += \
    tst_mainwindow.cpp \
    ../mainwindow.cpp \
    ../ui/apptheme.cpp \
    ../ui/playbackguarddialog.cpp \
    ../ui/scripteditordialog.cpp \
    ../ui/statusindicator.cpp \
    ../driver/eventanchor.cpp \
    ../driver/eventdriver.cpp \
    ../driver/hotkeymanager.cpp \
    ../driver/windowhelpers.cpp \
    ../data/datapaths.cpp \
    ../data/scriptdocument.cpp \
    ../data/scriptfileservice.cpp \
    ../data/scriptmanager.cpp \
    ../data/scriptmetadata.cpp \
    ../service/auditlog.cpp \
    ../service/diagnostics.cpp \
    ../service/playbacktiming.cpp \
    ../service/playbacksafety.cpp \
    ../service/inputfilters.cpp \
    ../service/taskscheduler.cpp \
    ../service/headlessrunner.cpp \
    ../service/coreservice.cpp

HEADERS += \
    ../mainwindow.h \
    ../ui/apptheme.h \
    ../ui/playbackguarddialog.h \
    ../ui/scripteditordialog.h \
    ../ui/statusindicator.h \
    ../driver/eventanchor.h \
    ../driver/eventdriver.h \
    ../driver/hotkeymanager.h \
    ../driver/windowhelpers.h \
    ../data/datapaths.h \
    ../data/scriptdocument.h \
    ../data/scriptfileservice.h \
    ../data/scriptmanager.h \
    ../data/scriptmetadata.h \
    ../data/playbackoptions.h \
    ../service/auditlog.h \
    ../service/diagnostics.h \
    ../service/playbacktiming.h \
    ../service/playbacksafety.h \
    ../service/inputfilters.h \
    ../service/taskscheduler.h \
    ../service/headlessrunner.h \
    ../service/coreservice.h \
    testpaths.h

FORMS += ../mainwindow.ui

RESOURCES += ../resources/app.qrc
