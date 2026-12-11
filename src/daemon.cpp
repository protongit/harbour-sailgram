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
#include <QDataStream>
#include <QIODevice>
#include <QTimer>
#include <QHash>
#include <QDebug>
#include <functional>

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

static QString encodeRemoteAction(const QString &service, const QString &path,
                                  const QString &iface, const QString &method,
                                  const QVariantList &arguments)
{
    QString s = service + QLatin1Char(' ') + path + QLatin1Char(' ') + iface + QLatin1Char(' ') + method;
    for (const QVariant &arg : arguments) {
        QByteArray buffer;
        QDataStream stream(&buffer, QIODevice::WriteOnly);
        stream << arg;
        s += QLatin1Char(' ') + QString::fromLatin1(buffer.toBase64());
    }
    return s;
}

class TdDBusAdapter : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.hensip.sailgram.Td")
public:
    TdDBusAdapter(QObject *parent = nullptr)
        : QObject(parent), m_client(nullptr), m_uiOpenChat(0), m_uiActive(false), m_lastNotifId(0)
    {
        // Notification clicks -> bring the UI up.
        QDBusConnection::sessionBus().connect(QStringLiteral("org.freedesktop.Notifications"),
                                              QStringLiteral("/org/freedesktop/Notifications"),
                                              QStringLiteral("org.freedesktop.Notifications"),
                                              QStringLiteral("ActionInvoked"),
                                              this, SLOT(onActionInvoked(uint, QString)));
        QDBusConnection::sessionBus().connect(QStringLiteral("org.freedesktop.Notifications"),
                                              QStringLiteral("/org/freedesktop/Notifications"),
                                              QStringLiteral("org.freedesktop.Notifications"),
                                              QStringLiteral("NotificationClosed"),
                                              this, SLOT(onNotificationClosed(uint, uint)));
    }

    void setClient(TelegramClient *client)
    {
        m_client = client;
        connect(client, &TelegramClient::tdJsonReceived, this, [this](const QJsonObject &obj) {
            emit Received(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
        });
        connect(client, &TelegramClient::notificationRequested,
                this, &TdDBusAdapter::publishNotification);
        connect(client, &TelegramClient::incomingCall, this,
                [this, client](int callId, qint64 userId, bool isVideo) {
            Q_UNUSED(callId);
            publishNotification(0, "Llamada entrante",
                                (isVideo ? QStringLiteral("Videollamada de ") : QStringLiteral("Llamada de "))
                                + client->userDisplayName(userId));
        });
    }

    std::function<void(int)> switchHandler;
    std::function<void()> reloadHandler;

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
        if (!m_client)
            return QStringLiteral("switching");
        return QStringLiteral("running auth=%1 conn=%2 account=%3")
                .arg(m_client->authState(), m_client->connectionState())
                .arg(m_client->accountIndex());
    }

    void SetOpenChat(const QString &chatId)
    {
        m_uiOpenChat = chatId.toLongLong();
    }

    void SetUiActive(bool active)
    {
        m_uiActive = active;
    }

    void SwitchAccount(int index)
    {
        m_uiOpenChat = 0;
        if (switchHandler)
            switchHandler(index);
    }

    void TestNotification()
    {
        qint64 chatId = 0;
        if (m_client && m_client->chatList()->rowCount() > 0)
            chatId = m_client->chatList()->chatIdAt(0);
        publishNotification(chatId, QStringLiteral("Sailgram"),
                            QStringLiteral("Las notificaciones del sistema funcionan correctamente."));
    }

    void ReloadClient()
    {
        if (reloadHandler)
            reloadHandler();
    }

    void OpenChat(const QString &chatId)
    {
        m_pendingOpenChat = chatId;
        launchUi(chatId.toLongLong());
    }

    // Test/QA hook: leave a chat pending for the UI without launching the
    // installed app (OpenChat launches it through invoker).
    void OpenChatOnly(const QString &chatId)
    {
        m_pendingOpenChat = chatId;
    }

    QString TakePendingOpenChat()
    {
        const QString chatId = m_pendingOpenChat;
        m_pendingOpenChat.clear();
        return chatId;
    }

    void MarkChatRead(const QString &chatId)
    {
        if (m_client)
            m_client->markChatAsRead(chatId.toLongLong());
    }

    QString GetSnapshot()
    {
        if (!m_client)
            return QStringLiteral("{}");
        return QString::fromUtf8(QJsonDocument(m_client->snapshotJson()).toJson(QJsonDocument::Compact));
    }

    void Share(const QVariantMap &config)
    {
        if (m_client)
            m_client->setPendingShare(config);
        launchUi(0);
    }

    QVariantMap TakePendingShare()
    {
        if (m_client)
            return m_client->takePendingShareLocal();
        return QVariantMap();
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
        const qint64 chatId = m_notifChats.value(id, 0);
        if (action == QLatin1String("mark_read")) {
            if (chatId != 0 && m_client)
                m_client->markChatAsRead(chatId);
            return;
        }
        if (action == QLatin1String("default") || action.isEmpty()
                || action == QLatin1String("reply")) {
            if (chatId != 0)
                m_pendingOpenChat = QString::number(chatId);
            launchUi(chatId);
        }
    }

    void onNotificationClosed(uint id, uint reason)
    {
        Q_UNUSED(reason);
        m_notifChats.remove(id);
    }

