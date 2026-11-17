#include <QtQuick>
#include <QCommandLineParser>
#include <QStandardPaths>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QQmlComponent>
#include <QQmlError>
#include <QDBusConnection>
#include <QDBusConnectionInterface>

#include <sailfishapp.h>

#include "telegramclient.h"
#include "qrimageprovider.h"
#include "voicerecorder.h"
#include "lottieimageprovider.h"

// In local (no-daemon) mode the UI itself serves the share D-Bus interface
// so other apps can share content to Sailgram.
class LocalShareAdapter : public QObject
{
    Q_OBJECT
public:
    explicit LocalShareAdapter(TelegramClient *client, QObject *parent = nullptr)
        : QObject(parent), m_client(client) {}
public slots:
    void Share(const QVariantMap &config) { m_client->setPendingShare(config); }
    QVariantMap TakePendingShare() { return m_client->takePendingShareLocal(); }
    QString GetStatus() { return QStringLiteral("ui-local"); }
private:
    TelegramClient *m_client;
};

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
        if (qstrcmp(argv[i], "--qmlcheck") == 0) {
            // Compile every QML file without instantiating or showing anything.
            QScopedPointer<QGuiApplication> qapp(SailfishApp::application(argc, argv));
            qmlRegisterType<VoiceRecorder>("Sailgram.Audio", 1, 0, "VoiceRecorder");
            QQuickView view;
            view.engine()->addImportPath(SailfishApp::pathTo(QString()).toLocalFile());
            TelegramClient client;
            view.rootContext()->setContextProperty(QStringLiteral("tg"), &client);
            view.engine()->addImageProvider(QStringLiteral("qr"), new QrImageProvider);
            view.engine()->addImageProvider(QStringLiteral("lottie"), new LottieImageProvider);
            const QString qmlRoot = SailfishApp::pathTo(QStringLiteral("qml")).toLocalFile();
            QDirIterator it(qmlRoot, QStringList() << QStringLiteral("*.qml"),
                            QDir::Files, QDirIterator::Subdirectories);
            int total = 0, errors = 0;
            while (it.hasNext()) {
                const QString path = it.next();
                QQmlComponent comp(view.engine(), QUrl::fromLocalFile(path));
                ++total;
                if (comp.isError()) {
                    ++errors;
                    fprintf(stderr, "[qmlcheck] FAIL %s\n", qPrintable(path));
                    for (const QQmlError &e : comp.errors())
                        fprintf(stderr, "    %s\n", qPrintable(e.toString()));
                }
            }
            fprintf(stderr, "[qmlcheck] %d files, %d errors\n", total, errors);
            return errors ? 1 : 0;
        }
    }

    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    QScopedPointer<QQuickView> view(SailfishApp::createView());

    qmlRegisterType<VoiceRecorder>("Sailgram.Audio", 1, 0, "VoiceRecorder");

    TelegramClient client;
    view->rootContext()->setContextProperty(QStringLiteral("tg"), &client);
    view->engine()->addImageProvider(QStringLiteral("qr"), new QrImageProvider);
    view->engine()->addImageProvider(QStringLiteral("lottie"), new LottieImageProvider);

    static LocalShareAdapter *shareAdapter = nullptr;
    QObject::connect(&client, &TelegramClient::transportReady, [&client]() {
        if (client.proxyMode() || shareAdapter)
            return;
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.isConnected() || bus.interface()->isServiceRegistered(QStringLiteral("org.hensip.sailgram")))
            return;
        if (bus.registerService(QStringLiteral("org.hensip.sailgram"))) {
            shareAdapter = new LocalShareAdapter(&client);
            bus.registerObject(QStringLiteral("/org/hensip/sailgram"), shareAdapter,
                               QDBusConnection::ExportAllSlots);
            qDebug() << "Local share D-Bus service registered";
        }
    });

    view->setSource(SailfishApp::pathTo(QStringLiteral("qml/harbour-sailgram.qml")));
    view->show();

    return app->exec();
}

#include "main.moc"