#include "dbustdjsonclient.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QJsonDocument>
#include <QDebug>

static const char *kService = "org.hensip.sailgram";
static const char *kPath = "/org/hensip/sailgram";
static const char *kInterface = "org.hensip.sailgram.Td";

DBusTdJsonClient::DBusTdJsonClient(QObject *parent)
    : TdJsonClient(parent), m_iface(nullptr), m_watcher(nullptr), m_available(false)
{
}

DBusTdJsonClient::~DBusTdJsonClient()
{
    stopClient();
}

bool DBusTdJsonClient::daemonAvailable() const
{
    return m_available;
}

void DBusTdJsonClient::startClient()
{
    if (m_running.load())
        return;

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qWarning() << "DBusTdJsonClient: no session bus";
        return;
    }

    // Check registration without activating; if absent, try to activate via
    // a GetStatus call (D-Bus service activation starts the systemd unit).
    if (!bus.interface()->isServiceRegistered(QLatin1String(kService))) {
        QDBusInterface probe(QLatin1String(kService), QLatin1String(kPath),
                             QLatin1String(kInterface), bus);
        QDBusReply<QString> reply = probe.call(QStringLiteral("GetStatus"));
        if (!reply.isValid()) {
            qWarning() << "DBusTdJsonClient: daemon not reachable:" << reply.error().message();
            return;
        }
    }

    m_iface = new QDBusInterface(QLatin1String(kService), QLatin1String(kPath),
                                 QLatin1String(kInterface), bus, this);
    if (!m_iface->isValid()) {
        qWarning() << "DBusTdJsonClient: invalid interface";
        delete m_iface;
        m_iface = nullptr;
        return;
    }

    bus.connect(QLatin1String(kService), QLatin1String(kPath), QLatin1String(kInterface),
                QStringLiteral("Received"), this, SLOT(onReceived(QString)));

    m_watcher = new QDBusServiceWatcher(QLatin1String(kService), bus,
                                        QDBusServiceWatcher::WatchForUnregistration, this);
    connect(m_watcher, &QDBusServiceWatcher::serviceUnregistered,
            this, &DBusTdJsonClient::onServiceUnregistered);

    m_available = true;
    m_running.store(1);
    qDebug() << "DBusTdJsonClient: connected to sailgramd";
}

void DBusTdJsonClient::stopClient()
{
    if (!m_running.load())
        return;
    m_running.store(0);
    m_available = false;
    if (m_iface) {
        QDBusConnection::sessionBus().disconnect(QLatin1String(kService), QLatin1String(kPath),
                                                 QLatin1String(kInterface), QStringLiteral("Received"),
                                                 this, SLOT(onReceived(QString)));
        delete m_iface;
        m_iface = nullptr;
    }
    emit clientClosed();
}

void DBusTdJsonClient::send(const QJsonObject &request)
{
    if (!m_iface)
        return;
    const QString json = QString::fromUtf8(QJsonDocument(request).toJson(QJsonDocument::Compact));
    m_iface->asyncCall(QStringLiteral("Send"), json);
}

QJsonObject DBusTdJsonClient::execute(const QJsonObject &request)
{
    if (!m_iface)
        return QJsonObject();
    const QString json = QString::fromUtf8(QJsonDocument(request).toJson(QJsonDocument::Compact));
    QDBusReply<QString> reply = m_iface->call(QStringLiteral("Execute"), json);
    if (!reply.isValid())
        return QJsonObject();
    return QJsonDocument::fromJson(reply.value().toUtf8()).object();
}

void DBusTdJsonClient::onReceived(const QString &json)
{
    const QJsonObject obj = QJsonDocument::fromJson(json.toUtf8()).object();
    if (obj.isEmpty())
        return;
    if (obj.contains(QStringLiteral("@extra")))
        emit responseReceived(obj);
    else
        emit updateReceived(obj);
}

void DBusTdJsonClient::onServiceUnregistered(const QString &service)
{
    Q_UNUSED(service);
    qWarning() << "DBusTdJsonClient: daemon disappeared";
    m_available = false;
    m_running.store(0);
    emit clientClosed();
}

void DBusTdJsonClient::setOpenChat(qint64 chatId)
{
    if (m_iface)
        m_iface->asyncCall(QStringLiteral("SetOpenChat"), QString::number(chatId));
}

void DBusTdJsonClient::setUiActive(bool active)
{
    if (m_iface)
        m_iface->asyncCall(QStringLiteral("SetUiActive"), active);
}

void DBusTdJsonClient::switchAccount(int index)
{
    if (m_iface)
        m_iface->asyncCall(QStringLiteral("SwitchAccount"), index);
}

QString DBusTdJsonClient::takePendingOpenChat()
{
    if (!m_iface)
        return QString();
    QDBusReply<QString> reply = m_iface->call(QStringLiteral("TakePendingOpenChat"));
    return reply.isValid() ? reply.value() : QString();
}

QJsonObject DBusTdJsonClient::snapshot()
{
    if (!m_iface)
        return QJsonObject();
    QDBusReply<QString> reply = m_iface->call(QStringLiteral("GetSnapshot"));
    if (!reply.isValid()) {
        qWarning() << "GetSnapshot failed:" << reply.error().message();
        return QJsonObject();
    }
    return QJsonDocument::fromJson(reply.value().toUtf8()).object();
}

void DBusTdJsonClient::testNotification()
{
    if (m_iface)
        m_iface->asyncCall(QStringLiteral("TestNotification"));
}

void DBusTdJsonClient::reloadClient()
{
    if (m_iface)
        m_iface->asyncCall(QStringLiteral("ReloadClient"));
}

QVariantMap DBusTdJsonClient::takePendingShare()
{
    if (!m_iface)
        return QVariantMap();
    QDBusReply<QVariantMap> reply = m_iface->call(QStringLiteral("TakePendingShare"));
    if (reply.isValid())
        return reply.value();
    return QVariantMap();
}