private:
    void launchUi(qint64 chatId)
    {
        QStringList args;
        args << QStringLiteral("--single-instance")
             << QStringLiteral("--type=silica-qt5")
             << QStringLiteral("/usr/bin/harbour-sailgram");
        if (chatId != 0) {
            args << QStringLiteral("--openchat") << QString::number(chatId);
        }
        QProcess::startDetached(QStringLiteral("/usr/bin/invoker"), args);
    }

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
        hints.insert(QStringLiteral("x-nemo-owner"), QStringLiteral("harbour-sailgram"));
        hints.insert(QStringLiteral("x-nemo-preview-summary"), title);
        hints.insert(QStringLiteral("x-nemo-preview-body"), text);
        hints.insert(QStringLiteral("x-nemo-item-count"), int(1));
        hints.insert(QStringLiteral("x-nemo-feedback"), QStringLiteral("chat"));
        hints.insert(QStringLiteral("urgency"), int(1)); // normal
        const QString avatar = m_client ? m_client->chatAvatarPath(chatId) : QString();
        if (!avatar.isEmpty())
            hints.insert(QStringLiteral("image-path"), QStringLiteral("file://") + avatar);
        QStringList actions;
        actions << QStringLiteral("default") << QStringLiteral("Abrir")
                << QStringLiteral("reply") << QStringLiteral("Responder")
                << QStringLiteral("mark_read") << QStringLiteral("Marcar leído");

        const QString chatIdStr = QString::number(chatId);
        const QString service = QStringLiteral("org.hensip.sailgram");
        const QString path = QStringLiteral("/org/hensip/sailgram");
        const QString iface = QStringLiteral("org.hensip.sailgram.Td");
        hints.insert(QStringLiteral("x-nemo-remote-action-default"),
                     encodeRemoteAction(service, path, iface, QStringLiteral("OpenChat"), QVariantList() << chatIdStr));
        hints.insert(QStringLiteral("x-nemo-remote-action-reply"),
                     encodeRemoteAction(service, path, iface, QStringLiteral("OpenChat"), QVariantList() << chatIdStr));
        hints.insert(QStringLiteral("x-nemo-remote-action-icon-reply"), QStringLiteral("icon-m-message-reply"));
        hints.insert(QStringLiteral("x-nemo-remote-action-mark_read"),
                     encodeRemoteAction(service, path, iface, QStringLiteral("MarkChatRead"), QVariantList() << chatIdStr));
        hints.insert(QStringLiteral("x-nemo-remote-action-icon-mark_read"), QStringLiteral("icon-m-accept"));

        QList<QVariant> args;
        args << QStringLiteral("Sailgram")          // app_name
             << uint(0)                              // replaces_id
             << QStringLiteral("/usr/share/icons/hicolor/86x86/apps/harbour-sailgram.png")
             << title                                // summary
             << text                                 // body
             << actions                              // actions (single QStringList!)
             << hints                                // hints
             << int(0);                              // expire_timeout
        QDBusReply<uint> reply = notif.callWithArgumentList(QDBus::Block, QStringLiteral("Notify"), args);
        if (reply.isValid()) {
            m_lastNotifId = reply.value();
            if (chatId != 0) {
                if (m_notifChats.size() > 64)
                    m_notifChats.clear();
                m_notifChats.insert(reply.value(), chatId);
            }
        } else {
            qWarning() << "Notification failed:" << reply.error().message();
        }
    }

    TelegramClient *m_client;
    QString m_pendingOpenChat;
    qint64 m_uiOpenChat;
    bool m_uiActive;
    uint m_lastNotifId;
    QHash<uint, qint64> m_notifChats;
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

    TelegramClient *client = new TelegramClient();
    client->setDaemonMode(true);

    TdDBusAdapter adapter;
    adapter.setClient(client);
    adapter.switchHandler = [&adapter, &client](int index) {
        qInfo() << "sailgramd: switching to account" << index;
        if (client) {
            client->deleteLater();
            client = nullptr;
        }
        TelegramClient *fresh = new TelegramClient();
        fresh->setDaemonMode(true);
        fresh->setAccountIndex(index);
        client = fresh;
        adapter.setClient(fresh);
        QTimer::singleShot(0, [fresh]() { fresh->start(); });
    };
    adapter.reloadHandler = [&adapter, &client]() {
        qInfo() << "sailgramd: reloading client (API credentials changed)";
        const int index = client ? client->accountIndex() : 0;
        if (client) {
            client->deleteLater();
            client = nullptr;
        }
        TelegramClient *fresh = new TelegramClient();
        fresh->setDaemonMode(true);
        fresh->setAccountIndex(index);
        client = fresh;
        adapter.setClient(fresh);
        QTimer::singleShot(0, [fresh]() { fresh->start(); });
    };
    bus.registerObject(QStringLiteral("/org/hensip/sailgram"), &adapter,
                       QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals);

    QTimer::singleShot(0, [client]() { client->start(); });

    qInfo() << "sailgramd started";
    return app.exec();
}

#include "daemon.moc"