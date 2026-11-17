TARGET = sailgramd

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