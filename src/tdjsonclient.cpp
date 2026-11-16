#include "tdjsonclient.h"

#include <QJsonDocument>
#include <QDebug>

#include <td/telegram/td_json_client.h>

static void tdLogCallback(int verbosityLevel, const char *message)
{
    if (verbosityLevel <= 1)
        qWarning("[TDLib] %s", message);
    else
        qDebug("[TDLib] %s", message);
}

TdJsonClient::TdJsonClient(QObject *parent)
    : QThread(parent), m_client(nullptr)
{
    m_running.store(0);
}

TdJsonClient::~TdJsonClient()
{
    stopClient();
}

void TdJsonClient::startClient()
{
    if (m_running.load())
        return;
    td_set_log_message_callback(2, tdLogCallback);
    m_client = td_json_client_create();
    m_running.store(1);
    start();
}

void TdJsonClient::stopClient()
{
    if (!m_running.load())
        return;
    m_running.store(0);
    // Wake the receive loop with a cheap synchronous request.
    if (m_client) {
        QJsonObject req;
        req.insert(QStringLiteral("@type"), QStringLiteral("getOption"));
        req.insert(QStringLiteral("name"), QStringLiteral("version"));
        execute(req);
    }
    wait(5000);
    if (m_client) {
        td_json_client_destroy(m_client);
        m_client = nullptr;
    }
}

void TdJsonClient::send(const QJsonObject &request)
{
    if (!m_client)
        return;
    const QByteArray data = QJsonDocument(request).toJson(QJsonDocument::Compact);
    QMutexLocker lock(&m_sendMutex);
    td_json_client_send(m_client, data.constData());
}

QJsonObject TdJsonClient::execute(const QJsonObject &request)
{
    if (!m_client)
        return QJsonObject();
    const QByteArray data = QJsonDocument(request).toJson(QJsonDocument::Compact);
    const char *result = td_json_client_execute(m_client, data.constData());
    if (!result)
        return QJsonObject();
    return QJsonDocument::fromJson(QByteArray(result)).object();
}

void TdJsonClient::run()
{
    while (m_running.load()) {
        const char *result = td_json_client_receive(m_client, 1.0);
        if (!result)
            continue;
        const QJsonObject obj = QJsonDocument::fromJson(QByteArray(result)).object();
        if (obj.isEmpty())
            continue;
        if (obj.contains(QStringLiteral("@extra")))
            emit responseReceived(obj);
        else
            emit updateReceived(obj);
    }
    emit clientClosed();
}