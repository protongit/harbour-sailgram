TARGET = harbour-sailgram

# Version comes from the VERSION file (kept in sync with the RPM spec).
APP_VERSION = $$system(cat $$PWD/VERSION 2>/dev/null)
isEmpty(APP_VERSION): APP_VERSION = 0.0.0
DEFINES += APP_VERSION=\\\"$$APP_VERSION\\\"

CONFIG += sailfishapp
CONFIG += c++11 link_pkgconfig
QT += quick network dbus multimedia

PKGCONFIG += sailfishapp

# TDLib: built for the target and installed into its /usr/lib64 + /usr/include
# (see scripts/build-tdlib.sh). The shared library is bundled with the app.
# rlottie: Lottie renderer for animated TGS stickers (also bundled).
LIBS += -ltdjson -lrlottie -lz
INCLUDEPATH += /usr/include/rlottie

SOURCES += \
    src/main.cpp \
    src/tdjsonclient.cpp \
    src/dbustdjsonclient.cpp \
    src/telegramclient.cpp \
    src/chatlistmodel.cpp \
    src/messagelistmodel.cpp \
    src/userlistmodel.cpp \
    src/qrimageprovider.cpp \
    src/qrcodegen.cpp \
    src/voicerecorder.cpp \
    src/lottieimageprovider.cpp

HEADERS += \
    src/tdjsonclient.h \
    src/dbustdjsonclient.h \
    src/telegramclient.h \
    src/chatlistmodel.h \
    src/messagelistmodel.h \
    src/userlistmodel.h \
    src/qrimageprovider.h \
    src/qrcodegen.hpp \
    src/voicerecorder.h \
    src/lottieimageprovider.h

DISTFILES += \
    qml/harbour-sailgram.qml \
    qml/pages/*.qml \
    qml/components/*.qml \
    qml/cover/CoverPage.qml \
    rpm/harbour-sailgram.spec \
    harbour-sailgram.desktop

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172 256x256

# Bundled QtContacts QML module (not shipped on all SFOS versions).
# Installed at the app data dir root, which is on the QML import path.
qtcontacts.files = qml-module/QtContacts
qtcontacts.path = /usr/share/$$TARGET
INSTALLS += qtcontacts