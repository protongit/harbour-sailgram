#ifndef DBUSTDJSONCLIENT_H
#define DBUSTDJSONCLIENT_H

#include "tdjsonclient.h"

#include <QDBusInterface>
#include <QDBusServiceWatcher>

/**
 * TDLib JSON transport over D-Bus: the sailgramd daemon owns the real
 * TDLib instance; the UI forwards requests and receives updates/responses.
 * Falls back to nothing (isRunning() == false) if the daemon is unreachable;
 * TelegramClient then creates a local TdJsonClient instead.
 */
class DBusTdJsonClient : public TdJsonClient
{
    Q_OBJECT
public:
    explicit DBusTdJsonClient(QObject *parent = nullptr);
    ~DBusTdJsonClient() override;

    void startClient() override;
    void stopClient() override;
    void send(const QJsonObject &request) override;
    QJsonObject execute(const QJsonObject &request) override;

    bool daemonAvailable() const;

    void setOpenChat(qint64 chatId);
    void setUiActive(bool active);
    void switchAccount(int index);
    void reloadClient();
    void testNotification();
    QJsonObject snapshot();
    QString takePendingOpenChat();
    QVariantMap takePendingShare();

private slots:
    void onReceived(const QString &json);
    void onServiceUnregistered(const QString &service);

private:
    QDBusInterface *m_iface;
    QDBusServiceWatcher *m_watcher;
    bool m_available;
};

#endif // DBUSTDJSONCLIENT_H