QT += core gui widgets network

CONFIG += c++11
TEMPLATE = app
TARGET = GitManager
DESTDIR = ./Bin
DEFINES += QT_DEPRECATED_WARNINGS
INCLUDEPATH += src

INCLUDEPATH += ./GeneratedFiles \
    . \
    ./GeneratedFiles/Debug \

DEPENDPATH += .
MOC_DIR += ./GeneratedFiles/debug
OBJECTS_DIR += debug
RCC_DIR += ./GeneratedFiles



SOURCES += \
    main.cpp \
    src/barerepositorymanager.cpp \
    src/commitfilediffdialog.cpp \
    src/commitgraphdelegate.cpp \
    src/commitmodel.cpp \
    src/clonedialog.cpp \
    src/createrepositorydialog.cpp \
    src/deploymentsdialog.cpp \
    src/deploymentstore.cpp \
    src/deploymentwizard.cpp \
    src/diffdialog.cpp \
    src/filestatusmodel.cpp \
    src/gitcommandlogger.cpp \
    src/gitrepositorymanager.cpp \
    src/gitservermanager.cpp \
    src/gitservice.cpp \
    src/gitterminalwidget.cpp \
    src/mainwindow.cpp \
    src/networkinterfacemodel.cpp \
    src/platformutils.cpp \
    src/remoterepositorydialog.cpp \
    src/sshauthenticationdialog.cpp \
    src/sshenvironmentchecker.cpp \
    src/thememanager.cpp

HEADERS += \
    src/barerepositorymanager.h \
    src/commitfilediffdialog.h \
    src/commitgraphdelegate.h \
    src/commitmodel.h \
    src/clonedialog.h \
    src/createrepositorydialog.h \
    src/deploymentsdialog.h \
    src/deploymentstore.h \
    src/deploymentwizard.h \
    src/diffdialog.h \
    src/filestatusmodel.h \
    src/gitcommandlogger.h \
    src/gitrepositorymanager.h \
    src/gitservermanager.h \
    src/gitservice.h \
    src/gitterminalwidget.h \
    src/gittypes.h \
    src/mainwindow.h \
    src/networkinterfacemodel.h \
    src/platformutils.h \
    src/remoterepositorydialog.h \
    src/sshauthenticationdialog.h \
    src/sshenvironmentchecker.h \
    src/thememanager.h

RESOURCES += resources/resources.qrc

win32-msvc* {
    QMAKE_CXXFLAGS += /utf-8
}

win32-g++|unix {
    QMAKE_CXXFLAGS += -finput-charset=UTF-8
}
