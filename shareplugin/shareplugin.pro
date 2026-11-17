TEMPLATE = lib
TARGET = sailgramshareplugin

CONFIG += plugin c++11 link_pkgconfig
QT += core dbus
QT -= gui

INCLUDEPATH += include

# The transfer engine library ships on the device (no -devel needed: link
# directly against the versioned soname).
LIBS += -l:libnemotransferengine-qt5.so.2

SOURCES += sailgramshareplugin.cpp
HEADERS += sailgramshareplugin.h

target.path = /usr/lib64/nemo-transferengine/plugins/sharing
INSTALLS += target