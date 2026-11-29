TEMPLATE = lib
TARGET = MVUtilAI
CONFIG += c++17
DEFINES += QT_DEPRECATED_WARNINGS
DEFINES += MVUTILAI_LIBRARY
# MVUtilGlobal.hpp uses MVUTIL_LIBRARY to decide export vs import.
# Define it here so MVUtilAI exports symbols (same macro name as MVUtil, different DLL).
DEFINES += MVUTIL_LIBRARY

win32:msvc {
    QMAKE_CXXFLAGS += /bigobj /utf-8
    QMAKE_CXXFLAGS += -wd4828 -wd4100 -wd4267
}

include(../MVCommon.pri)
contains(DEFINES,CUSTOM_USER){
}else{
    QMAKE_TARGET_PRODUCT = "MVUtil"
    QMAKE_TARGET_COMPANY = "Suzhou YunJue"
    QMAKE_TARGET_DESCRIPTION = "MVisionFlow Util AI Common Utility Library"
}
QMAKE_TARGET_COPYRIGHT = "Copyright(C) 2026"
CONFIG += unversioned_libname
CONFIG += skip_target_version_ext
# MVUtilAI's own headers (forward-declared ICustomResourceManager, export macros)
INCLUDEPATH += $$PWD
# Original MVUtil headers (for Config.hpp, SvgLoader.hpp, etc.)
INCLUDEPATH += $$PWD/../MVUtil
# QWKWidgets headers needed by mdialog, mwindow, mrundialog, mopengldialog
INCLUDEPATH += $$clean_path($$PWD/../include)

# Dependencies (Qt only – no MVision, no Measure2D, no MVParamData)
QT += core gui widgets svg xml
LIBS += -L$${DESTDIR} -lQWKWidgets -lQWKCore

HEADERS += \
    $$PWD/MVUtilAIGlobal.hpp \
    $$PWD/ICustomResourceManager.hpp \
    $$PWD/inputtextdialog.h \
    $$PWD/../MVUtil/Config.hpp \
    $$PWD/../MVUtil/SvgLoader.hpp \
    $$PWD/../MVUtil/SmilSvgAnim.hpp \
    $$PWD/../MVUtil/MVMessageBox.h \
    $$PWD/../MVUtil/closebutton.h \
    $$PWD/../MVUtil/shadowwidget.h \
    $$PWD/../MVUtil/switchbox.h \
    $$PWD/../MVUtil/Util.hpp \
    $$PWD/../MVUtil/logger.h \
    $$PWD/../MVUtil/mdialog.h \
    $$PWD/../MVUtil/mwindow.h \
    $$PWD/../MVUtil/mrundialog.h \
    $$PWD/../MVUtil/mopengldialog.h

SOURCES += \
    $$PWD/ICustomResourceManager.cpp \
    $$PWD/inputtextdialog.cpp \
    $$PWD/../MVUtil/Config.cpp \
    $$PWD/../MVUtil/SvgLoader.cpp \
    $$PWD/../MVUtil/SmilSvgAnim.cpp \
    $$PWD/../MVUtil/MVMessageBox.cpp \
    $$PWD/../MVUtil/closebutton.cpp \
    $$PWD/../MVUtil/shadowwidget.cpp \
    $$PWD/../MVUtil/switchbox.cpp \
    $$PWD/../MVUtil/Util.cpp \
    $$PWD/../MVUtil/logger.cpp \
    $$PWD/../MVUtil/mdialog.cpp \
    $$PWD/../MVUtil/mwindow.cpp \
    $$PWD/../MVUtil/mrundialog.cpp \
    $$PWD/../MVUtil/mopengldialog.cpp

FORMS += \
    $$PWD/inputtextdialog.ui

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

# Cross/uic fix: this project also compiles MVUtil UI sources (mdialog,
# mwindow, mrundialog, mopengldialog) which #include "ui_titlebar.h".
# Generate it here as well so shadow builds resolve it.
FORMS += $$PWD/../MVUtil/titlebar.ui
