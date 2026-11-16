#include <QtQuick>
#include <QCommandLineParser>

#include <sailfishapp.h>

#include "telegramclient.h"
#include "qrimageprovider.h"

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("org.hensip"));
    QCoreApplication::setApplicationName(QStringLiteral("harbour-sailgram"));

    // Headless end-to-end self test against the Telegram test datacenter.
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--selftest") == 0) {
            QCoreApplication app(argc, argv);
            TelegramClient client;
            return client.runSelfTest();
        }
    }

    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    QScopedPointer<QQuickView> view(SailfishApp::createView());

    TelegramClient client;
    view->rootContext()->setContextProperty(QStringLiteral("tg"), &client);
    view->engine()->addImageProvider(QStringLiteral("qr"), new QrImageProvider);

    view->setSource(SailfishApp::pathTo(QStringLiteral("qml/harbour-sailgram.qml")));
    view->show();

    return app->exec();
}