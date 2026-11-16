#ifndef TDJSONCLIENT_H
#define TDJSONCLIENT_H

#include <QThread>
#include <QJsonObject>
#include <QMutex>
#include <QAtomicInt>

/**
 * Low-level wrapper around TDLib's C JSON interface (td_json_client).
 * A dedicated thread runs the receive loop; send() is thread-safe.
 * Responses (objects carrying @extra) and updates are emitted as signals
 * queued to the receiver's thread.
 *
 * Subclass DBusTdJsonClient implements the same interface over D-Bus,
 * forwarding to the sailgramd daemon which owns the TDLib instance.
 */
class TdJsonClient : public QThread
{
    Q_OBJECT
public:
    explicit TdJsonClient(QObject *parent = nullptr);
    ~TdJsonClient() override;

    virtual void startClient();
    virtual void stopClient();

    // Asynchronous request; response arrives via responseReceived with @extra.
    virtual void send(const QJsonObject &request);
    // Synchronous request (only for *Execute-able methods like getTextEntities).
    virtual QJsonObject execute(const QJsonObject &request);

    bool isRunning() const { return m_running.load(); }

signals:
    void responseReceived(const QJsonObject &response);
    void updateReceived(const QJsonObject &update);
    void clientClosed();

protected:
    void run() override;

    void *m_client;
    QAtomicInt m_running;
    QMutex m_sendMutex;
};

#endif // TDJSONCLIENT_H