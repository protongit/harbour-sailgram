TARGET = harbour-sailgram

CONFIG += sailfishapp
CONFIG += c++17 link_pkgconfig
QT += quick network

PKGCONFIG += sailfishapp

# TDLib (bundled shared library, C JSON interface)
INCLUDEPATH += $$PWD/tdlib/include
LIBS += -L$$PWD/tdlib/lib -ltdjson

SOURCES += \
    src/main.cpp \
    src/tdjsonclient.cpp \
    src/telegramclient.cpp \
    src/chatlistmodel.cpp \
    src/messagelistmodel.cpp \
    src/userlistmodel.cpp

HEADERS += \
    src/tdjsonclient.h \
    src/telegramclient.h \
    src/chatlistmodel.h \
    src/messagelistmodel.h \
    src/userlistmodel.h

DISTFILES += \
    qml/harbour-sailgram.qml \
    qml/pages/*.qml \
    qml/components/*.qml \
    qml/cover/CoverPage.qml \
    rpm/harbour-sailgram.spec \
    harbour-sailgram.desktop

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172 256x256

# Bundle libtdjson with the app (private lib dir, correct RPATH via sailfishapp)
tdlib.files = tdlib/lib/libtdjson.so*
tdlib.path = /usr/share/$$TARGET/lib
INSTALLS += tdlib