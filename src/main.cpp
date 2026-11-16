#include <QtQuick>
#include <QCommandLineParser>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QDateTime>

#include <sailfishapp.h>

#include "telegramclient.h"
#include "qrimageprovider.h"

// Append Qt log messages to AppDataLocation/app.log (the only reliable log
// location for sailjailed apps) and mirror them to stderr.
static void logHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    Q_UNUSED(context);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    const QString path = dir + QStringLiteral("/app.log");
    QFile f(path);
    if (f.size() > 256 * 1024)
        f.resize(0);
    if (f.open(QIODevice::WriteOnly | QIODevice::Append)) {
        QTextStream ts(&f);
        ts << QDateTime::currentDateTime().toString(Qt::ISODate) << ' '
           << (type == QtWarningMsg ? QStringLiteral("[W] ")
               : type == QtCriticalMsg || type == QtFatalMsg ? QStringLiteral("[E] ")
               : QStringLiteral("[I] "))
           << msg << '\n';
    }
    fprintf(stderr, "%s\n", qPrintable(msg));
}

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("org.hensip"));
    QCoreApplication::setApplicationName(QStringLiteral("harbour-sailgram"));
    qInstallMessageHandler(logHandler);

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