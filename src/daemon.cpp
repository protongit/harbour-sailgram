// sailgramd — background daemon for Sailgram.
// Owns the TDLib instance so Telegram keeps running (and notifying) while
// the UI is closed. Serves the UI over D-Bus (org.hensip.sailgram).

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QProcess>
#include <QTimer>
#include <QDebug>

#include "telegramclient.h"

static void daemonLogHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    Q_UNUSED(context);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    QFile f(dir + QStringLiteral("/sailgramd.log"));
    if (f.size() > 512 * 1024)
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

class TdDBusAdapter : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.hensip.sailgram.Td")
public:
    TdDBusAdapter(TelegramClient *client, QObject *parent = nullptr)
        : QObject(parent), m_client(client), m_uiOpenChat(0), m_uiActive(false), m_lastNotifId(0)
    {
        connect(client, &TelegramClient::tdJsonReceived, this, [this](const QJsonObject &obj) {
            emit Received(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
        });
        connect(client, &TelegramClient::notificationRequested,
                this, &TdDBusAdapter::publishNotification);

        // Notification clicks -> bring the UI up.
        QDBusConnection::sessionBus().connect(QStringLiteral("org.freedesktop.Notifications"),
                                              QStringLiteral("/org/freedesktop/Notifications"),
                                              QStringLiteral("org.freedesktop.Notifications"),
                                              QStringLiteral("ActionInvoked"),
                                              this, SLOT(onActionInvoked(uint, QString)));
    }

public slots:
    void Send(const QString &json)
    {
        const QJsonObject obj = QJsonDocument::fromJson(json.toUtf8()).object();
        if (!obj.isEmpty())
            m_client->sendRawJson(obj);
    }

    QString Execute(const QString &json)
    {
        const QJsonObject obj = QJsonDocument::fromJson(json.toUtf8()).object();
        const QJsonObject result = m_client->executeRawJson(obj);
        return QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact));
    }

    QString GetStatus()
    {
        return QStringLiteral("running auth=%1 conn=%2")
                .arg(m_client->authState(), m_client->connectionState());
    }

    void SetOpenChat(const QString &chatId)
    {
        m_uiOpenChat = chatId.toLongLong();
    }

    void SetUiActive(bool active)
    {
        m_uiActive = active;
    }

    void Quit()
    {
        qApp->quit();
    }

signals:
    void Received(const QString &json);

private slots:
    void onActionInvoked(uint id, const QString &action)
    {
        if (id == m_lastNotifId && (action == QLatin1String("default") || action.isEmpty())) {
            QProcess::startDetached(QStringLiteral("/usr/bin/invoker"),
                                    QStringList() << QStringLiteral("--single-instance")
                                                  << QStringLiteral("--type=silica-qt5")
                                                  << QStringLiteral("/usr/bin/harbour-sailgram"));
        }
    }

private:
    void publishNotification(qint64 chatId, const QString &title, const QString &text)
    {
        if (m_uiActive && chatId == m_uiOpenChat)
            return; // user is already looking at this chat

        QDBusInterface notif(QStringLiteral("org.freedesktop.Notifications"),
                             QStringLiteral("/org/freedesktop/Notifications"),
                             QStringLiteral("org.freedesktop.Notifications"),
                             QDBusConnection::sessionBus());
        QVariantMap hints;
        hints.insert(QStringLiteral("category"), QStringLiteral("x-nemo.messaging.im"));
        hints.insert(QStringLiteral("x-nemo-preview-summary"), title);
        hints.insert(QStringLiteral("x-nemo-preview-body"), text);
        hints.insert(QStringLiteral("x-nemo-feedback"), QStringLiteral("chat"));
        QList<QVariant> args;
        args << QStringLiteral("Sailgram")          // app_name
             << uint(0)                              // replaces_id
             << QStringLiteral("harbour-sailgram")   // app_icon
             << title                                // summary
             << text                                 // body
             << QStringList()                        // actions
             << hints                                // hints
             << int(0);                              // expire_timeout
        QDBusReply<uint> reply = notif.callWithArgumentList(QDBus::Block, QStringLiteral("Notify"), args);
        if (reply.isValid())
            m_lastNotifId = reply.value();
        else
            qWarning() << "Notification failed:" << reply.error().message();
    }

    TelegramClient *m_client;
    qint64 m_uiOpenChat;
    bool m_uiActive;
    uint m_lastNotifId;
};

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("org.hensip"));
    QCoreApplication::setApplicationName(QStringLiteral("harbour-sailgram"));
    qInstallMessageHandler(daemonLogHandler);

    QCoreApplication app(argc, argv);

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qCritical() << "sailgramd: no session bus";
        return 1;
    }
    if (!bus.registerService(QStringLiteral("org.hensip.sailgram"))) {
        qCritical() << "sailgramd: D-Bus name already taken";
        return 1;
    }

    TelegramClient client;
    client.setDaemonMode(true);

    TdDBusAdapter adapter(&client);
    bus.registerObject(QStringLiteral("/org/hensip/sailgram"), &adapter,
                       QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals);

    QTimer::singleShot(0, [&client]() { client.start(); });

    qInfo() << "sailgramd started";
    return app.exec();
}

#include "daemon.moc"