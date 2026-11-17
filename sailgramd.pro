TARGET = sailgramd

# Version comes from the VERSION file (kept in sync with the RPM spec).
APP_VERSION = $$system(cat $$PWD/VERSION 2>/dev/null)
isEmpty(APP_VERSION): APP_VERSION = 0.0.0
DEFINES += APP_VERSION=\\\"$$APP_VERSION\\\"

CONFIG += c++11 link_pkgconfig
QT += core gui network dbus quick

LIBS += -ltdjson -lrlottie -lz
INCLUDEPATH += /usr/include/rlottie

# Find the bundled TDLib shipped by the app package.
QMAKE_RPATHDIR += /usr/share/harbour-sailgram/lib

SOURCES += \
    src/daemon.cpp \
    src/tdjsonclient.cpp \
    src/dbustdjsonclient.cpp \
    src/telegramclient.cpp \
    src/chatlistmodel.cpp \
    src/messagelistmodel.cpp \
    src/userlistmodel.cpp \
    src/lottieimageprovider.cpp

HEADERS += \
    src/tdjsonclient.h \
    src/dbustdjsonclient.h \
    src/telegramclient.h \
    src/chatlistmodel.h \
    src/messagelistmodel.h \
    src/userlistmodel.h \
    src/lottieimageprovider.h

target.path = /usr/bin
INSTALLS += target