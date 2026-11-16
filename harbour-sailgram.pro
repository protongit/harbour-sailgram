TARGET = harbour-sailgram

CONFIG += sailfishapp
CONFIG += c++11 link_pkgconfig
QT += quick network dbus

PKGCONFIG += sailfishapp

# TDLib: built for the target and installed into its /usr/lib64 + /usr/include
# (see scripts/build-tdlib.sh). The shared library is bundled with the app.
LIBS += -ltdjson

SOURCES += \
    src/main.cpp \
    src/tdjsonclient.cpp \
    src/dbustdjsonclient.cpp \
    src/telegramclient.cpp \
    src/chatlistmodel.cpp \
    src/messagelistmodel.cpp \
    src/userlistmodel.cpp \
    src/qrimageprovider.cpp \
    src/qrcodegen.cpp

HEADERS += \
    src/tdjsonclient.h \
    src/dbustdjsonclient.h \
    src/telegramclient.h \
    src/chatlistmodel.h \
    src/messagelistmodel.h \
    src/userlistmodel.h \
    src/qrimageprovider.h \
    src/qrcodegen.hpp

DISTFILES += \
    qml/harbour-sailgram.qml \
    qml/pages/*.qml \
    qml/components/*.qml \
    qml/cover/CoverPage.qml \
    rpm/harbour-sailgram.spec \
    harbour-sailgram.desktop

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172 256x256