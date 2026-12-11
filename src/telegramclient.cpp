#include "telegramclient.h"
#include "lottieimageprovider.h"

#include <QImage>
#include <QImageReader>
#include <QPainter>
#include <QUrl>

#include <QCoreApplication>
#include <QGuiApplication>
#include <QClipboard>
#include <QStandardPaths>
#include <QSettings>
#include <QDir>
#include <QFile>
#include <QDateTime>
#include <QRegularExpression>
#include <QJsonDocument>
#include <QDebug>
#include <QTimer>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QSharedPointer>

#include <algorithm>

// Default API credentials. Telegram blocks the official mobile apps' published
// api_id (API_ID_PUBLISHED_FLOOD) for third-party clients, so we use the public
// Telegram Desktop ones as a fallback. Users should register their own at
// https://my.telegram.org and enter them in Settings → Credenciales API.
static const int kDefaultApiId = 2040;
static const char *kDefaultApiHash = "b18441a1ff607e10a989891a5462e627";

TelegramClient::TelegramClient(QObject *parent)
    : QObject(parent)
    , m_td(nullptr)
    , m_proxyMode(false)
    , m_daemonMode(false)
    , m_accountIndex(0)
    , m_nextExtra(1)
    , m_authCodeLength(5)
    , m_useTestDc(false)
    , m_started(false)
    , m_myId(0)
    , m_chatList(this)
    , m_archiveList(this)
    , m_messages(this)
    , m_contacts(this)
    , m_searchUsers(this)
    , m_searchChats(this)
    , m_searchMessages(this)
    , m_scheduledMessages(this)
    , m_folderFilter(0)
    , m_currentChatId(0)
    , m_loadingHistory(false)
    , m_historyFilling(false)
    , m_stickerSetsLoading(false)
    , m_stickerPreloaded(false)
    , m_hasMoreHistory(true)
    , m_replyToId(0)
    , m_liveLocationMessageId(0)
    , m_liveLocationPeriod(0)
    , m_currentTopicId(0)
    , m_pinnedMessageId(0)
    , m_firstUnreadMessageId(0)
    , m_autoFill(0)
    , m_photoSeq(0)
    , m_parametersSent(false)
    , m_keySent(false)
    , m_avatarRevision(0)
    , m_callId(0)
    , m_callUserId(0)
    , m_callIsVideo(false)
    , m_callIsOutgoing(false)
    , m_totalUnread(0)
    , m_totalUnreadMuted(0)
    , m_chatsLoaded(false)
    , m_archiveLoaded(false)
    , m_selfTest(false)
{
    // transport created in start()

    m_typingTimer.setSingleShot(true);
    m_typingTimer.setInterval(6000);
    connect(&m_typingTimer, &QTimer::timeout, this, [this]() {
        if (!m_typingText.isEmpty()) {
            m_typingText.clear();
            emit typingTextChanged();
        }
    });

    QSettings s(settingsPath(), QSettings::IniFormat);
    m_useTestDc = s.value(QStringLiteral("use_test_dc"), false).toBool();
}

TelegramClient::~TelegramClient()
{
    if (m_td) {
        disconnect(m_td, nullptr, this, nullptr);
        m_td->stopClient();
        delete m_td;
        m_td = nullptr;
    }
}

QString TelegramClient::settingsPath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/settings.ini");
}

QString TelegramClient::dataPath(const QString &subdir) const
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (m_selfTest)
        base += QStringLiteral("/selftest");
    if (m_accountIndex > 0)
        base += QStringLiteral("/account-%1").arg(m_accountIndex);
    const QString dir = base + QLatin1Char('/') + subdir;
    QDir().mkpath(dir);
    return dir;
}

void TelegramClient::setAccountIndex(int index)
{
    m_accountIndex = index;
}

QVariantList TelegramClient::accounts()
{
    QSettings s(settingsPath(), QSettings::IniFormat);
    QVariantList list;
    const int count = s.value(QStringLiteral("accounts/count"), 1).toInt();
    const int current = s.value(QStringLiteral("accounts/current"), 0).toInt();
    for (int i = 0; i < count; ++i) {
        QVariantMap e;
        e.insert(QStringLiteral("index"), i);
        e.insert(QStringLiteral("label"), s.value(QStringLiteral("accounts/label-%1").arg(i),
                                                  i == 0 ? QStringLiteral("Cuenta principal")
                                                         : QStringLiteral("Cuenta %1").arg(i + 1)).toString());
        e.insert(QStringLiteral("current"), i == current);
        list.append(e);
    }
    return list;
}

void TelegramClient::resetLocalState()
{
    m_chats.clear();
    m_users.clear();
    m_messages_cache.clear();
    m_files.clear();
    m_basicGroups.clear();
    m_supergroups.clear();
    m_fullInfoCache.clear();
    m_activeStories.clear();
    m_contactIds.clear();
    m_myId = 0;
    m_me = QJsonObject();
    m_myFullInfo = QJsonObject();
    m_currentChatId = 0;
    m_pinnedMessageId = 0;
    m_pinnedMessageText.clear();
    m_totalUnread = 0;
    m_totalUnreadMuted = 0;
    m_chatList.resetChats(QVector<qint64>());
    m_archiveList.resetChats(QVector<qint64>());
    m_messages.clear();
    m_scheduledMessages.clear();
    m_contacts.clear();
    clearSearch();
    clearBotKeyboard();
    emit meChanged();
    emit currentChatChanged();
    emit pinnedMessageChanged();
    emit unreadCountChanged();
    emit storiesChanged();
}

void TelegramClient::switchAccount(int index)
{
    QSettings s(settingsPath(), QSettings::IniFormat);
    int count = s.value(QStringLiteral("accounts/count"), 1).toInt();
    if (index >= count) {
        // Adding a new account.
        s.setValue(QStringLiteral("accounts/count"), index + 1);
        count = index + 1;
    }
    s.setValue(QStringLiteral("accounts/current"), index);
    s.sync();

    resetLocalState();

    if (m_proxyMode) {
        // Ask the daemon to recreate its TDLib client for this account.
        DBusTdJsonClient *dbus = static_cast<DBusTdJsonClient*>(m_td);
        dbus->switchAccount(index);
        m_authState.clear();
        emit authStateChanged();
        return;
    }

    // Local mode: recreate the transport with the new account directory.
    if (m_td) {
        disconnect(m_td, nullptr, this, nullptr);
        m_td->stopClient();
        m_td->deleteLater();
        m_td = nullptr;
    }
    m_accountIndex = index;
    m_started = false;
    m_authState.clear();
    start();
}

QString TelegramClient::encryptionKey()
{
    QSettings s(settingsPath(), QSettings::IniFormat);
    QString key = s.value(QStringLiteral("tdlib/encryption_key")).toString();
    if (key.isEmpty()) {
        QFile urandom(QStringLiteral("/dev/urandom"));
        QByteArray bytes(32, 0);
        if (urandom.open(QIODevice::ReadOnly)) {
            bytes = urandom.read(32);
            urandom.close();
        }
        key = QString::fromLatin1(bytes.toHex());
        s.setValue(QStringLiteral("tdlib/encryption_key"), key);
        s.sync();
    }
    return key;
}

void TelegramClient::setUseTestDc(bool v)
{
    if (m_useTestDc == v)
        return;
    m_useTestDc = v;
    QSettings s(settingsPath(), QSettings::IniFormat);
    s.setValue(QStringLiteral("use_test_dc"), v);
    emit useTestDcChanged();
}

// ---------------------------------------------------------------------------
// Request plumbing
// ---------------------------------------------------------------------------

QJsonObject TelegramClient::makeRequest(const QString &type) const
{
    QJsonObject req;
    req.insert(QStringLiteral("@type"), type);
    return req;
}

void TelegramClient::sendRequest(const QJsonObject &request, std::function<void(const QJsonObject &)> callback, bool silentError)
{
    QJsonObject req = request;
    // Forum topics: route sends/forwards to the open topic.
    if (m_currentTopicId != 0) {
        const QString t = req.value(QStringLiteral("@type")).toString();
        if (t == QLatin1String("sendMessage") || t == QLatin1String("sendMessageAlbum")
                || t == QLatin1String("forwardMessages")) {
            req.insert(QStringLiteral("topic_id"), QJsonObject{
                {QStringLiteral("@type"), QStringLiteral("messageTopicForum")},
                {QStringLiteral("forum_topic_id"), m_currentTopicId}});
        }
    }
    const quint64 extra = m_nextExtra++;
    req.insert(QStringLiteral("@extra"), QString::number(extra));
    if (callback)
        m_callbacks.insert(extra, callback);
    if (silentError)
        m_silentExtras.insert(extra);
    m_td->send(req);
}

void TelegramClient::onResponse(const QJsonObject &response)
{
    emit tdJsonReceived(response);
    const QString extraStr = response.value(QStringLiteral("@extra")).toString();
    const quint64 extra = extraStr.toULongLong();
    const QString type = response.value(QStringLiteral("@type")).toString();

    // The initial getAuthorizationState reply arrives as a response (with
    // @extra), not as an update. Without this, a UI attaching to an already
    // running daemon never learns the current auth state.
    if (type.startsWith(QLatin1String("authorizationState"))) {
        handleAuthState(response);
    }

    if (type == QLatin1String("error")) {
        const QString errorText = response.value(QStringLiteral("message")).toString();
        const bool silent = m_silentExtras.contains(extra);
        m_silentExtras.remove(extra);
        if (!silent)
            qWarning() << "TDLib error:" << errorText << "for request extra" << extra;
        if (!silent)
            setLastError(errorText);
    }

    if (m_callbacks.contains(extra)) {
        auto cb = m_callbacks.take(extra);
        cb(response);
    }
}

void TelegramClient::setLastError(const QString &error)
{
    m_lastError = error;
    emit lastErrorChanged();
}

void TelegramClient::clearError()
{
    if (!m_lastError.isEmpty()) {
        m_lastError.clear();
        emit lastErrorChanged();
    }
}

// ---------------------------------------------------------------------------
// Lifecycle & authorization
// ---------------------------------------------------------------------------

void TelegramClient::start()
{
    if (m_started)
        return;
    m_started = true;
    m_startedAtMs = QDateTime::currentMSecsSinceEpoch();

    // Transport selection: the sailgramd daemon owns TDLib when available
    // (notifications keep working with the UI closed). SAILGRAM_LOCAL=1 or
    // the headless self-test force an in-process instance.
    const bool forceLocal = m_selfTest || m_daemonMode || qgetenv("SAILGRAM_LOCAL") == "1";
    if (forceLocal && !m_selfTest) {
        QSettings s(settingsPath(), QSettings::IniFormat);
        m_accountIndex = s.value(QStringLiteral("accounts/current"), 0).toInt();
    }
    if (!forceLocal) {
        DBusTdJsonClient *dbus = new DBusTdJsonClient(this);
        dbus->startClient();
        if (dbus->isRunning()) {
            m_td = dbus;
            m_proxyMode = true;
        } else {
            delete dbus;
        }
    }
    if (!m_td) {
        ensureCredentialsFresh();
        TdJsonClient *local = new TdJsonClient(this);
        local->startClient();
        m_td = local;
        m_proxyMode = false;
    }
    connect(m_td, &TdJsonClient::responseReceived, this, &TelegramClient::onResponse);
    connect(m_td, &TdJsonClient::updateReceived, this, &TelegramClient::onUpdate);
    connect(m_td, &TdJsonClient::clientClosed, this, [this]() {
        // Daemon died: fall back to a local TDLib instance.
        if (m_proxyMode && m_started) {
            qWarning() << "Falling back to local TDLib";
            m_td->deleteLater();
            TdJsonClient *local = new TdJsonClient(this);
            local->startClient();
            m_td = local;
            m_proxyMode = false;
            connect(m_td, &TdJsonClient::responseReceived, this, &TelegramClient::onResponse);
            connect(m_td, &TdJsonClient::updateReceived, this, &TelegramClient::onUpdate);
            sendRequest(makeRequest(QStringLiteral("getAuthorizationState")));
            emit transportReady();
        }
    });
    // TDLib will send updateAuthorizationState(waitTdlibParameters).
    // Nudge it in case the update was emitted before connections were ready.
    sendRequest(makeRequest(QStringLiteral("getAuthorizationState")));
    emit transportReady();
}

void TelegramClient::setUiActive(bool active)
{
    if (m_proxyMode) {
        DBusTdJsonClient *dbus = static_cast<DBusTdJsonClient*>(m_td);
        dbus->setUiActive(active);
    }
}

void TelegramClient::sendRawJson(const QJsonObject &obj)
{
    if (m_td)
        m_td->send(obj);
}

QJsonObject TelegramClient::executeRawJson(const QJsonObject &obj)
{
    if (m_td)
        return m_td->execute(obj);
    return QJsonObject();
}

void TelegramClient::sendTdlibParameters()
{
    QSettings s(settingsPath(), QSettings::IniFormat);
    const int apiId = s.value(QStringLiteral("api_id"), kDefaultApiId).toInt();
    const QString apiHash = s.value(QStringLiteral("api_hash"), QString::fromLatin1(kDefaultApiHash)).toString();

    QJsonObject req = makeRequest(QStringLiteral("setTdlibParameters"));
    req.insert(QStringLiteral("use_test_dc"), m_useTestDc);
    req.insert(QStringLiteral("database_directory"), dataPath(QStringLiteral("tdlib-db")));
    req.insert(QStringLiteral("files_directory"), dataPath(QStringLiteral("tdlib-files")));
    const QByteArray keyBytes = QByteArray::fromHex(encryptionKey().toLatin1());
    req.insert(QStringLiteral("database_encryption_key"), QString::fromLatin1(keyBytes.toBase64()));
    req.insert(QStringLiteral("use_file_database"), true);
    req.insert(QStringLiteral("use_chat_info_database"), true);
    req.insert(QStringLiteral("use_message_database"), true);
    req.insert(QStringLiteral("use_secret_chats"), true);
    req.insert(QStringLiteral("api_id"), apiId);
    req.insert(QStringLiteral("api_hash"), apiHash);
    req.insert(QStringLiteral("system_language_code"), QStringLiteral("es"));
    req.insert(QStringLiteral("device_model"), QStringLiteral("Jolla Phone"));
    req.insert(QStringLiteral("system_version"), QStringLiteral("Sailfish OS 5"));
    req.insert(QStringLiteral("application_version"), version());
    sendRequest(req);
}

void TelegramClient::handleAuthState(const QJsonObject &state)
{
    const QString type = state.value(QStringLiteral("@type")).toString();
    QString newState;
    QString info;

    if (type == QLatin1String("authorizationStateWaitTdlibParameters")) {
        newState = QStringLiteral("waitParameters");
    } else if (type == QLatin1String("authorizationStateWaitEncryptionKey")) {
        newState = QStringLiteral("waitEncryptionKey");
    } else if (type == QLatin1String("authorizationStateWaitPhoneNumber")) {
        newState = QStringLiteral("waitPhoneNumber");
    } else if (type == QLatin1String("authorizationStateWaitEmailAddress")) {
        newState = QStringLiteral("waitEmailAddress");
    } else if (type == QLatin1String("authorizationStateWaitEmailCode")) {
        newState = QStringLiteral("waitEmailCode");
        info = state.value(QStringLiteral("email_address_pattern")).toString();
    } else if (type == QLatin1String("authorizationStateWaitCode")) {
        newState = QStringLiteral("waitCode");
        const QJsonObject codeInfo = state.value(QStringLiteral("code_info")).toObject();
        const QJsonObject codeType = codeInfo.value(QStringLiteral("type")).toObject();
        info = codeType.value(QStringLiteral("@type")).toString();
        const int len = codeType.value(QStringLiteral("length")).toInt();
        if (len > 0)
            m_authCodeLength = len;
    } else if (type == QLatin1String("authorizationStateWaitPassword")) {
        newState = QStringLiteral("waitPassword");
        info = state.value(QStringLiteral("password_hint")).toString();
    } else if (type == QLatin1String("authorizationStateWaitRegistration")) {
        newState = QStringLiteral("waitRegistration");
    } else if (type == QLatin1String("authorizationStateWaitOtherDeviceConfirmation")) {
        newState = QStringLiteral("waitOtherDevice");
        info = state.value(QStringLiteral("link")).toString();
    } else if (type == QLatin1String("authorizationStateReady")) {
        newState = QStringLiteral("ready");
    } else if (type == QLatin1String("authorizationStateLoggingOut")) {
        newState = QStringLiteral("loggingOut");
    } else if (type == QLatin1String("authorizationStateClosing")) {
        newState = QStringLiteral("closing");
    } else if (type == QLatin1String("authorizationStateClosed")) {
        newState = QStringLiteral("closed");
    }

    const bool stateChanged = !newState.isEmpty() && newState != m_authState;

    // Side effects only on real state transitions. The same state object may be
    // received twice (as an update and as the getAuthorizationState response).
    if (stateChanged) {
        m_authState = newState;
        m_authInfo = info;
        qInfo() << "authState:" << newState;
        emit authStateChanged();
        emit authInfoChanged();

        if (type == QLatin1String("authorizationStateWaitTdlibParameters")) {
            if (!m_proxyMode && !m_parametersSent) {
                m_parametersSent = true;
                sendTdlibParameters();
            }
        } else if (type == QLatin1String("authorizationStateWaitEncryptionKey")) {
            if (!m_proxyMode && !m_keySent) {
                m_keySent = true;
                QJsonObject req = makeRequest(QStringLiteral("checkDatabaseEncryptionKey"));
                const QByteArray keyBytes = QByteArray::fromHex(encryptionKey().toLatin1());
                req.insert(QStringLiteral("encryption_key"), QString::fromLatin1(keyBytes.toBase64()));
                sendRequest(req);
            }
        } else if (type == QLatin1String("authorizationStateWaitOtherDeviceConfirmation")) {
            emit qrLoginLink(info);
        } else if (type == QLatin1String("authorizationStateReady")) {
            if (!m_stickerPreloaded) {
                m_stickerPreloaded = true;
                // Warm the sticker picker cache in the background.
                QTimer::singleShot(2500, this, [this]() { stickerSets(); });
            }
            // Load own profile, chats and contacts.
            sendRequest(makeRequest(QStringLiteral("getMe")), [this](const QJsonObject &resp) {
                if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("user")) {
                    m_me = resp;
                    m_myId = resp.value(QStringLiteral("id")).toVariant().toLongLong();
                    processUser(resp);
                    emit meChanged();
                    QSettings s(settingsPath(), QSettings::IniFormat);
                    s.setValue(QStringLiteral("accounts/label-%1").arg(m_accountIndex), myName());
                    s.sync();
                    QJsonObject fullInfoReq = makeRequest(QStringLiteral("getUserFullInfo"));
                    fullInfoReq.insert(QStringLiteral("user_id"), m_myId);
                    sendRequest(fullInfoReq, [this](const QJsonObject &fi) {
                        if (fi.value(QStringLiteral("@type")).toString() == QLatin1String("userFullInfo")) {
                            m_myFullInfo = fi;
                            emit meChanged();
                        }
                    });
                }
            });
            if (m_proxyMode) {
                requestSnapshot();
            }
            if (!m_daemonMode) {
                loadMoreChats();
                loadContacts();
            } else {
                // Warm the daemon's cache so UI snapshots are complete.
                loadMoreChats();
            }
        } else if (type == QLatin1String("authorizationStateClosed")) {
            m_started = false;
            m_parametersSent = false;
            m_keySent = false;
            if (m_td) {
                disconnect(m_td, nullptr, this, nullptr);
                m_td->stopClient();
                m_td->deleteLater();
                m_td = nullptr;
            }
            if (m_daemonMode) {
                // Keep serving D-Bus clients with a fresh TDLib instance.
                TdJsonClient *local = new TdJsonClient(this);
                local->startClient();
                m_td = local;
                m_started = true;
                connect(m_td, &TdJsonClient::responseReceived, this, &TelegramClient::onResponse);
                connect(m_td, &TdJsonClient::updateReceived, this, &TelegramClient::onUpdate);
            }
            // Reset caches so a new login starts clean.
            m_chats.clear();
            m_users.clear();
            m_messages_cache.clear();
            m_files.clear();
            m_basicGroups.clear();
            m_supergroups.clear();
            m_fullInfoCache.clear();
            m_contactIds.clear();
            m_myId = 0;
            m_me = QJsonObject();
            m_myFullInfo = QJsonObject();
            m_currentChatId = 0;
            m_chatList.resetChats(QVector<qint64>());
            m_archiveList.resetChats(QVector<qint64>());
            m_messages.clear();
            m_contacts.clear();
            emit meChanged();
            emit currentChatChanged();
            emit unreadCountChanged();
        }
    } else if (!newState.isEmpty() && info != m_authInfo) {
        m_authInfo = info;
        emit authInfoChanged();
    }
}

void TelegramClient::submitPhone(const QString &phone)
{
    clearError();
    QJsonObject req = makeRequest(QStringLiteral("setAuthenticationPhoneNumber"));
    req.insert(QStringLiteral("phone_number"), phone);
    QJsonObject settings;
    settings.insert(QStringLiteral("allow_flash_call"), false);
    settings.insert(QStringLiteral("allow_missed_call"), false);
    settings.insert(QStringLiteral("is_current_phone_number"), true);
    req.insert(QStringLiteral("settings"), settings);
    sendRequest(req);
}

void TelegramClient::submitCode(const QString &code)
{
    clearError();
    QJsonObject req = makeRequest(QStringLiteral("checkAuthenticationCode"));
    req.insert(QStringLiteral("code"), code);
    sendRequest(req);
}

void TelegramClient::submitPassword(const QString &password)
{
    clearError();
    QJsonObject req = makeRequest(QStringLiteral("checkAuthenticationPassword"));
    req.insert(QStringLiteral("password"), password);
    sendRequest(req);
}

void TelegramClient::registerUser(const QString &firstName, const QString &lastName)
{
    clearError();
    QJsonObject req = makeRequest(QStringLiteral("registerUser"));
    req.insert(QStringLiteral("first_name"), firstName);
    req.insert(QStringLiteral("last_name"), lastName);
    sendRequest(req);
}

void TelegramClient::resendCode()
{
    QJsonObject req = makeRequest(QStringLiteral("resendAuthenticationCode"));
    req.insert(QStringLiteral("reason"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("resendCodeReasonUserRequest")}});
    sendRequest(req);
}

void TelegramClient::requestQrLogin()
{
    clearError();
    QJsonObject req = makeRequest(QStringLiteral("requestQrCodeAuthentication"));
    req.insert(QStringLiteral("other_user_ids"), QJsonArray());
    sendRequest(req);
}

void TelegramClient::cancelAuth()
{
    // Logging out resets the flow to the phone number step.
    logout();
}

void TelegramClient::logout()
{
    sendRequest(makeRequest(QStringLiteral("logOut")));
}

// ---------------------------------------------------------------------------
// Updates dispatcher
// ---------------------------------------------------------------------------

void TelegramClient::onUpdate(const QJsonObject &update)
{
    emit tdJsonReceived(update);
    const QString type = update.value(QStringLiteral("@type")).toString();
    handleUpdate(type, update);
}

void TelegramClient::handleUpdate(const QString &type, const QJsonObject &u)
{
    if (type == QLatin1String("updateAuthorizationState")) {
        handleAuthState(u.value(QStringLiteral("authorization_state")).toObject());
    } else if (type == QLatin1String("updateConnectionState")) {
        const QString st = u.value(QStringLiteral("state")).toObject().value(QStringLiteral("@type")).toString();
        QString s;
        if (st == QLatin1String("connectionStateWaitingForNetwork")) s = QStringLiteral("waiting");
        else if (st == QLatin1String("connectionStateConnectingToProxy")) s = QStringLiteral("connecting");
        else if (st == QLatin1String("connectionStateConnecting")) s = QStringLiteral("connecting");
        else if (st == QLatin1String("connectionStateUpdating")) s = QStringLiteral("updating");
        else if (st == QLatin1String("connectionStateReady")) s = QStringLiteral("ready");
        if (s != m_connectionState) {
            m_connectionState = s;
            qInfo() << "connectionState:" << s;
            emit connectionStateChanged();
        }
    } else if (type == QLatin1String("updateCall")) {
        const QJsonObject call = u.value(QStringLiteral("call")).toObject();
        const int callId = call.value(QStringLiteral("id")).toInt();
        const QJsonObject st = call.value(QStringLiteral("state")).toObject();
        const QString stType = st.value(QStringLiteral("@type")).toString();
        m_callId = callId;
        m_callUserId = call.value(QStringLiteral("user_id")).toVariant().toLongLong();
        m_callIsVideo = call.value(QStringLiteral("is_video")).toBool();
        m_callIsOutgoing = call.value(QStringLiteral("is_outgoing")).toBool();
        ensureUser(m_callUserId);
        if (stType == QLatin1String("callStatePending")) {
            const bool incoming = !st.value(QStringLiteral("is_created")).toBool()
                    && st.value(QStringLiteral("is_received")).toBool();
            m_callState = incoming ? QStringLiteral("incoming") : QStringLiteral("pending");
            if (incoming)
                emit incomingCall(callId, m_callUserId, m_callIsVideo);
        } else if (stType == QLatin1String("callStateExchangingKeys")) {
            m_callState = QStringLiteral("exchangingKeys");
        } else if (stType == QLatin1String("callStateReady")) {
            m_callState = QStringLiteral("ready");
            QStringList emojis;
            const QJsonArray arr = st.value(QStringLiteral("emojis")).toArray();
            for (const QJsonValue &v : arr)
                emojis << v.toString();
            m_callEmojis = emojis.join(QLatin1Char(' '));
        } else if (stType == QLatin1String("callStateHangingUp")) {
            m_callState = QStringLiteral("hangingUp");
        } else if (stType == QLatin1String("callStateDiscarded")) {
            m_callState = QStringLiteral("discarded");
            emit callFinished();
        } else if (stType == QLatin1String("callStateError")) {
            m_callState = QStringLiteral("error");
            m_callError = st.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString();
            emit callFinished();
        }
        qInfo() << "call" << callId << "state" << m_callState;
        emit callChanged();
    } else if (type == QLatin1String("updateOption")) {
        const QString name = u.value(QStringLiteral("name")).toString();
        m_options.insert(name, u.value(QStringLiteral("value")).toObject());
        if (name == QLatin1String("my_id")) {
            // handled via getMe
        }
    } else if (type == QLatin1String("updateUser")) {
        processUser(u.value(QStringLiteral("user")).toObject());
    } else if (type == QLatin1String("updateUserStatus")) {
        const qint64 userId = u.value(QStringLiteral("user_id")).toVariant().toLongLong();
        if (m_users.contains(userId)) {
            QJsonObject user = m_users.value(userId);
            user.insert(QStringLiteral("status"), u.value(QStringLiteral("status")));
            m_users.insert(userId, user);
            m_contacts.userChanged(userId);
            m_searchUsers.userChanged(userId);
            // Private chat online indicator
            for (auto it = m_chats.constBegin(); it != m_chats.constEnd(); ++it) {
                const QJsonObject t = it.value().value(QStringLiteral("type")).toObject();
                if (t.value(QStringLiteral("@type")).toString() == QLatin1String("chatTypePrivate")
                        && t.value(QStringLiteral("user_id")).toVariant().toLongLong() == userId) {
                    m_chatList.chatChanged(it.key());
                }
            }
            if (m_currentChatId) {
                const QJsonObject t = m_chats.value(m_currentChatId).value(QStringLiteral("type")).toObject();
                if (t.value(QStringLiteral("user_id")).toVariant().toLongLong() == userId)
                    updateCurrentChatStatus();
            }
            if (userId == m_myId)
                emit meChanged();
        }
    } else if (type == QLatin1String("updateUserFullInfo")) {
        const qint64 userId = u.value(QStringLiteral("user_id")).toVariant().toLongLong();
        m_fullInfoCache.insert(userId, u.value(QStringLiteral("user_full_info")).toObject());
        if (userId == m_myId) {
            m_myFullInfo = u.value(QStringLiteral("user_full_info")).toObject();
            emit meChanged();
        }
    } else if (type == QLatin1String("updateNewChat")) {
        processChat(u.value(QStringLiteral("chat")).toObject());
    } else if (type == QLatin1String("updateChatTitle")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("title"), u.value(QStringLiteral("title")));
            m_chats.insert(chatId, chat);
            m_chatList.chatChanged(chatId);
            if (chatId == m_currentChatId)
                emit currentChatChanged();
        }
    } else if (type == QLatin1String("updateChatPhoto")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("photo"), u.value(QStringLiteral("photo")));
            m_chats.insert(chatId, chat);
            m_chatList.chatChanged(chatId);
            if (chatId == m_currentChatId)
                emit currentChatChanged();
        }
    } else if (type == QLatin1String("updateChatLastMessage")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            const QJsonObject last = u.value(QStringLiteral("last_message")).toObject();
            chat.insert(QStringLiteral("last_message"), last);
            if (!last.isEmpty())
                processMessage(last, false);
            const QJsonArray positions = u.value(QStringLiteral("positions")).toArray();
            if (!positions.isEmpty())
                chat.insert(QStringLiteral("positions"), positions);
            m_chats.insert(chatId, chat);
            m_chatList.chatChanged(chatId);
            if (m_folderFilter == 0)
                m_chatList.resort();
        }
    } else if (type == QLatin1String("updateChatPosition")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        const QJsonObject pos = u.value(QStringLiteral("position")).toObject();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            QJsonArray positions = chat.value(QStringLiteral("positions")).toArray();
            const QString listType = pos.value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString();
            bool replaced = false;
            for (int i = 0; i < positions.size(); ++i) {
                if (positions.at(i).toObject().value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString() == listType) {
                    if (pos.value(QStringLiteral("order")).toString().toLongLong() == 0)
                        positions.removeAt(i);
                    else
                        positions.replace(i, pos);
                    replaced = true;
                    break;
                }
            }
            if (!replaced && pos.value(QStringLiteral("order")).toString().toLongLong() != 0)
                positions.append(pos);
            chat.insert(QStringLiteral("positions"), positions);
            m_chats.insert(chatId, chat);
            if (listType == QLatin1String("chatListMain") && m_folderFilter == 0) {
                if (pos.value(QStringLiteral("order")).toString().toLongLong() == 0)
                    m_chatList.chatRemoved(chatId);
                else
                    m_chatList.chatAdded(chatId);
                m_chatList.resort();
            }
        }
    } else if (type == QLatin1String("updateChatReadInbox")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("last_read_inbox_message_id"), u.value(QStringLiteral("last_read_inbox_message_id")));
            chat.insert(QStringLiteral("unread_count"), u.value(QStringLiteral("unread_count")));
            m_chats.insert(chatId, chat);
            m_chatList.chatChanged(chatId);
            if (chatId == m_currentChatId) {
                emit currentChatChanged();
                m_messages.notifyFileChanged();
                updateFirstUnread();
            }
            updateUnreadCounts();
        }
    } else if (type == QLatin1String("updateChatReadOutbox")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("last_read_outbox_message_id"), u.value(QStringLiteral("last_read_outbox_message_id")));
            m_chats.insert(chatId, chat);
            m_chatList.chatChanged(chatId);
            if (chatId == m_currentChatId)
                m_messages.notifyFileChanged(); // refresh sending states
        }
    } else if (type == QLatin1String("updateChatUnreadMentionCount")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("unread_mention_count"), u.value(QStringLiteral("unread_mention_count")));
            m_chats.insert(chatId, chat);
            m_chatList.chatChanged(chatId);
        }
    } else if (type == QLatin1String("updateChatNotificationSettings")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("notification_settings"), u.value(QStringLiteral("notification_settings")));
            m_chats.insert(chatId, chat);
            m_chatList.chatChanged(chatId);
        }
    } else if (type == QLatin1String("updateChatDraftMessage")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("draft_message"), u.value(QStringLiteral("draft_message")));
            const QJsonArray positions = u.value(QStringLiteral("positions")).toArray();
            if (!positions.isEmpty())
                chat.insert(QStringLiteral("positions"), positions);
            m_chats.insert(chatId, chat);
            m_chatList.chatChanged(chatId);
            if (m_folderFilter == 0)
                m_chatList.resort();
            if (chatId == m_currentChatId)
                emit currentChatDraftChanged();
        }
    } else if (type == QLatin1String("updateChatPermissions")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("permissions"), u.value(QStringLiteral("permissions")));
            m_chats.insert(chatId, chat);
            if (chatId == m_currentChatId)
                emit currentChatChanged();
        }
    } else if (type == QLatin1String("updateChatOnlineMemberCount")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("online_member_count"), u.value(QStringLiteral("online_member_count")));
            m_chats.insert(chatId, chat);
            if (chatId == m_currentChatId)
                updateCurrentChatStatus();
        }
    } else if (type == QLatin1String("updateChatAction")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (chatId == m_currentChatId) {
            const QJsonObject action = u.value(QStringLiteral("action")).toObject();
            const QString at = action.value(QStringLiteral("@type")).toString();
            const QString who = senderName(u.value(QStringLiteral("sender_id")).toObject());
            QString text;
            if (at == QLatin1String("chatActionTyping")) text = who + QStringLiteral(" está escribiendo…");
            else if (at == QLatin1String("chatActionRecordingVideo")) text = who + QStringLiteral(" está grabando vídeo…");
            else if (at == QLatin1String("chatActionUploadingVideo")) text = who + QStringLiteral(" está enviando vídeo…");
            else if (at == QLatin1String("chatActionRecordingVoiceNote")) text = who + QStringLiteral(" está grabando audio…");
            else if (at == QLatin1String("chatActionUploadingVoiceNote")) text = who + QStringLiteral(" está enviando audio…");
            else if (at == QLatin1String("chatActionUploadingPhoto")) text = who + QStringLiteral(" está enviando foto…");
            else if (at == QLatin1String("chatActionUploadingDocument")) text = who + QStringLiteral(" está enviando archivo…");
            else if (at == QLatin1String("chatActionChoosingLocation")) text = who + QStringLiteral(" está eligiendo ubicación…");
            else if (at == QLatin1String("chatActionChoosingContact")) text = who + QStringLiteral(" está eligiendo contacto…");
            else if (at == QLatin1String("chatActionStartPlayingGame")) text = who + QStringLiteral(" está jugando…");
            else if (at == QLatin1String("chatActionRecordingVideoNote")) text = who + QStringLiteral(" está grabando vídeo…");
            else if (at == QLatin1String("chatActionUploadingVideoNote")) text = who + QStringLiteral(" está enviando vídeo…");
            if (!text.isEmpty()) {
                m_typingText = text;
                emit typingTextChanged();
                m_typingTimer.start();
            }
        }
    } else if (type == QLatin1String("updateNewMessage")) {
        const QJsonObject msg = u.value(QStringLiteral("message")).toObject();
        processMessage(msg, true);
        const qint64 chatId = msg.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (chatId == m_currentChatId) {
            m_messages.addNewMessage(msg.value(QStringLiteral("id")).toVariant().toLongLong());
            markAsRead();
        } else if (!msg.value(QStringLiteral("is_outgoing")).toBool()) {
            const QJsonObject chat = m_chats.value(chatId);
            const QJsonObject ns = chat.value(QStringLiteral("notification_settings")).toObject();
            const bool muted = ns.value(QStringLiteral("mute_for")).toInt() != 0;
            if (!muted && !m_proxyMode) {
                emit notificationRequested(chatId,
                                           chat.value(QStringLiteral("title")).toString(),
                                           plainMessageText(msg));
            }
        }
    } else if (type == QLatin1String("updateMessageSendSucceeded")) {
        const QJsonObject msg = u.value(QStringLiteral("message")).toObject();
        const qint64 oldId = u.value(QStringLiteral("old_message_id")).toVariant().toLongLong();
        const qint64 newId = msg.value(QStringLiteral("id")).toVariant().toLongLong();
        m_messages_cache.remove(oldId);
        processMessage(msg, false);
        const qint64 chatId = msg.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (chatId == m_currentChatId) {
            m_messages.removeMessages(QVector<qint64>() << oldId);
            m_messages.addNewMessage(newId);
            emit messageSent(chatId);
        }
        if (m_chats.contains(chatId)) {
            QJsonObject chat = m_chats.value(chatId);
            chat.insert(QStringLiteral("last_message"), msg);
            m_chats.insert(chatId, chat);
            m_chatList.chatChanged(chatId);
        }
    } else if (type == QLatin1String("updateMessageSendFailed")) {
        const QJsonObject msg = u.value(QStringLiteral("message")).toObject();
        const qint64 oldId = u.value(QStringLiteral("old_message_id")).toVariant().toLongLong();
        m_messages_cache.remove(oldId);
        processMessage(msg, false);
        if (msg.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId) {
            m_messages.removeMessages(QVector<qint64>() << oldId);
            m_messages.addNewMessage(msg.value(QStringLiteral("id")).toVariant().toLongLong());
        }
        setLastError(QStringLiteral("No se pudo enviar el mensaje"));
    } else if (type == QLatin1String("updateMessageContent")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        const qint64 msgId = u.value(QStringLiteral("message_id")).toVariant().toLongLong();
        if (m_messages_cache.contains(msgId)) {
            QJsonObject msg = m_messages_cache.value(msgId);
            msg.insert(QStringLiteral("content"), u.value(QStringLiteral("new_content")));
            m_messages_cache.insert(msgId, msg);
            if (chatId == m_currentChatId)
                m_messages.messageChanged(msgId);
            if (m_chats.contains(chatId)) {
                QJsonObject chat = m_chats.value(chatId);
                if (chat.value(QStringLiteral("last_message")).toObject().value(QStringLiteral("id")).toVariant().toLongLong() == msgId) {
                    chat.insert(QStringLiteral("last_message"), msg);
                    m_chats.insert(chatId, chat);
                    m_chatList.chatChanged(chatId);
                }
            }
        }
    } else if (type == QLatin1String("updateMessageEdited")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        const qint64 msgId = u.value(QStringLiteral("message_id")).toVariant().toLongLong();
        if (m_messages_cache.contains(msgId)) {
            QJsonObject msg = m_messages_cache.value(msgId);
            msg.insert(QStringLiteral("edit_date"), u.value(QStringLiteral("edit_date")));
            m_messages_cache.insert(msgId, msg);
            if (chatId == m_currentChatId)
                m_messages.messageChanged(msgId);
        }
        // Fetch updated content.
        QJsonObject req = makeRequest(QStringLiteral("getMessage"));
        req.insert(QStringLiteral("chat_id"), chatId);
        req.insert(QStringLiteral("message_id"), msgId);
        sendRequest(req, [this](const QJsonObject &resp) {
            if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message"))
                processMessage(resp, false);
        });
    } else if (type == QLatin1String("updateDeleteMessages")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        const QJsonArray ids = u.value(QStringLiteral("message_ids")).toArray();
        QVector<qint64> toRemove;
        for (const QJsonValue &v : ids) {
            const qint64 id = v.toVariant().toLongLong();
            m_messages_cache.remove(id);
            toRemove.append(id);
        }
        if (chatId == m_currentChatId)
            m_messages.removeMessages(toRemove);
    } else if (type == QLatin1String("updateMessageIsPinned")) {
        const qint64 msgId = u.value(QStringLiteral("message_id")).toVariant().toLongLong();
        if (m_messages_cache.contains(msgId)) {
            QJsonObject msg = m_messages_cache.value(msgId);
            msg.insert(QStringLiteral("is_pinned"), u.value(QStringLiteral("is_pinned")));
            m_messages_cache.insert(msgId, msg);
            m_messages.messageChanged(msgId);
        }
        if (u.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
            loadPinnedMessage();
    } else if (type == QLatin1String("updateMessageInteractionInfo")) {
        const qint64 chatId = u.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        const qint64 msgId = u.value(QStringLiteral("message_id")).toVariant().toLongLong();
        if (m_messages_cache.contains(msgId)) {
            QJsonObject msg = m_messages_cache.value(msgId);
            msg.insert(QStringLiteral("interaction_info"), u.value(QStringLiteral("interaction_info")));
            m_messages_cache.insert(msgId, msg);
            if (chatId == m_currentChatId)
                m_messages.messageChanged(msgId);
        }
    } else if (type == QLatin1String("updateFile")) {
        processFile(u.value(QStringLiteral("file")).toObject());
    } else if (type == QLatin1String("updateUnreadChatCount")) {
        const QJsonObject list = u.value(QStringLiteral("chat_list")).toObject();
        if (list.value(QStringLiteral("@type")).toString() == QLatin1String("chatListMain")) {
            m_totalUnread = u.value(QStringLiteral("unread_count")).toInt();
            m_totalUnreadMuted = m_totalUnread - u.value(QStringLiteral("unread_unmuted_count")).toInt();
            emit unreadCountChanged();
        }
    } else if (type == QLatin1String("updateBasicGroup")) {
        const QJsonObject g = u.value(QStringLiteral("basic_group")).toObject();
        m_basicGroups.insert(g.value(QStringLiteral("id")).toVariant().toLongLong(), g);
    } else if (type == QLatin1String("updateSupergroup")) {
        const QJsonObject g = u.value(QStringLiteral("supergroup")).toObject();
        m_supergroups.insert(g.value(QStringLiteral("id")).toVariant().toLongLong(), g);
        // channel flag may change current chat type
        const qint64 sgId = g.value(QStringLiteral("id")).toVariant().toLongLong();
        for (auto it = m_chats.constBegin(); it != m_chats.constEnd(); ++it) {
            const QJsonObject t = it.value().value(QStringLiteral("type")).toObject();
            if (t.value(QStringLiteral("supergroup_id")).toVariant().toLongLong() == sgId) {
                m_chatList.chatChanged(it.key());
                if (it.key() == m_currentChatId)
                    emit currentChatChanged();
            }
        }
    } else if (type == QLatin1String("updateBasicGroupFullInfo")) {
        const qint64 id = u.value(QStringLiteral("basic_group_id")).toVariant().toLongLong();
        m_fullInfoCache.insert(id, u.value(QStringLiteral("basic_group_full_info")).toObject());
    } else if (type == QLatin1String("updateSupergroupFullInfo")) {
        const qint64 id = u.value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
        m_fullInfoCache.insert(id, u.value(QStringLiteral("supergroup_full_info")).toObject());
    } else if (type == QLatin1String("updateScopeNotificationSettings")) {
        // stored in options cache for settings UI
        const QString scope = u.value(QStringLiteral("scope")).toObject().value(QStringLiteral("@type")).toString();
        m_options.insert(QStringLiteral("scope_") + scope, u.value(QStringLiteral("notification_settings")).toObject());
    } else if (type == QLatin1String("updateChatFolders")) {
        m_options.insert(QStringLiteral("chat_folders"), QJsonObject{{QStringLiteral("folders"), u.value(QStringLiteral("chat_folders"))}});
        qDebug().noquote() << "updateChatFolders:" << QString::fromUtf8(QJsonDocument(u).toJson(QJsonDocument::Compact)).left(800);
        emit chatFoldersChanged();
    } else if (type == QLatin1String("updateChatActiveStories")) {
        const QJsonObject as = u.value(QStringLiteral("active_stories")).toObject();
        const qint64 chatId = as.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        if (as.value(QStringLiteral("stories")).toArray().isEmpty())
            m_activeStories.remove(chatId);
        else
            m_activeStories.insert(chatId, as);
        emit storiesChanged();
    } else if (type == QLatin1String("updateStory")) {
        emit storiesChanged();
    } else if (type == QLatin1String("updateStoryDeleted")) {
        emit storiesChanged();
    }
}

// ---------------------------------------------------------------------------
// Cache processing
// ---------------------------------------------------------------------------

void TelegramClient::processChat(const QJsonObject &chat)
{
    if (chat.isEmpty())
        return;
    const qint64 chatId = chat.value(QStringLiteral("id")).toVariant().toLongLong();
    m_chats.insert(chatId, chat);
    // Warm the avatar cache so notifications can show it immediately.
    const int avatarFileId = chat.value(QStringLiteral("photo")).toObject()
            .value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
    if (avatarFileId)
        ensureFileDownloaded(avatarFileId, 1);
    const QJsonObject last = chat.value(QStringLiteral("last_message")).toObject();
    if (!last.isEmpty())
        processMessage(last, false);
    if (m_folderFilter == 0)
        m_chatList.chatAdded(chatId);
    if (chatId == m_currentChatId)
        emit currentChatChanged();
}

void TelegramClient::processUser(const QJsonObject &user)
{
    if (user.isEmpty())
        return;
    const qint64 userId = user.value(QStringLiteral("id")).toVariant().toLongLong();
    m_users.insert(userId, user);
    m_requestedUsers.remove(userId);
    const int avatarId = user.value(QStringLiteral("profile_photo")).toObject()
            .value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
    if (avatarId)
        ensureFileDownloaded(avatarId, 1);
    m_contacts.userChanged(userId);
    m_searchUsers.userChanged(userId);
    if (userId == m_myId) {
        m_me = user;
        emit meChanged();
    }
}

void TelegramClient::processMessage(const QJsonObject &message, bool isNew)
{
    if (message.isEmpty())
        return;
    const qint64 msgId = message.value(QStringLiteral("id")).toVariant().toLongLong();
    m_messages_cache.insert(msgId, message);

    // Ensure sender info is available.
    const QJsonObject sender = message.value(QStringLiteral("sender_id")).toObject();
    const QString st = sender.value(QStringLiteral("@type")).toString();
    if (st == QLatin1String("messageSenderUser"))
        ensureUser(sender.value(QStringLiteral("user_id")).toVariant().toLongLong());
    else if (st == QLatin1String("messageSenderChat"))
        ensureChat(sender.value(QStringLiteral("chat_id")).toVariant().toLongLong());

    // Ensure reply target is cached.
    const QJsonObject rt = message.value(QStringLiteral("reply_to")).toObject();
    if (rt.value(QStringLiteral("@type")).toString() == QLatin1String("messageReplyToMessage")) {
        const qint64 rid = rt.value(QStringLiteral("message_id")).toVariant().toLongLong();
        if (!m_messages_cache.contains(rid)) {
            QJsonObject req = makeRequest(QStringLiteral("getMessage"));
            req.insert(QStringLiteral("chat_id"), rt.value(QStringLiteral("chat_id")).toVariant().toLongLong());
            req.insert(QStringLiteral("message_id"), rid);
            sendRequest(req, [this](const QJsonObject &resp) {
                if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
                    processMessage(resp, false);
                    m_messages.messageChanged(resp.value(QStringLiteral("id")).toVariant().toLongLong());
                }
            });
        }
    }

    if (isNew && message.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId) {
        m_messages.messageChanged(msgId);
        updateBotKeyboard(message);
    }
}

void TelegramClient::processFile(const QJsonObject &file)
{
    if (file.isEmpty())
        return;
    const int fileId = file.value(QStringLiteral("id")).toInt();
    m_files.insert(fileId, file);
    const QJsonObject local = file.value(QStringLiteral("local")).toObject();
    if (!local.value(QStringLiteral("is_downloading_active")).toBool())
        m_downloadingFiles.remove(fileId);
    if (local.value(QStringLiteral("is_downloading_completed")).toBool()) {
        const QString path = local.value(QStringLiteral("path")).toString();
        if (!path.isEmpty())
            emit fileReady(fileId, path);
        if (!m_completedFiles.contains(fileId)) {
            m_completedFiles.insert(fileId);
            ++m_avatarRevision;
            emit avatarRevisionChanged();
        }
    }
    m_messages.notifyFileChanged();
    m_chatList.notifyFileChanged();
}

void TelegramClient::ensureFileDownloaded(int fileId, int priority)
{
    if (!fileId || m_downloadingFiles.contains(fileId))
        return;
    const QJsonObject f = m_files.value(fileId);
    const QJsonObject local = f.value(QStringLiteral("local")).toObject();
    if (local.value(QStringLiteral("is_downloading_completed")).toBool())
        return;
    if (local.value(QStringLiteral("is_downloading_active")).toBool())
        return;
    if (!f.isEmpty() && !local.value(QStringLiteral("can_be_downloaded")).toBool(true))
        return;
    m_downloadingFiles.insert(fileId);
    QJsonObject req = makeRequest(QStringLiteral("downloadFile"));
    req.insert(QStringLiteral("file_id"), fileId);
    req.insert(QStringLiteral("priority"), priority);
    req.insert(QStringLiteral("offset"), 0);
    req.insert(QStringLiteral("limit"), 0);
    req.insert(QStringLiteral("synchronous"), false);
    sendRequest(req, [this, fileId](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("file"))
            processFile(resp);
        else
            m_downloadingFiles.remove(fileId);
    }, true);
}

void TelegramClient::ensureUser(qint64 userId)
{
    if (!userId || m_users.contains(userId) || m_requestedUsers.contains(userId))
        return;
    m_requestedUsers.insert(userId);
    QJsonObject req = makeRequest(QStringLiteral("getUser"));
    req.insert(QStringLiteral("user_id"), userId);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("user"))
            processUser(resp);
    });
}

void TelegramClient::ensureChat(qint64 chatId)
{
    if (!chatId || m_chats.contains(chatId) || m_requestedChats.contains(chatId))
        return;
    m_requestedChats.insert(chatId);
    QJsonObject req = makeRequest(QStringLiteral("getChat"));
    req.insert(QStringLiteral("chat_id"), chatId);
    sendRequest(req, [this, chatId](const QJsonObject &resp) {
        m_requestedChats.remove(chatId);
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("chat"))
            processChat(resp);
    });
}

void TelegramClient::requestChat(qint64 chatId)
{
    ensureChat(chatId);
}

void TelegramClient::requestUser(qint64 userId)
{
    ensureUser(userId);
}

QString TelegramClient::filePath(int fileId) const
{
    const QJsonObject f = m_files.value(fileId);
    const QJsonObject local = f.value(QStringLiteral("local")).toObject();
    if (local.value(QStringLiteral("is_downloading_completed")).toBool())
        return local.value(QStringLiteral("path")).toString();
    return QString();
}

bool TelegramClient::fileIsComplete(int fileId) const
{
    const QJsonObject f = m_files.value(fileId);
    return f.value(QStringLiteral("local")).toObject().value(QStringLiteral("is_downloading_completed")).toBool();
}

double TelegramClient::fileProgress(int fileId) const
{
    const QJsonObject f = m_files.value(fileId);
    const qint64 size = f.value(QStringLiteral("size")).toVariant().toLongLong();
    const qint64 done = f.value(QStringLiteral("local")).toObject().value(QStringLiteral("downloaded_size")).toVariant().toLongLong();
    if (size <= 0)
        return 0.0;
    return double(done) / double(size);
}

// ---------------------------------------------------------------------------
// Chat list & navigation
// ---------------------------------------------------------------------------

void TelegramClient::filterChatList(const QString &text)
{
    m_chatList.setFilter(text);
}

void TelegramClient::loadMoreChats()
{
    QJsonObject req = makeRequest(QStringLiteral("loadChats"));
    req.insert(QStringLiteral("chat_list"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatListMain")}});
    req.insert(QStringLiteral("limit"), 50);
    // loadChats returns 404 when the list is already fully loaded; that is not
    // an error, and getChats must still be queried to populate the model.
    sendRequest(req, [this](const QJsonObject &) {
        m_chatsLoaded = true;
        QJsonObject getReq = makeRequest(QStringLiteral("getChats"));
        getReq.insert(QStringLiteral("chat_list"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatListMain")}});
        getReq.insert(QStringLiteral("limit"), 100);
        sendRequest(getReq, [this](const QJsonObject &chatsResp) {
            const QJsonArray ids = chatsResp.value(QStringLiteral("chat_ids")).toArray();
            for (const QJsonValue &v : ids)
                ensureChat(v.toVariant().toLongLong());
            resortChatList();
        });
    }, true);
}

void TelegramClient::loadArchive()
{
    QJsonObject req = makeRequest(QStringLiteral("loadChats"));
    req.insert(QStringLiteral("chat_list"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatListArchive")}});
    req.insert(QStringLiteral("limit"), 100);
    sendRequest(req, [this](const QJsonObject &) {
        QJsonObject getReq = makeRequest(QStringLiteral("getChats"));
        getReq.insert(QStringLiteral("chat_list"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatListArchive")}});
        getReq.insert(QStringLiteral("limit"), 100);
        sendRequest(getReq, [this](const QJsonObject &chatsResp) {
            m_archiveChatIds.clear();
            const QJsonArray ids = chatsResp.value(QStringLiteral("chat_ids")).toArray();
            for (const QJsonValue &v : ids) {
                const qint64 id = v.toVariant().toLongLong();
                m_archiveChatIds.append(id);
                ensureChat(id);
            }
            m_archiveLoaded = true;
            m_archiveList.resetChats(m_archiveChatIds);
            emit operationOk(QStringLiteral("archive"));
        });
    });
}

static QJsonObject sendOptions();

void TelegramClient::archiveChat(qint64 chatId, bool archive)
{
    QJsonObject req = makeRequest(QStringLiteral("addChatToList"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("chat_list"), QJsonObject{
        {QStringLiteral("@type"), archive ? QStringLiteral("chatListArchive") : QStringLiteral("chatListMain")}});
    sendRequest(req, [this, chatId, archive](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok")) {
            if (!archive)
                m_chatList.chatAdded(chatId);
            emit operationOk(archive ? QStringLiteral("archived") : QStringLiteral("unarchived"));
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("archive"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::shareUserContact(qint64 userId, qint64 toChatId)
{
    const QJsonObject user = m_users.value(userId);
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageContact"));
    content.insert(QStringLiteral("contact"), QJsonObject{
        {QStringLiteral("phone_number"), user.value(QStringLiteral("phone_number")).toString()},
        {QStringLiteral("first_name"), user.value(QStringLiteral("first_name")).toString()},
        {QStringLiteral("last_name"), user.value(QStringLiteral("last_name")).toString()},
        {QStringLiteral("user_id"), userId}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), toChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message"))
            emit operationOk(QStringLiteral("shared"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("shareContact"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::resortChatList()
{
    if (m_folderFilter != 0)
        return;
    QVector<qint64> ids;
    for (auto it = m_chats.constBegin(); it != m_chats.constEnd(); ++it) {
        const QJsonArray positions = it.value().value(QStringLiteral("positions")).toArray();
        for (const QJsonValue &v : positions) {
            const QJsonObject p = v.toObject();
            if (p.value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString() == QLatin1String("chatListMain")
                    && p.value(QStringLiteral("order")).toString().toLongLong() != 0) {
                ids.append(it.key());
                break;
            }
        }
    }
    m_chatList.resetChats(ids);
    m_chatList.resort();
}

void TelegramClient::updateUnreadCounts()
{
    int total = 0, muted = 0;
    for (auto it = m_chats.constBegin(); it != m_chats.constEnd(); ++it) {
        const QJsonObject chat = it.value();
        const int unread = chat.value(QStringLiteral("unread_count")).toInt();
        total += unread;
        const QJsonObject ns = chat.value(QStringLiteral("notification_settings")).toObject();
        if (ns.value(QStringLiteral("mute_for")).toInt() != 0)
            muted += unread;
    }
    if (total != m_totalUnread || muted != m_totalUnreadMuted) {
        m_totalUnread = total;
        m_totalUnreadMuted = muted;
        emit unreadCountChanged();
    }
}

void TelegramClient::openChat(qint64 chatId)
{
    if (m_currentChatId == chatId)
        return;
    if (m_currentChatId) {
        QJsonObject closeReq = makeRequest(QStringLiteral("closeChat"));
        closeReq.insert(QStringLiteral("chat_id"), m_currentChatId);
        sendRequest(closeReq);
    }
    m_currentChatId = chatId;
    m_replyToId = 0;
    m_currentTopicId = 0;
    m_currentTopicName.clear();
    m_typingText.clear();
    m_hasMoreHistory = true;
    m_historyFilling = false;
    emit historyFillingChanged();
    m_messages.clear();
    m_messages_cache.clear();
    clearBotKeyboard();
    emit currentTopicChanged();
    if (m_proxyMode)
        static_cast<DBusTdJsonClient*>(m_td)->setOpenChat(chatId);
    emit currentChatChanged();
    emit currentChatReplyToChanged();
    emit typingTextChanged();
    emit currentChatDraftChanged();

    QJsonObject openReq = makeRequest(QStringLiteral("openChat"));
    openReq.insert(QStringLiteral("chat_id"), chatId);
    sendRequest(openReq);

    ensureChat(chatId);
    // Supergroup/forum flags may not be cached yet in a freshly attached UI.
    const QJsonObject chatType = m_chats.value(chatId).value(QStringLiteral("type")).toObject();
    if (chatType.value(QStringLiteral("@type")).toString() == QLatin1String("chatTypeSupergroup")) {
        const qint64 gid = chatType.value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
        if (!m_supergroups.contains(gid)) {
            QJsonObject sgReq = makeRequest(QStringLiteral("getSupergroup"));
            sgReq.insert(QStringLiteral("supergroup_id"), gid);
            sendRequest(sgReq, [this, gid](const QJsonObject &resp) {
                if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("supergroup")) {
                    m_supergroups.insert(gid, resp);
                    emit currentChatChanged();
                }
            }, true);
        }
    }
    loadHistory(0);
    loadPinnedMessage();
    updateCurrentChatStatus();
}

void TelegramClient::closeChat()
{
    if (!m_currentChatId)
        return;
    QJsonObject closeReq = makeRequest(QStringLiteral("closeChat"));
    closeReq.insert(QStringLiteral("chat_id"), m_currentChatId);
    sendRequest(closeReq);
    if (m_proxyMode)
        static_cast<DBusTdJsonClient*>(m_td)->setOpenChat(0);
    m_currentChatId = 0;
    m_replyToId = 0;
    m_historyFilling = false;
    emit historyFillingChanged();
    m_messages.clear();
    emit currentChatChanged();
    emit currentChatReplyToChanged();
}

void TelegramClient::loadHistory(qint64 fromMessageId)
{
    if (m_loadingHistory || !m_currentChatId)
        return;
    m_loadingHistory = true;
    emit loadingHistoryChanged();
    QJsonObject req;
    if (m_currentTopicId != 0) {
        req = makeRequest(QStringLiteral("getForumTopicHistory"));
        req.insert(QStringLiteral("chat_id"), m_currentChatId);
        req.insert(QStringLiteral("forum_topic_id"), m_currentTopicId);
    } else {
        req = makeRequest(QStringLiteral("getChatHistory"));
        req.insert(QStringLiteral("chat_id"), m_currentChatId);
    }
    req.insert(QStringLiteral("from_message_id"), fromMessageId);
    req.insert(QStringLiteral("offset"), 0);
    req.insert(QStringLiteral("limit"), 50);
    req.insert(QStringLiteral("only_local"), false);
    const qint64 requestedChat = m_currentChatId;
    sendRequest(req, [this, requestedChat, fromMessageId](const QJsonObject &resp) {
        if (requestedChat != m_currentChatId) {
            m_loadingHistory = false;
            emit loadingHistoryChanged();
            return;
        }
        if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("messages")) {
            m_hasMoreHistory = false;
            emit hasMoreHistoryChanged();
            m_historyFilling = false;
            emit historyFillingChanged();
            m_loadingHistory = false;
            emit loadingHistoryChanged();
            return;
        }
        const QJsonArray msgs = resp.value(QStringLiteral("messages")).toArray();
        QVector<qint64> ids;
        for (const QJsonValue &v : msgs) {
            const QJsonObject m = v.toObject();
            processMessage(m, false);
            ids.append(m.value(QStringLiteral("id")).toVariant().toLongLong());
        }
        if (fromMessageId == 0) {
            m_messages.setMessages(ids);
            m_autoFill = 0;
            // Find the newest bot reply keyboard in the loaded history.
            bool found = false;
            for (const QJsonValue &v : msgs) {
                const QJsonObject m = v.toObject();
                if (m.value(QStringLiteral("reply_markup")).toObject().value(QStringLiteral("@type")).toString()
                        == QLatin1String("replyMarkupShowKeyboard")) {
                    updateBotKeyboard(m);
                    found = true;
                    break;
                }
            }
            if (!found)
                clearBotKeyboard();
        } else {
            m_messages.prependMessages(ids);
        }

        // TDLib returns the messages already available locally and preloads the
        // rest in the background. Keep asking for older pages until the first
        // screen is filled so the history is complete on opening the chat.
        const int rows = m_messages.rowCount();
        if (msgs.isEmpty()) {
            m_hasMoreHistory = false;
            if (m_historyFilling) {
                m_historyFilling = false;
                emit historyFillingChanged();
            }
        } else if (rows < 40 && m_autoFill < 12) {
            m_autoFill++;
            m_hasMoreHistory = true;
            if (!m_historyFilling) {
                m_historyFilling = true;
                emit historyFillingChanged();
            }
            QTimer::singleShot(250, this, [this, requestedChat]() {
                if (requestedChat == m_currentChatId && !m_loadingHistory)
                    loadOlderMessages();
            });
        } else {
            m_hasMoreHistory = msgs.size() >= 50;
            if (m_historyFilling) {
                m_historyFilling = false;
                emit historyFillingChanged();
            }
        }
        emit hasMoreHistoryChanged();
        qDebug() << "loadHistory chat" << requestedChat << "from" << fromMessageId
                 << "got" << msgs.size() << "messages, model rows" << rows;
        updateFirstUnread();
        // Only report the end of loading after the model has the new rows:
        // otherwise the UI jumps/marks read against a half-filled list.
        m_loadingHistory = false;
        emit loadingHistoryChanged();
    });
}

void TelegramClient::loadOlderMessages()
{
    if (!m_hasMoreHistory || m_loadingHistory || !m_currentChatId)
        return;
    // Oldest loaded message is the last row (newest-first model).
    const int count = m_messages.rowCount();
    qint64 oldest = 0;
    if (count > 0)
        oldest = m_messages.messageIdAt(count - 1);
    loadHistory(oldest);
}

bool TelegramClient::isMessageUnread(const QJsonObject &message) const
{
    if (message.value(QStringLiteral("is_outgoing")).toBool())
        return false;
    const qint64 chatId = message.value(QStringLiteral("chat_id")).toVariant().toLongLong();
    const QJsonObject chat = m_chats.value(chatId);
    const qint64 lastRead = chat.value(QStringLiteral("last_read_inbox_message_id")).toVariant().toLongLong();
    const qint64 msgId = message.value(QStringLiteral("id")).toVariant().toLongLong();
    return msgId > lastRead;
}

void TelegramClient::updateFirstUnread()
{
    qint64 firstUnread = 0;
    const int rows = m_messages.rowCount();
    // Newest-first model: the oldest unread is the last matching row.
    for (int i = rows - 1; i >= 0; --i) {
        const QJsonObject msg = m_messages_cache.value(m_messages.messageIdAt(i));
        if (!msg.isEmpty() && isMessageUnread(msg)) {
            firstUnread = msg.value(QStringLiteral("id")).toVariant().toLongLong();
            break;
        }
    }
    if (firstUnread != m_firstUnreadMessageId) {
        m_firstUnreadMessageId = firstUnread;
        emit firstUnreadChanged();
    }
}

void TelegramClient::markMessagesRead(const QVariantList &messageIds)
{
    if (!m_currentChatId || messageIds.isEmpty())
        return;
    QJsonArray ids;
    for (const QVariant &v : messageIds) {
        const qint64 id = v.toLongLong();
        if (id > 0)
            ids.append(id);
    }
    if (ids.isEmpty())
        return;
    QJsonObject req = makeRequest(QStringLiteral("viewMessages"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_ids"), ids);
    req.insert(QStringLiteral("source"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("messageSourceChatHistory")}});
    req.insert(QStringLiteral("force_read"), true);
    qInfo() << "markMessagesRead chat" << m_currentChatId << "ids" << ids.size()
            << "newest" << ids.last().toVariant().toLongLong();
    sendRequest(req, [](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            qWarning() << "markMessagesRead error:" << resp.value(QStringLiteral("message")).toString();
    }, true);
}

void TelegramClient::markAsRead()
{
    if (!m_currentChatId)
        return;
    const int count = m_messages.rowCount();
    if (count == 0)
        return;
    QJsonArray ids;
    const int n = qMin(count, 20);
    for (int i = 0; i < n; ++i)
        ids.append(m_messages.messageIdAt(i));
    QJsonObject req = makeRequest(QStringLiteral("viewMessages"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_ids"), ids);
    req.insert(QStringLiteral("source"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("messageSourceChatHistory")}});
    req.insert(QStringLiteral("force_read"), true);
    sendRequest(req);
}

void TelegramClient::markChatAsRead(qint64 chatId)
{
    // Uses the last message id from the chat cache so it works without having
    // to open the chat and wait for its history to load.
    const QJsonObject chat = m_chats.value(chatId);
    if (chat.isEmpty())
        return;
    const qint64 lastId = chat.value(QStringLiteral("last_message")).toObject()
            .value(QStringLiteral("id")).toVariant().toLongLong();
    if (!lastId) {
        emit operationOk(QStringLiteral("markRead"));
        return;
    }
    QJsonObject req = makeRequest(QStringLiteral("viewMessages"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("message_ids"), QJsonArray{lastId});
    req.insert(QStringLiteral("source"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("messageSourceChatList")}});
    req.insert(QStringLiteral("force_read"), true);
    sendRequest(req, [this, chatId, lastId](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok")) {
            if (m_chats.contains(chatId)) {
                QJsonObject c = m_chats.value(chatId);
                c.insert(QStringLiteral("unread_count"), 0);
                c.insert(QStringLiteral("unread_mention_count"), 0);
                c.insert(QStringLiteral("last_read_inbox_message_id"), QString::number(lastId));
                m_chats.insert(chatId, c);
                m_chatList.chatChanged(chatId);
                updateUnreadCounts();
            }
            qInfo() << "markChatAsRead" << chatId << "last" << lastId << "OK";
            emit operationOk(QStringLiteral("markRead"));
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("markRead"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::markAllChatsAsRead()
{
    int count = 0;
    const QList<qint64> chatIds = m_chats.keys();
    for (qint64 chatId : chatIds) {
        const QJsonObject chat = m_chats.value(chatId);
        if (chat.value(QStringLiteral("unread_count")).toInt() <= 0)
            continue;
        const qint64 lastId = chat.value(QStringLiteral("last_message")).toObject()
                .value(QStringLiteral("id")).toVariant().toLongLong();
        if (!lastId)
            continue;
        QJsonObject req = makeRequest(QStringLiteral("viewMessages"));
        req.insert(QStringLiteral("chat_id"), chatId);
        req.insert(QStringLiteral("message_ids"), QJsonArray{lastId});
        req.insert(QStringLiteral("source"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("messageSourceChatList")}});
        req.insert(QStringLiteral("force_read"), true);
        sendRequest(req, nullptr, true);

        QJsonObject c = chat;
        c.insert(QStringLiteral("unread_count"), 0);
        c.insert(QStringLiteral("unread_mention_count"), 0);
        c.insert(QStringLiteral("last_read_inbox_message_id"), QString::number(lastId));
        m_chats.insert(chatId, c);
        m_chatList.chatChanged(chatId);
        ++count;
    }
    updateUnreadCounts();
    qInfo() << "markAllChatsAsRead:" << count << "chats";
    emit operationOk(QStringLiteral("markAllRead"));
}

void TelegramClient::setTyping()
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("sendChatAction"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("action"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatActionTyping")}});
    sendRequest(req);
}

void TelegramClient::setReplyTo(qint64 messageId)
{
    m_replyToId = messageId;
    emit currentChatReplyToChanged();
}

void TelegramClient::saveDraft(const QString &text)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("setChatDraftMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    if (text.isEmpty()) {
        req.insert(QStringLiteral("draft_message"), QJsonValue::Null);
    } else {
        QJsonObject draft;
        draft.insert(QStringLiteral("date"), QDateTime::currentDateTime().toMSecsSinceEpoch() / 1000);
        QJsonObject content;
        content.insert(QStringLiteral("@type"), QStringLiteral("draftMessageContentText"));
        content.insert(QStringLiteral("text"), QJsonObject{{QStringLiteral("text"), text}});
        draft.insert(QStringLiteral("content"), content);
        req.insert(QStringLiteral("draft_message"), draft);
    }
    sendRequest(req);
}

void TelegramClient::togglePinChat(qint64 chatId)
{
    const QJsonObject chat = m_chats.value(chatId);
    bool pinned = false;
    const QJsonArray positions = chat.value(QStringLiteral("positions")).toArray();
    for (const QJsonValue &v : positions) {
        const QJsonObject p = v.toObject();
        if (p.value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString() == QLatin1String("chatListMain"))
            pinned = p.value(QStringLiteral("is_pinned")).toBool();
    }
    QJsonObject req = makeRequest(QStringLiteral("toggleChatIsPinned"));
    req.insert(QStringLiteral("chat_list"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatListMain")}});
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("is_pinned"), !pinned);
    sendRequest(req);
}

void TelegramClient::toggleMuteChat(qint64 chatId)
{
    const QJsonObject chat = m_chats.value(chatId);
    const QJsonObject ns = chat.value(QStringLiteral("notification_settings")).toObject();
    const bool muted = ns.value(QStringLiteral("mute_for")).toInt() != 0;
    setNotificationSettings(chatId, !muted, muted ? 0 : 60 * 60 * 24 * 365);
}

void TelegramClient::setNotificationSettings(qint64 chatId, bool mute, int muteFor)
{
    QJsonObject req = makeRequest(QStringLiteral("setChatNotificationSettings"));
    req.insert(QStringLiteral("chat_id"), chatId);
    QJsonObject ns;
    ns.insert(QStringLiteral("use_default_mute_for"), !mute);
    ns.insert(QStringLiteral("mute_for"), mute ? muteFor : 0);
    ns.insert(QStringLiteral("use_default_sound"), true);
    ns.insert(QStringLiteral("use_default_show_preview"), true);
    ns.insert(QStringLiteral("use_default_mute_stories"), true);
    ns.insert(QStringLiteral("use_default_story_sound"), true);
    ns.insert(QStringLiteral("use_default_show_story_poster"), true);
    ns.insert(QStringLiteral("use_default_disable_pinned_message_notifications"), true);
    ns.insert(QStringLiteral("use_default_disable_mention_notifications"), true);
    req.insert(QStringLiteral("notification_settings"), ns);
    sendRequest(req);
}

void TelegramClient::setScopeNotifications(const QString &scope, bool enabled, int muteFor)
{
    QString scopeType;
    if (scope == QLatin1String("private")) scopeType = QStringLiteral("notificationSettingsScopePrivateChats");
    else if (scope == QLatin1String("group")) scopeType = QStringLiteral("notificationSettingsScopeGroupChats");
    else scopeType = QStringLiteral("notificationSettingsScopeChannelChats");
    QJsonObject req = makeRequest(QStringLiteral("setScopeNotificationSettings"));
    req.insert(QStringLiteral("scope"), QJsonObject{{QStringLiteral("@type"), scopeType}});
    QJsonObject ns;
    ns.insert(QStringLiteral("mute_for"), enabled ? 0 : muteFor);
    ns.insert(QStringLiteral("show_preview"), true);
    req.insert(QStringLiteral("notification_settings"), ns);
    sendRequest(req);
}

void TelegramClient::deleteChatHistory(qint64 chatId, bool revoke)
{
    QJsonObject req = makeRequest(QStringLiteral("deleteChatHistory"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("remove_from_chat_list"), false);
    req.insert(QStringLiteral("revoke"), revoke);
    sendRequest(req);
}

void TelegramClient::leaveChat(qint64 chatId)
{
    QJsonObject req = makeRequest(QStringLiteral("leaveChat"));
    req.insert(QStringLiteral("chat_id"), chatId);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("leaveChat"));
    });
}

void TelegramClient::deleteCurrentChat()
{
    if (!m_currentChatId)
        return;
    const QString type = currentChatType();
    const bool group = type == QLatin1String("group") || type == QLatin1String("supergroup")
            || type == QLatin1String("channel");
    QJsonObject req;
    if (group) {
        req = makeRequest(QStringLiteral("leaveChat"));
        req.insert(QStringLiteral("chat_id"), m_currentChatId);
    } else {
        // Delete the conversation for this account only, not for the peer.
        req = makeRequest(QStringLiteral("deleteChatHistory"));
        req.insert(QStringLiteral("chat_id"), m_currentChatId);
        req.insert(QStringLiteral("remove_from_chat_list"), true);
        req.insert(QStringLiteral("revoke"), false);
    }
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("chatDeleted"));
        else
            emit operationFailed(QStringLiteral("chatDeleted"),
                                 resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::joinChat(qint64 chatId)
{
    QJsonObject req = makeRequest(QStringLiteral("joinChat"));
    req.insert(QStringLiteral("chat_id"), chatId);
    sendRequest(req, [this, chatId](const QJsonObject &resp) {
        const QString t = resp.value(QStringLiteral("@type")).toString();
        if (t == QLatin1String("chatJoinResultOk") || t == QLatin1String("ok"))
            emit chatJoined(chatId);
        else if (t == QLatin1String("error"))
            emit operationFailed(QStringLiteral("joinChat"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::joinChatByLink(const QString &link)
{
    QJsonObject req = makeRequest(QStringLiteral("joinChatByInviteLink"));
    req.insert(QStringLiteral("invite_link"), link);
    sendRequest(req, [this](const QJsonObject &resp) {
        const QString t = resp.value(QStringLiteral("@type")).toString();
        if (t == QLatin1String("chatJoinResultOk")) {
            const QJsonObject chat = resp.value(QStringLiteral("chat")).toObject();
            if (!chat.isEmpty()) {
                processChat(chat);
                emit chatJoined(chat.value(QStringLiteral("id")).toVariant().toLongLong());
            } else {
                emit operationOk(QStringLiteral("joinChatByInviteLink"));
            }
        } else if (t == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("joinChatByInviteLink"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::createPrivateChat(qint64 userId)
{
    QJsonObject req = makeRequest(QStringLiteral("createPrivateChat"));
    req.insert(QStringLiteral("user_id"), userId);
    req.insert(QStringLiteral("force"), false);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("chat")) {
            processChat(resp);
            emit chatCreated(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        }
    });
}

void TelegramClient::createSecretChat(qint64 userId)
{
    QJsonObject req = makeRequest(QStringLiteral("createNewSecretChat"));
    req.insert(QStringLiteral("user_id"), userId);
    sendRequest(req, [this](const QJsonObject &resp) {
        const QString type = resp.value(QStringLiteral("@type")).toString();
        if (type == QLatin1String("chat")) {
            processChat(resp);
            emit chatCreated(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (type == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("secretChat"),
                                 resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::createSavedMessagesChat()
{
    if (m_myId)
        createPrivateChat(m_myId);
}

void TelegramClient::createGroup(const QString &title, const QVariantList &userIds)
{
    QJsonObject req = makeRequest(QStringLiteral("createNewBasicGroupChat"));
    QJsonArray ids;
    for (const QVariant &v : userIds)
        ids.append(v.toLongLong());
    req.insert(QStringLiteral("user_ids"), ids);
    req.insert(QStringLiteral("title"), title);
    req.insert(QStringLiteral("message_auto_delete_time"), 0);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("createdBasicGroupChat")) {
            const qint64 chatId = resp.value(QStringLiteral("chat_id")).toVariant().toLongLong();
            ensureChat(chatId);
            emit chatCreated(chatId);
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("createGroup"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::createChannel(const QString &title, const QString &description, bool isChannel)
{
    QJsonObject req = makeRequest(QStringLiteral("createNewSupergroupChat"));
    req.insert(QStringLiteral("title"), title);
    req.insert(QStringLiteral("is_forum"), false);
    req.insert(QStringLiteral("is_channel"), isChannel);
    req.insert(QStringLiteral("description"), description);
    req.insert(QStringLiteral("message_auto_delete_time"), 0);
    req.insert(QStringLiteral("for_import"), false);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("chat")) {
            processChat(resp);
            emit chatCreated(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("createChannel"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::setChatTitle(qint64 chatId, const QString &title)
{
    QJsonObject req = makeRequest(QStringLiteral("setChatTitle"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("title"), title);
    sendRequest(req);
}

void TelegramClient::setChatDescription(qint64 chatId, const QString &description)
{
    QJsonObject req = makeRequest(QStringLiteral("setChatDescription"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("description"), description);
    sendRequest(req);
}

void TelegramClient::setChatPhoto(qint64 chatId, const QString &path)
{
    QJsonObject req = makeRequest(QStringLiteral("setChatPhoto"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("photo"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("inputChatPhotoStatic")},
        {QStringLiteral("photo"), inputFile(path)}});
    sendRequest(req);
}

void TelegramClient::setChatUsername(qint64 chatId, const QString &username)
{
    const QJsonObject chat = m_chats.value(chatId);
    const QJsonObject type = chat.value(QStringLiteral("type")).toObject();
    if (type.value(QStringLiteral("@type")).toString() == QLatin1String("chatTypeSupergroup")) {
        QJsonObject req = makeRequest(QStringLiteral("setSupergroupUsername"));
        req.insert(QStringLiteral("supergroup_id"), type.value(QStringLiteral("supergroup_id")).toVariant().toLongLong());
        req.insert(QStringLiteral("username"), username);
        sendRequest(req);
    }
}

// ---------------------------------------------------------------------------
// Sending messages
// ---------------------------------------------------------------------------

QJsonObject TelegramClient::inputFile(const QString &pathOrId) const
{
    QJsonObject f;
    if (pathOrId.startsWith(QLatin1String("remote:"))) {
        f.insert(QStringLiteral("@type"), QStringLiteral("inputFileRemote"));
        f.insert(QStringLiteral("id"), pathOrId.mid(7));
    } else if (pathOrId.startsWith(QLatin1Char('/'))) {
        f.insert(QStringLiteral("@type"), QStringLiteral("inputFileLocal"));
        f.insert(QStringLiteral("path"), pathOrId);
    } else {
        f.insert(QStringLiteral("@type"), QStringLiteral("inputFileRemote"));
        f.insert(QStringLiteral("id"), pathOrId);
    }
    return f;
}

QJsonObject TelegramClient::inputMessageText(const QString &text) const
{
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageText"));
    content.insert(QStringLiteral("text"), QJsonObject{{QStringLiteral("text"), text}});
    content.insert(QStringLiteral("link_preview_options"), QJsonObject{{QStringLiteral("is_disabled"), false}});
    content.insert(QStringLiteral("clear_draft"), true);
    return content;
}

static QJsonObject sendOptions()
{
    QJsonObject opts;
    opts.insert(QStringLiteral("disable_notification"), false);
    opts.insert(QStringLiteral("from_background"), false);
    opts.insert(QStringLiteral("protect_content"), false);
    return opts;
}

void TelegramClient::sendText(const QString &text)
{
    sendTextAdvanced(text, false, 0);
}

void TelegramClient::sendTextAdvanced(const QString &text, bool silent, qint64 sendDate)
{
    if (!m_currentChatId || text.trimmed().isEmpty())
        return;
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    if (m_replyToId) {
        req.insert(QStringLiteral("reply_to"), QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("inputMessageReplyToMessage")},
            {QStringLiteral("message_id"), m_replyToId}});
    }
    QJsonObject opts = sendOptions();
    opts.insert(QStringLiteral("disable_notification"), silent);
    if (sendDate > 0) {
        opts.insert(QStringLiteral("scheduling_state"), QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("messageSchedulingStateSendAtDate")},
            {QStringLiteral("send_date"), sendDate}});
    }
    req.insert(QStringLiteral("options"), opts);
    req.insert(QStringLiteral("input_message_content"), inputMessageText(text));
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
            m_replyToId = 0;
            emit currentChatReplyToChanged();
            emit operationOk(QStringLiteral("sendText"));
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendText"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::translateMessage(qint64 messageId, const QString &languageCode)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("translateMessageText"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), messageId);
    req.insert(QStringLiteral("to_language_code"), languageCode);
    req.insert(QStringLiteral("tone"), QString());
    sendRequest(req, [this, messageId](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("formattedText"))
            emit translationReady(messageId, resp.value(QStringLiteral("text")).toString());
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("translate"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::toggleMarkedAsUnread(qint64 chatId)
{
    const QJsonObject chat = m_chats.value(chatId);
    const bool marked = chat.value(QStringLiteral("is_marked_as_unread")).toBool();
    QJsonObject req = makeRequest(QStringLiteral("toggleChatIsMarkedAsUnread"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("is_marked_as_unread"), !marked);
    sendRequest(req);
}

void TelegramClient::clearBotKeyboard()
{
    if (!m_botKeyboard.isEmpty() || !m_botKeyboardPlaceholder.isEmpty()) {
        m_botKeyboard.clear();
        m_botKeyboardPlaceholder.clear();
        emit botKeyboardChanged();
    }
}

void TelegramClient::updateBotKeyboard(const QJsonObject &message)
{
    if (message.value(QStringLiteral("chat_id")).toVariant().toLongLong() != m_currentChatId)
        return;
    if (message.value(QStringLiteral("is_outgoing")).toBool())
        return;
    const QJsonObject markup = message.value(QStringLiteral("reply_markup")).toObject();
    if (markup.value(QStringLiteral("@type")).toString() != QLatin1String("replyMarkupShowKeyboard"))
        return;
    QVariantList rows;
    const QJsonArray rowsArr = markup.value(QStringLiteral("rows")).toArray();
    for (const QJsonValue &rv : rowsArr) {
        QVariantList buttons;
        const QJsonArray rowArr = rv.toArray();
        for (const QJsonValue &bv : rowArr) {
            const QJsonObject b = bv.toObject();
            const QJsonObject bt = b.value(QStringLiteral("type")).toObject();
            QVariantMap e;
            e.insert(QStringLiteral("text"), b.value(QStringLiteral("text")).toString());
            e.insert(QStringLiteral("type"), bt.value(QStringLiteral("@type")).toString());
            e.insert(QStringLiteral("url"), bt.value(QStringLiteral("url")).toString());
            buttons.append(e);
        }
        rows.append(buttons);
    }
    m_botKeyboard = rows;
    m_botKeyboardPlaceholder = markup.value(QStringLiteral("input_field_placeholder")).toString();
    emit botKeyboardChanged();
}

void TelegramClient::pressInlineButton(qint64 messageId, const QString &dataBase64)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("getCallbackQueryAnswer"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), messageId);
    req.insert(QStringLiteral("payload"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("callbackQueryPayloadData")},
        {QStringLiteral("data"), dataBase64}});
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("callbackQueryAnswer"))
            emit callbackAnswerReceived(resp.value(QStringLiteral("text")).toString(),
                                        resp.value(QStringLiteral("show_alert")).toBool());
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("botButton"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::pressBotButton(const QString &text, const QString &type, const QString &url)
{
    if (type == QLatin1String("keyboardButtonTypeText")) {
        sendText(text);
    } else if (type == QLatin1String("keyboardButtonTypeRequestPhoneNumber")) {
        sendContact(myPhone(), myName(), QString());
    } else if (type == QLatin1String("keyboardButtonTypeRequestLocation")) {
        emit botLocationRequested();
    } else if (type == QLatin1String("keyboardButtonTypeWebApp")) {
        // Open the web app URL externally (full getWebAppUrl flow needs a browser session).
        Q_UNUSED(url);
    } else if (type == QLatin1String("keyboardButtonTypeRequestPoll")) {
        // handled by QML (opens NewPollPage)
    }
}

// Telegram rejects photos whose dimensions don't match the uploaded file, and
// requires width + height <= 10000. Camera photos here are 8192x6144, so send
// them with real dimensions after baking EXIF rotation and downscaling.
QString TelegramClient::preparePhoto(const QString &path, int *width, int *height)
{
    if (width)
        *width = 0;
    if (height)
        *height = 0;

    const QFileInfo info(path);
    if (!info.exists() || !info.isFile())
        return path;

    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    const bool rotated = reader.transformation() != QImageIOHandler::TransformationNone;
    const int maxSide = qMax(size.width(), size.height());
    const int minSide = qMin(size.width(), size.height());
    const bool tooLarge = !size.isValid() || maxSide > 2560
            || info.size() > 10LL * 1024 * 1024;
    if (!tooLarge && !rotated) {
        if (width)
            *width = size.width();
        if (height)
            *height = size.height();
        return path;
    }

    // Telegram rejects images with a side ratio above 20:1. Send those as files.
    if (minSide > 0 && maxSide > 20 * minSide)
        return QString();

    if (size.isValid() && maxSide > 0) {
        QSize target = size;
        if (maxSide > 2560)
            target = size.scaled(2560, 2560, Qt::KeepAspectRatio);
        reader.setScaledSize(target);
    }
    QImage image = reader.read();
    if (image.isNull())
        return QString();
    if (qMax(image.width(), image.height()) > 2560)
        image = image.scaled(2560, 2560, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (image.width() <= 0 || image.height() <= 0
            || image.width() + image.height() > 10000)
        return QString();

    if (image.hasAlphaChannel()) {
        QImage opaque(image.size(), QImage::Format_RGB32);
        opaque.fill(Qt::white);
        QPainter painter(&opaque);
        painter.drawImage(0, 0, image);
        painter.end();
        image = opaque;
    }

    const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + QStringLiteral("/outgoing");
    QDir dir(dirPath);
    if (!dir.exists() && !QDir().mkpath(dirPath))
        return QString();

    const QDateTime cutoff = QDateTime::currentDateTime().addDays(-3);
    const QFileInfoList stale = dir.entryInfoList(QStringList() << QStringLiteral("photo-*.jpg"),
                                                  QDir::Files);
    for (const QFileInfo &fi : stale) {
        if (fi.lastModified() < cutoff)
            QFile::remove(fi.absoluteFilePath());
    }

    const QString out = dir.filePath(QStringLiteral("photo-%1-%2.jpg")
            .arg(QDateTime::currentMSecsSinceEpoch()).arg(++m_photoSeq));
    if (!image.save(out, "jpeg", 88))
        return QString();

    if (width)
        *width = image.width();
    if (height)
        *height = image.height();
    return out;
}

void TelegramClient::sendPhoto(const QString &path, const QString &caption)
{
    if (!m_currentChatId)
        return;
    int photoWidth = 0;
    int photoHeight = 0;
    const QString photoPath = preparePhoto(path, &photoWidth, &photoHeight);
    if (photoPath.isEmpty() || photoWidth <= 0 || photoHeight <= 0) {
        sendDocument(path, caption);
        return;
    }
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessagePhoto"));
    content.insert(QStringLiteral("photo"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("inputPhoto")},
        {QStringLiteral("photo"), inputFile(photoPath)},
        {QStringLiteral("width"), photoWidth},
        {QStringLiteral("height"), photoHeight}});
    content.insert(QStringLiteral("caption"), QJsonObject{{QStringLiteral("text"), caption}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendPhoto"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::sendVideo(const QString &path, const QString &caption)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageVideo"));
    content.insert(QStringLiteral("video"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("inputVideo")},
        {QStringLiteral("video"), inputFile(path)},
        {QStringLiteral("supports_streaming"), true}});
    content.insert(QStringLiteral("caption"), QJsonObject{{QStringLiteral("text"), caption}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendVideo"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::sendDocument(const QString &path, const QString &caption)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageDocument"));
    content.insert(QStringLiteral("document"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("inputDocument")},
        {QStringLiteral("document"), inputFile(path)}});
    content.insert(QStringLiteral("caption"), QJsonObject{{QStringLiteral("text"), caption}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendDocument"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::sendAudio(const QString &path, const QString &caption)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageAudio"));
    content.insert(QStringLiteral("audio"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("inputAudio")},
        {QStringLiteral("audio"), inputFile(path)}});
    content.insert(QStringLiteral("caption"), QJsonObject{{QStringLiteral("text"), caption}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendAudio"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::sendVoice(const QString &path, int duration, const QString &waveform)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageVoiceNote"));
    QJsonObject vn;
    vn.insert(QStringLiteral("@type"), QStringLiteral("inputVoiceNote"));
    vn.insert(QStringLiteral("voice_note"), inputFile(path));
    vn.insert(QStringLiteral("duration"), duration);
    vn.insert(QStringLiteral("waveform"), waveform);
    content.insert(QStringLiteral("voice_note"), vn);
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendVoice"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::sendVideoNote(const QString &path, int duration)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageVideoNote"));
    content.insert(QStringLiteral("video_note"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("inputVideoNote")},
        {QStringLiteral("video_note"), inputFile(path)},
        {QStringLiteral("duration"), duration},
        {QStringLiteral("length"), 0}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendVideoNote"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::loadPinnedMessage()
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("getChatPinnedMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    const qint64 requestedChat = m_currentChatId;
    sendRequest(req, [this, requestedChat](const QJsonObject &resp) {
        if (requestedChat != m_currentChatId)
            return;
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, false);
            m_pinnedMessageId = resp.value(QStringLiteral("id")).toVariant().toLongLong();
            m_pinnedMessageText = plainMessageText(resp);
        } else {
            m_pinnedMessageId = 0;
            m_pinnedMessageText.clear();
        }
        emit pinnedMessageChanged();
    }, true);
}

void TelegramClient::openMessageLink(const QString &url)
{
    QJsonObject req = makeRequest(QStringLiteral("getMessageLinkInfo"));
    req.insert(QStringLiteral("url"), url);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("messageLinkInfo")) {
            if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
                emit operationFailed(QStringLiteral("link"), resp.value(QStringLiteral("message")).toString());
            return;
        }
        const qint64 chatId = resp.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        const QJsonObject msg = resp.value(QStringLiteral("message")).toObject();
        const qint64 msgId = msg.isEmpty() ? 0 : msg.value(QStringLiteral("id")).toVariant().toLongLong();
        if (!msg.isEmpty())
            processMessage(msg, false);
        ensureChat(chatId);
        emit chatOpenedFromLink(chatId, msgId);
    });
}

void TelegramClient::copyMessageLink(qint64 messageId)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("getMessageLink"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), messageId);
    req.insert(QStringLiteral("media_timestamp"), 0);
    req.insert(QStringLiteral("checklist_task_id"), 0);
    req.insert(QStringLiteral("poll_option_id"), QString());
    req.insert(QStringLiteral("for_album"), false);
    req.insert(QStringLiteral("in_message_thread"), false);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("messageLink")) {
            copyToClipboard(resp.value(QStringLiteral("link")).toString());
            emit operationOk(QStringLiteral("linkCopied"));
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("link"), resp.value(QStringLiteral("message")).toString());
        }
    }, true);
}

QVariantMap TelegramClient::lottieInfo(const QString &path)
{
    return LottieImageProvider::info(path);
}

QVariantList TelegramClient::waveformValues(const QString &base64)
{
    // TDLib voice-note waveform: base64 of 5-bit samples, LSB first.
    const QByteArray data = QByteArray::fromBase64(base64.toLatin1());
    QVariantList values;
    if (data.isEmpty())
        return values;
    const int totalBits = data.size() * 8;
    for (int bit = 0; bit + 5 <= totalBits; bit += 5) {
        int v = 0;
        for (int b = 0; b < 5; ++b) {
            const int byteIndex = (bit + b) / 8;
            const int bitIndex = (bit + b) % 8;
            v |= ((data.at(byteIndex) >> bitIndex) & 1) << b;
        }
        values.append(v);
    }
    return values;
}

// ---------------------------------------------------------------------------
// Forum topics
// ---------------------------------------------------------------------------

void TelegramClient::loadForumTopics(qint64 chatId)
{
    QJsonObject req = makeRequest(QStringLiteral("getForumTopics"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("query"), QString());
    req.insert(QStringLiteral("offset_date"), 0);
    req.insert(QStringLiteral("offset_message_id"), 0);
    req.insert(QStringLiteral("offset_forum_topic_id"), 0);
    req.insert(QStringLiteral("limit"), 100);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("forumTopics"))
            return;
        const QJsonArray topics = resp.value(QStringLiteral("topics")).toArray();
        QVariantList list;
        for (const QJsonValue &v : topics) {
            const QJsonObject t = v.toObject();
            const QJsonObject info = t.value(QStringLiteral("info")).toObject();
            const int id = info.value(QStringLiteral("forum_topic_id")).toInt();
            m_forumTopics.insert(id, info);
            QVariantMap e;
            e.insert(QStringLiteral("id"), id);
            e.insert(QStringLiteral("name"), info.value(QStringLiteral("name")).toString());
            e.insert(QStringLiteral("iconColor"), info.value(QStringLiteral("icon")).toObject().value(QStringLiteral("color")).toInt());
            const QJsonValue emojiValue = info.value(QStringLiteral("icon")).toObject()
                    .value(QStringLiteral("custom_emoji_id"));
            e.insert(QStringLiteral("iconEmojiId"), emojiValue.isString()
                     ? emojiValue.toString()
                     : QString::number(emojiValue.toVariant().toLongLong()));
            e.insert(QStringLiteral("isClosed"), info.value(QStringLiteral("is_closed")).toBool());
            e.insert(QStringLiteral("isGeneral"), info.value(QStringLiteral("is_general")).toBool());
            e.insert(QStringLiteral("unreadCount"), t.value(QStringLiteral("unread_count")).toInt());
            e.insert(QStringLiteral("isPinned"), t.value(QStringLiteral("is_pinned")).toBool());
            e.insert(QStringLiteral("lastMessageText"), plainMessageText(t.value(QStringLiteral("last_message")).toObject()));
            e.insert(QStringLiteral("order"), t.value(QStringLiteral("order")).toString().toLongLong());
            list.append(e);
        }
        std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value(QStringLiteral("order")).toLongLong() > b.toMap().value(QStringLiteral("order")).toLongLong();
        });
        emit forumTopicsReady(list);
    }, true);
}

void TelegramClient::loadTopicIcon(const QString &emojiId)
{
    if (emojiId.isEmpty() || emojiId == QLatin1String("0"))
        return;
    if (m_topicIconPaths.contains(emojiId)) {
        emit topicIconReady(emojiId, m_topicIconPaths.value(emojiId));
        return;
    }
    if (m_topicIconPending.contains(emojiId))
        return;
    m_topicIconPending.insert(emojiId);
    QJsonObject req = makeRequest(QStringLiteral("getCustomEmojiStickers"));
    req.insert(QStringLiteral("custom_emoji_ids"), QJsonArray{emojiId});
    sendRequest(req, [this, emojiId](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("stickers")) {
            m_topicIconPending.remove(emojiId);
            return;
        }
        const QJsonArray stickers = resp.value(QStringLiteral("stickers")).toArray();
        if (stickers.isEmpty()) {
            m_topicIconPending.remove(emojiId);
            return;
        }
        const QJsonObject sticker = stickers.first().toObject();
        int fid = sticker.value(QStringLiteral("thumbnail")).toObject()
                .value(QStringLiteral("file")).toObject().value(QStringLiteral("id")).toInt();
        if (!fid)
            fid = sticker.value(QStringLiteral("sticker")).toObject()
                    .value(QStringLiteral("id")).toInt();
        if (!fid) {
            m_topicIconPending.remove(emojiId);
            return;
        }
        ensureFileDownloaded(fid, 1);
        const QString path = filePath(fid);
        if (!path.isEmpty()) {
            m_topicIconPaths.insert(emojiId, path);
            m_topicIconPending.remove(emojiId);
            emit topicIconReady(emojiId, path);
        } else {
            m_topicIconFiles.insert(fid, emojiId);
        }
    }, true);
}

void TelegramClient::loadMessageReactions(qint64 chatId, qint64 messageId)
{
    QJsonObject req = makeRequest(QStringLiteral("getMessageAvailableReactions"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("message_id"), messageId);
    req.insert(QStringLiteral("row_size"), 12);
    sendRequest(req, [this, chatId, messageId](const QJsonObject &resp) {
        QVariantList reactions;
        QString reason;
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("availableReactions")) {
            const QJsonObject unavailability = resp.value(QStringLiteral("unavailability_reason")).toObject();
            if (!unavailability.isEmpty())
                reason = unavailability.value(QStringLiteral("@type")).toString();
            auto appendReactions = [&reactions](const QJsonArray &array) {
                for (const QJsonValue &value : array) {
                    const QJsonObject type = value.toObject().value(QStringLiteral("type")).toObject();
                    if (type.value(QStringLiteral("@type")).toString()
                            != QLatin1String("reactionTypeEmoji"))
                        continue;
                    const QString emoji = type.value(QStringLiteral("emoji")).toString();
                    if (!emoji.isEmpty() && !reactions.contains(emoji))
                        reactions.append(emoji);
                }
            };
            appendReactions(resp.value(QStringLiteral("top_reactions")).toArray());
            appendReactions(resp.value(QStringLiteral("recent_reactions")).toArray());
            appendReactions(resp.value(QStringLiteral("popular_reactions")).toArray());
        }
        emit messageReactionsReady(chatId, messageId, reactions, reason);
    }, true);
}

void TelegramClient::createForumTopic(qint64 chatId, const QString &name)
{
    QJsonObject req = makeRequest(QStringLiteral("createForumTopic"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("name"), name);
    req.insert(QStringLiteral("is_name_implicit"), false);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("forumTopicInfo"))
            emit forumTopicCreated(resp.value(QStringLiteral("forum_topic_id")).toInt());
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("createTopic"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::openTopic(int topicId)
{
    if (!m_currentChatId)
        return;
    m_currentTopicId = topicId;
    m_currentTopicName = m_forumTopics.value(topicId).value(QStringLiteral("name")).toString();
    m_hasMoreHistory = true;
    m_historyFilling = false;
    emit historyFillingChanged();
    m_messages.clear();
    m_messages_cache.clear();
    m_autoFill = 0;
    emit currentTopicChanged();
    emit hasMoreHistoryChanged();
    loadHistory(0);
}

void TelegramClient::closeTopic()
{
    if (m_currentTopicId == 0)
        return;
    m_currentTopicId = 0;
    m_currentTopicName.clear();
    m_hasMoreHistory = true;
    m_historyFilling = false;
    emit historyFillingChanged();
    m_messages.clear();
    m_messages_cache.clear();
    m_autoFill = 0;
    emit currentTopicChanged();
    emit hasMoreHistoryChanged();
    loadHistory(0);
}

void TelegramClient::deleteForumTopic(qint64 chatId, int topicId)
{
    QJsonObject req = makeRequest(QStringLiteral("deleteForumTopic"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("forum_topic_id"), topicId);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("topicDeleted"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("deleteTopic"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::renameForumTopic(qint64 chatId, int topicId, const QString &name)
{
    QJsonObject req = makeRequest(QStringLiteral("editForumTopic"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("forum_topic_id"), topicId);
    req.insert(QStringLiteral("name"), name);
    req.insert(QStringLiteral("edit_icon_custom_emoji"), false);
    req.insert(QStringLiteral("icon_custom_emoji_id"), QString());
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("topicRenamed"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("renameTopic"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::pinForumTopic(qint64 chatId, int topicId, bool pin)
{
    QJsonObject req = makeRequest(QStringLiteral("toggleForumTopicIsPinned"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("forum_topic_id"), topicId);
    req.insert(QStringLiteral("is_pinned"), pin);
    sendRequest(req);
}

void TelegramClient::openBotStart(const QString &username, const QString &param)
{
    QString name = username;
    if (name.startsWith(QLatin1Char('@')))
        name = name.mid(1);
    QJsonObject chatReq = makeRequest(QStringLiteral("searchPublicChat"));
    chatReq.insert(QStringLiteral("username"), name);
    sendRequest(chatReq, [this, param](const QJsonObject &chatResp) {
        if (chatResp.value(QStringLiteral("@type")).toString() != QLatin1String("chat"))
            return;
        const qint64 chatId = chatResp.value(QStringLiteral("id")).toVariant().toLongLong();
        processChat(chatResp);
        emit chatCreated(chatId);
        // Send /start (with payload) once the chat is opened by the UI.
        QTimer::singleShot(1500, [this, chatId, param]() {
            if (m_currentChatId != chatId)
                return;
            sendText(param.isEmpty() ? QStringLiteral("/start")
                                     : QStringLiteral("/start ") + param);
        });
    });
}

void TelegramClient::importPhoneContacts(const QVariantList &contacts)
{
    QJsonArray imported;
    for (const QVariant &v : contacts) {
        const QVariantMap c = v.toMap();
        imported.append(QJsonObject{
            {QStringLiteral("phone_number"), c.value(QStringLiteral("phone")).toString()},
            {QStringLiteral("first_name"), c.value(QStringLiteral("firstName")).toString()},
            {QStringLiteral("last_name"), c.value(QStringLiteral("lastName")).toString()}});
    }
    QJsonObject req = makeRequest(QStringLiteral("importContacts"));
    req.insert(QStringLiteral("contacts"), imported);
    sendRequest(req, [this, contacts](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("importedContacts")) {
            const QJsonArray ids = resp.value(QStringLiteral("user_ids")).toArray();
            int added = 0;
            for (int i = 0; i < ids.size() && i < contacts.size(); ++i) {
                const qint64 userId = ids.at(i).toVariant().toLongLong();
                if (userId <= 0)
                    continue;
                const QVariantMap c = contacts.at(i).toMap();
                QJsonObject addReq = makeRequest(QStringLiteral("addContact"));
                addReq.insert(QStringLiteral("user_id"), userId);
                addReq.insert(QStringLiteral("contact"), QJsonObject{
                    {QStringLiteral("phone_number"), c.value(QStringLiteral("phone")).toString()},
                    {QStringLiteral("first_name"), c.value(QStringLiteral("firstName")).toString()},
                    {QStringLiteral("last_name"), c.value(QStringLiteral("lastName")).toString()}});
                addReq.insert(QStringLiteral("share_phone_number"), false);
                sendRequest(addReq);
                ++added;
            }
            loadContacts();
            emit contactsImported(added);
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("importContacts"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::sendAnimation(const QString &path, const QString &caption)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageAnimation"));
    content.insert(QStringLiteral("animation"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("inputAnimation")},
        {QStringLiteral("animation"), inputFile(path)}});
    content.insert(QStringLiteral("caption"), QJsonObject{{QStringLiteral("text"), caption}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendAnimation"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::sendSticker(const QString &fileIdOrPath)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageSticker"));
    content.insert(QStringLiteral("sticker"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("inputSticker")},
        {QStringLiteral("sticker"), inputFile(fileIdOrPath)}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendSticker"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::sendLocation(double lat, double lon)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageLocation"));
    content.insert(QStringLiteral("location"), QJsonObject{
        {QStringLiteral("latitude"), lat},
        {QStringLiteral("longitude"), lon},
        {QStringLiteral("horizontal_accuracy"), 0}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        }
    });
}

void TelegramClient::sendLiveLocation(double lat, double lon, int period)
{
    if (!m_currentChatId)
        return;
    QJsonObject loc;
    loc.insert(QStringLiteral("latitude"), lat);
    loc.insert(QStringLiteral("longitude"), lon);
    loc.insert(QStringLiteral("horizontal_accuracy"), 0);
    QJsonObject live;
    live.insert(QStringLiteral("location"), loc);
    live.insert(QStringLiteral("live_period"), period);
    live.insert(QStringLiteral("heading"), 0);
    live.insert(QStringLiteral("proximity_alert_radius"), 0);
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageLiveLocation"));
    content.insert(QStringLiteral("location"), live);

    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    const int livePeriod = period;
    sendRequest(req, [this, livePeriod](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            const qint64 msgId = resp.value(QStringLiteral("id")).toVariant().toLongLong();
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(msgId);
            m_liveLocationMessageId = msgId;
            m_liveLocationPeriod = livePeriod;
            emit operationOk(QStringLiteral("liveLocationStarted"));
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("liveLocation"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::updateLiveLocation(double lat, double lon)
{
    if (!m_liveLocationMessageId || !m_currentChatId)
        return;
    QJsonObject loc;
    loc.insert(QStringLiteral("latitude"), lat);
    loc.insert(QStringLiteral("longitude"), lon);
    loc.insert(QStringLiteral("horizontal_accuracy"), 0);
    QJsonObject live;
    live.insert(QStringLiteral("location"), loc);
    live.insert(QStringLiteral("live_period"), m_liveLocationPeriod);
    live.insert(QStringLiteral("heading"), 0);
    live.insert(QStringLiteral("proximity_alert_radius"), 0);
    QJsonObject req = makeRequest(QStringLiteral("editMessageLiveLocation"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), m_liveLocationMessageId);
    req.insert(QStringLiteral("location"), live);
    sendRequest(req, nullptr, true);
}

void TelegramClient::stopLiveLocation()
{
    if (!m_liveLocationMessageId || !m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("editMessageLiveLocation"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), m_liveLocationMessageId);
    req.insert(QStringLiteral("location"), QJsonValue::Null);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message"))
            processMessage(resp, false);
        m_liveLocationMessageId = 0;
        m_liveLocationPeriod = 0;
        emit operationOk(QStringLiteral("liveLocationStopped"));
    }, true);
}

void TelegramClient::reactToStory(qint64 chatId, int storyId, const QString &emoji)
{
    QJsonObject req = makeRequest(QStringLiteral("setStoryReaction"));
    req.insert(QStringLiteral("story_poster_chat_id"), chatId);
    req.insert(QStringLiteral("story_id"), storyId);
    req.insert(QStringLiteral("reaction_type"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("reactionTypeEmoji")},
        {QStringLiteral("emoji"), emoji}});
    req.insert(QStringLiteral("update_recent_reactions"), true);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("storyReaction"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("storyReaction"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::sendContact(const QString &phone, const QString &firstName, const QString &lastName)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageContact"));
    content.insert(QStringLiteral("contact"), QJsonObject{
        {QStringLiteral("phone_number"), phone},
        {QStringLiteral("first_name"), firstName},
        {QStringLiteral("last_name"), lastName},
        {QStringLiteral("user_id"), 0}});
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        }
    });
}

void TelegramClient::sendPoll(const QString &question, const QVariantList &options, bool anonymous, bool multipleChoice, bool quiz, int correctOption)
{
    if (!m_currentChatId)
        return;
    QJsonObject content;
    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessagePoll"));
    content.insert(QStringLiteral("question"), QJsonObject{{QStringLiteral("text"), question}});
    QJsonArray opts;
    for (const QVariant &v : options) {
        opts.append(QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("inputPollOption")},
            {QStringLiteral("text"), QJsonObject{{QStringLiteral("text"), v.toString()}}}});
    }
    content.insert(QStringLiteral("options"), opts);
    content.insert(QStringLiteral("is_anonymous"), anonymous);
    content.insert(QStringLiteral("allows_multiple_answers"), multipleChoice);
    if (quiz) {
        content.insert(QStringLiteral("type"), QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("inputPollTypeQuiz")},
            {QStringLiteral("correct_option_ids"), QJsonArray{correctOption}}});
    } else {
        content.insert(QStringLiteral("type"), QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("inputPollTypeRegular")},
            {QStringLiteral("allow_adding_options"), false}});
    }
    QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_content"), content);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendPoll"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::sendAlbum(const QVariantList &paths, const QString &caption)
{
    if (!m_currentChatId || paths.isEmpty())
        return;
    QJsonArray contents;
    QStringList documents;
    QString singlePath;
    for (int i = 0; i < paths.size(); ++i) {
        const QString original = paths.at(i).toString();
        int photoWidth = 0;
        int photoHeight = 0;
        const QString prepared = preparePhoto(original, &photoWidth, &photoHeight);
        if (prepared.isEmpty() || photoWidth <= 0 || photoHeight <= 0) {
            documents.append(original);
            continue;
        }
        QJsonObject content;
        content.insert(QStringLiteral("@type"), QStringLiteral("inputMessagePhoto"));
        content.insert(QStringLiteral("photo"), QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("inputPhoto")},
            {QStringLiteral("photo"), inputFile(prepared)},
            {QStringLiteral("width"), photoWidth},
            {QStringLiteral("height"), photoHeight}});
        content.insert(QStringLiteral("caption"), QJsonObject{
            {QStringLiteral("text"), contents.isEmpty() ? caption : QString()}});
        contents.append(content);
        singlePath = prepared;
    }
    if (contents.isEmpty()) {
        for (const QString &doc : documents)
            sendDocument(doc, QString());
        return;
    }
    if (contents.size() == 1) {
        sendPhoto(singlePath, caption);
        for (const QString &doc : documents)
            sendDocument(doc, QString());
        return;
    }
    QJsonObject req = makeRequest(QStringLiteral("sendMessageAlbum"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("input_message_contents"), contents);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("messages")) {
            const QJsonArray msgs = resp.value(QStringLiteral("messages")).toArray();
            for (const QJsonValue &v : msgs) {
                const QJsonObject m = v.toObject();
                processMessage(m, true);
                if (m.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                    m_messages.addNewMessage(m.value(QStringLiteral("id")).toVariant().toLongLong());
            }
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("sendAlbum"), resp.value(QStringLiteral("message")).toString());
        }
    });
    for (const QString &doc : documents)
        sendDocument(doc, QString());
}

void TelegramClient::loadScheduledMessages()
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("getChatScheduledMessages"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("messages"))
            return;
        const QJsonArray msgs = resp.value(QStringLiteral("messages")).toArray();
        QVector<qint64> ids;
        for (const QJsonValue &v : msgs) {
            const QJsonObject m = v.toObject();
            processMessage(m, false);
            ids.append(m.value(QStringLiteral("id")).toVariant().toLongLong());
        }
        m_scheduledMessages.setMessages(ids);
        emit scheduledMessagesLoaded();
    });
}

void TelegramClient::sendScheduledNow(qint64 messageId)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("editMessageSchedulingState"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), messageId);
    req.insert(QStringLiteral("scheduling_state"), QJsonValue::Null);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            loadScheduledMessages();
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("scheduled"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::getPrivacySetting(const QString &setting)
{
    QJsonObject req = makeRequest(QStringLiteral("getUserPrivacySettingRules"));
    req.insert(QStringLiteral("setting"), QJsonObject{{QStringLiteral("@type"), setting}});
    sendRequest(req, [this, setting](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("userPrivacySettingRules"))
            return;
        const QJsonArray rules = resp.value(QStringLiteral("rules")).toArray();
        int level = 0; // 0 everyone, 1 contacts, 2 nobody
        if (!rules.isEmpty()) {
            const QString rt = rules.first().toObject().value(QStringLiteral("@type")).toString();
            if (rt == QLatin1String("userPrivacySettingRuleAllowContacts"))
                level = 1;
            else if (rt == QLatin1String("userPrivacySettingRuleRestrictAll"))
                level = 2;
        }
        emit privacySettingReady(setting, level);
    });
}

void TelegramClient::setPrivacySetting(const QString &setting, int level)
{
    QString ruleType = QStringLiteral("userPrivacySettingRuleAllowAll");
    if (level == 1) ruleType = QStringLiteral("userPrivacySettingRuleAllowContacts");
    else if (level == 2) ruleType = QStringLiteral("userPrivacySettingRuleRestrictAll");
    QJsonObject req = makeRequest(QStringLiteral("setUserPrivacySettingRules"));
    req.insert(QStringLiteral("setting"), QJsonObject{{QStringLiteral("@type"), setting}});
    req.insert(QStringLiteral("rules"), QJsonObject{
        {QStringLiteral("rules"), QJsonArray{QJsonObject{{QStringLiteral("@type"), ruleType}}}}});
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("privacy"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::searchInlineResults(const QString &botUsername, const QString &query)
{
    QString name = botUsername;
    if (name.startsWith(QLatin1Char('@')))
        name = name.mid(1);
    QJsonObject chatReq = makeRequest(QStringLiteral("searchPublicChat"));
    chatReq.insert(QStringLiteral("username"), name);
    sendRequest(chatReq, [this, query](const QJsonObject &chatResp) {
        if (chatResp.value(QStringLiteral("@type")).toString() != QLatin1String("chat"))
            return;
        const QJsonObject type = chatResp.value(QStringLiteral("type")).toObject();
        if (type.value(QStringLiteral("@type")).toString() != QLatin1String("chatTypePrivate"))
            return;
        const qint64 botId = type.value(QStringLiteral("user_id")).toVariant().toLongLong();
        QJsonObject req = makeRequest(QStringLiteral("getInlineQueryResults"));
        req.insert(QStringLiteral("bot_user_id"), botId);
        req.insert(QStringLiteral("chat_id"), m_currentChatId);
        req.insert(QStringLiteral("query"), query);
        req.insert(QStringLiteral("offset"), QString());
        sendRequest(req, [this](const QJsonObject &resp) {
            if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("inlineQueryResults"))
                return;
            const QString queryId = resp.value(QStringLiteral("inline_query_id")).toString();
            const QJsonArray results = resp.value(QStringLiteral("results")).toArray();
            QVariantList list;
            for (const QJsonValue &v : results) {
                const QJsonObject r = v.toObject();
                QVariantMap e;
                e.insert(QStringLiteral("id"), r.value(QStringLiteral("id")).toString());
                e.insert(QStringLiteral("type"), r.value(QStringLiteral("@type")).toString());
                e.insert(QStringLiteral("title"), r.value(QStringLiteral("title")).toString());
                e.insert(QStringLiteral("description"), r.value(QStringLiteral("description")).toString());
                int fid = r.value(QStringLiteral("thumbnail")).toObject().value(QStringLiteral("file")).toObject().value(QStringLiteral("id")).toInt();
                if (!fid) {
                    const QJsonArray sizes = r.value(QStringLiteral("photo")).toObject().value(QStringLiteral("sizes")).toArray();
                    if (!sizes.isEmpty())
                        fid = sizes.first().toObject().value(QStringLiteral("photo")).toObject().value(QStringLiteral("id")).toInt();
                }
                if (fid) {
                    ensureFileDownloaded(fid, 2);
                    e.insert(QStringLiteral("thumbPath"), filePath(fid));
                } else {
                    e.insert(QStringLiteral("thumbPath"), QString());
                }
                list.append(e);
            }
            emit inlineResultsReady(queryId, list);
        });
    });
}

void TelegramClient::sendInlineResult(const QString &queryId, const QString &resultId)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("sendInlineQueryResultMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("query_id"), queryId);
    req.insert(QStringLiteral("result_id"), resultId);
    req.insert(QStringLiteral("hide_via_bot"), false);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message")) {
            processMessage(resp, true);
            if (resp.value(QStringLiteral("chat_id")).toVariant().toLongLong() == m_currentChatId)
                m_messages.addNewMessage(resp.value(QStringLiteral("id")).toVariant().toLongLong());
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("inline"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::submitEmail(const QString &email)
{
    clearError();
    QJsonObject req = makeRequest(QStringLiteral("setAuthenticationEmailAddress"));
    req.insert(QStringLiteral("email_address"), email);
    sendRequest(req);
}

void TelegramClient::submitEmailCode(const QString &code)
{
    clearError();
    QJsonObject req = makeRequest(QStringLiteral("checkAuthenticationEmailCode"));
    req.insert(QStringLiteral("code"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("emailAddressAuthenticationCode")},
        {QStringLiteral("code"), code}});
    sendRequest(req);
}

void TelegramClient::deleteAccount(const QString &reason, const QString &password)
{
    QJsonObject req = makeRequest(QStringLiteral("deleteAccount"));
    req.insert(QStringLiteral("reason"), reason);
    req.insert(QStringLiteral("password"), password);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("deleteAccount"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::editMessageText(qint64 messageId, const QString &text)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("editMessageText"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), messageId);
    req.insert(QStringLiteral("input_message_content"), inputMessageText(text));
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("message"))
            processMessage(resp, false);
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("editMessage"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::deleteMessages(const QVariantList &messageIds, bool revoke)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("deleteMessages"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    QJsonArray ids;
    QVector<qint64> numericIds;
    for (const QVariant &v : messageIds) {
        const qint64 id = v.toLongLong();
        if (id <= 0)
            continue;
        ids.append(id);
        numericIds.append(id);
    }
    if (ids.isEmpty())
        return;
    req.insert(QStringLiteral("message_ids"), ids);
    req.insert(QStringLiteral("revoke"), revoke);
    sendRequest(req, [this, numericIds](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok")) {
            // Remove immediately; updateDeleteMessages may arrive later.
            for (const qint64 id : numericIds)
                m_messages_cache.remove(id);
            m_messages.removeMessages(numericIds);
            emit operationOk(QStringLiteral("deleteMessages"));
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("deleteMessages"),
                                 resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::forwardMessages(qint64 fromChatId, const QVariantList &messageIds, qint64 toChatId)
{
    QJsonObject req = makeRequest(QStringLiteral("forwardMessages"));
    req.insert(QStringLiteral("chat_id"), toChatId);
    req.insert(QStringLiteral("from_chat_id"), fromChatId);
    QJsonArray ids;
    for (const QVariant &v : messageIds)
        ids.append(v.toLongLong());
    req.insert(QStringLiteral("message_ids"), ids);
    req.insert(QStringLiteral("options"), sendOptions());
    req.insert(QStringLiteral("send_copy"), false);
    req.insert(QStringLiteral("remove_caption"), false);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("messages"))
            emit operationOk(QStringLiteral("forward"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("forward"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::pinMessage(qint64 messageId, bool pin)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(pin ? QStringLiteral("pinChatMessage") : QStringLiteral("unpinChatMessage"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), messageId);
    if (pin) {
        req.insert(QStringLiteral("disable_notification"), false);
        req.insert(QStringLiteral("only_for_self"), false);
    }
    sendRequest(req);
}

void TelegramClient::downloadFile(int fileId)
{
    if (!fileId)
        return;
    m_downloadingFiles.remove(fileId);
    QJsonObject req = makeRequest(QStringLiteral("downloadFile"));
    req.insert(QStringLiteral("file_id"), fileId);
    req.insert(QStringLiteral("priority"), 32);
    req.insert(QStringLiteral("offset"), 0);
    req.insert(QStringLiteral("limit"), 0);
    req.insert(QStringLiteral("synchronous"), false);
    sendRequest(req, [this, fileId](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("file"))
            processFile(resp);
        else
            m_downloadingFiles.remove(fileId);
    });
}

void TelegramClient::cancelDownload(int fileId)
{
    QJsonObject req = makeRequest(QStringLiteral("cancelDownloadFile"));
    req.insert(QStringLiteral("file_id"), fileId);
    req.insert(QStringLiteral("only_if_pending"), false);
    sendRequest(req);
    m_downloadingFiles.remove(fileId);
}

void TelegramClient::addReaction(qint64 messageId, const QString &emoji)
{
    if (!m_currentChatId || emoji.isEmpty())
        return;

    // Telegram expects the base emoji without the U+FE0F variation selector.
    QString reaction = emoji;
    reaction.remove(QChar(0xFE0F));

    // Tapping the reaction already chosen by the user removes it.
    bool chosen = false;
    const QJsonObject msg = m_messages_cache.value(messageId);
    const QJsonArray current = msg.value(QStringLiteral("interaction_info")).toObject()
            .value(QStringLiteral("reactions")).toObject()
            .value(QStringLiteral("reactions")).toArray();
    for (const QJsonValue &v : current) {
        const QJsonObject r = v.toObject();
        const QJsonObject type = r.value(QStringLiteral("type")).toObject();
        if (r.value(QStringLiteral("is_chosen")).toBool()
                && type.value(QStringLiteral("@type")).toString() == QLatin1String("reactionTypeEmoji")
                && type.value(QStringLiteral("emoji")).toString() == reaction) {
            chosen = true;
            break;
        }
    }

    const QString method = chosen ? QStringLiteral("removeMessageReaction")
                                  : QStringLiteral("addMessageReaction");
    QJsonObject req = makeRequest(method);
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), messageId);
    req.insert(QStringLiteral("reaction_type"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("reactionTypeEmoji")},
        {QStringLiteral("emoji"), reaction}});
    if (!chosen) {
        req.insert(QStringLiteral("is_big"), false);
        req.insert(QStringLiteral("update_recent_reactions"), true);
    }
    sendRequest(req, [this, method, reaction](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            const QString error = resp.value(QStringLiteral("message")).toString();
            qWarning() << "reaction" << method << reaction << "failed:" << error;
            emit operationFailed(QStringLiteral("reaction"), error);
        } else {
            emit operationOk(method == QLatin1String("removeMessageReaction")
                             ? QStringLiteral("reactionRemoved") : QStringLiteral("reactionAdded"));
        }
    });
}

void TelegramClient::votePoll(qint64 messageId, const QVariantList &optionIds)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("setPollAnswer"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), messageId);
    QJsonArray ids;
    for (const QVariant &v : optionIds)
        ids.append(v.toInt());
    req.insert(QStringLiteral("option_ids"), ids);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("votePoll"),
                                 resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::stopPoll(qint64 messageId)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("stopPoll"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("message_id"), messageId);
    sendRequest(req);
}

void TelegramClient::reportChat(qint64 chatId, const QString &reason)
{
    QJsonObject req = makeRequest(QStringLiteral("reportChat"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("option_id"), QString());
    req.insert(QStringLiteral("message_ids"), QJsonArray());
    req.insert(QStringLiteral("text"), reason);
    sendRequest(req, [this](const QJsonObject &resp) {
        const QString t = resp.value(QStringLiteral("@type")).toString();
        if (t.startsWith(QLatin1String("reportChatResult")))
            emit operationOk(QStringLiteral("report"));
        else if (t == QLatin1String("error"))
            emit operationFailed(QStringLiteral("report"), resp.value(QStringLiteral("message")).toString());
    });
}

// ---------------------------------------------------------------------------
// Search
// ---------------------------------------------------------------------------

void TelegramClient::search(const QString &query)
{
    if (query.trimmed().isEmpty()) {
        clearSearch();
        return;
    }
    // Local chats + contacts
    QJsonObject req = makeRequest(QStringLiteral("searchChats"));
    req.insert(QStringLiteral("query"), query);
    req.insert(QStringLiteral("limit"), 30);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("chats")) {
            const QJsonArray ids = resp.value(QStringLiteral("chat_ids")).toArray();
            QVector<qint64> chatIds;
            for (const QJsonValue &v : ids) {
                const qint64 id = v.toVariant().toLongLong();
                chatIds.append(id);
                ensureChat(id);
            }
            m_searchChats.resetChats(chatIds);
        }
    });
    QJsonObject creq = makeRequest(QStringLiteral("searchContacts"));
    creq.insert(QStringLiteral("query"), query);
    creq.insert(QStringLiteral("limit"), 30);
    sendRequest(creq, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("users")) {
            const QJsonArray ids = resp.value(QStringLiteral("user_ids")).toArray();
            QVector<qint64> userIds;
            for (const QJsonValue &v : ids) {
                const qint64 id = v.toVariant().toLongLong();
                userIds.append(id);
                ensureUser(id);
            }
            m_searchUsers.setUsers(userIds);
            emit searchCompleted();
        }
    });
    // Global message search
    QJsonObject mreq = makeRequest(QStringLiteral("searchMessages"));
    mreq.insert(QStringLiteral("query"), query);
    mreq.insert(QStringLiteral("offset"), QString());
    mreq.insert(QStringLiteral("limit"), 30);
    mreq.insert(QStringLiteral("filter"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("searchMessagesFilterEmpty")}});
    mreq.insert(QStringLiteral("min_date"), 0);
    mreq.insert(QStringLiteral("max_date"), 0);
    sendRequest(mreq, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("foundMessages")) {
            const QJsonArray msgs = resp.value(QStringLiteral("messages")).toArray();
            QVector<qint64> ids;
            for (const QJsonValue &v : msgs) {
                const QJsonObject m = v.toObject();
                processMessage(m, false);
                ensureChat(m.value(QStringLiteral("chat_id")).toVariant().toLongLong());
                ids.append(m.value(QStringLiteral("id")).toVariant().toLongLong());
            }
            m_searchMessages.setMessages(ids);
        }
    });
}

void TelegramClient::searchInChat(const QString &query)
{
    searchInChatFiltered(query, QStringLiteral("searchMessagesFilterEmpty"));
}

void TelegramClient::searchInChatFiltered(const QString &query, const QString &filter)
{
    if (!m_currentChatId)
        return;
    if (query.trimmed().isEmpty() && filter == QLatin1String("searchMessagesFilterEmpty")) {
        m_searchMessages.clear();
        return;
    }
    QJsonObject req = makeRequest(QStringLiteral("searchChatMessages"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("query"), query);
    req.insert(QStringLiteral("from_message_id"), 0);
    req.insert(QStringLiteral("offset"), 0);
    req.insert(QStringLiteral("limit"), 50);
    req.insert(QStringLiteral("filter"), QJsonObject{{QStringLiteral("@type"), filter}});
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("foundChatMessages")) {
            const QJsonArray msgs = resp.value(QStringLiteral("messages")).toArray();
            QVector<qint64> ids;
            for (const QJsonValue &v : msgs) {
                const QJsonObject m = v.toObject();
                processMessage(m, false);
                ids.append(m.value(QStringLiteral("id")).toVariant().toLongLong());
            }
            m_searchMessages.setMessages(ids);
            emit searchCompleted();
        }
    });
}

void TelegramClient::jumpToMessage(qint64 messageId)
{
    if (!m_currentChatId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("getChatHistory"));
    req.insert(QStringLiteral("chat_id"), m_currentChatId);
    req.insert(QStringLiteral("from_message_id"), messageId);
    req.insert(QStringLiteral("offset"), -25);
    req.insert(QStringLiteral("limit"), 50);
    req.insert(QStringLiteral("only_local"), false);
    const qint64 requestedChat = m_currentChatId;
    sendRequest(req, [this, requestedChat](const QJsonObject &resp) {
        if (requestedChat != m_currentChatId)
            return;
        if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("messages"))
            return;
        const QJsonArray msgs = resp.value(QStringLiteral("messages")).toArray();
        QVector<qint64> ids;
        for (const QJsonValue &v : msgs) {
            const QJsonObject m = v.toObject();
            processMessage(m, false);
            ids.append(m.value(QStringLiteral("id")).toVariant().toLongLong());
        }
        m_messages.setMessages(ids);
        m_hasMoreHistory = true;
        emit hasMoreHistoryChanged();
    });
}

void TelegramClient::searchPublicChat(const QString &username)
{
    QString name = username.trimmed();
    if (name.startsWith(QLatin1Char('@')))
        name = name.mid(1);
    if (name.startsWith(QLatin1String("https://t.me/")))
        name = name.mid(13);
    if (name.isEmpty())
        return;
    QJsonObject req = makeRequest(QStringLiteral("searchPublicChat"));
    req.insert(QStringLiteral("username"), name);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("chat")) {
            processChat(resp);
            const qint64 chatId = resp.value(QStringLiteral("id")).toVariant().toLongLong();
            QVector<qint64> ids;
            ids.append(chatId);
            m_searchChats.resetChats(ids);
            emit searchCompleted();
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("searchPublicChat"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::clearSearch()
{
    m_searchChats.resetChats(QVector<qint64>());
    m_searchUsers.clear();
    m_searchMessages.clear();
}

// ---------------------------------------------------------------------------
// Contacts
// ---------------------------------------------------------------------------

void TelegramClient::loadContacts()
{
    sendRequest(makeRequest(QStringLiteral("getContacts")), [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("users")) {
            const QJsonArray ids = resp.value(QStringLiteral("user_ids")).toArray();
            m_contactIds.clear();
            for (const QJsonValue &v : ids) {
                const qint64 id = v.toVariant().toLongLong();
                m_contactIds.append(id);
                ensureUser(id);
            }
            m_contacts.setUsers(m_contactIds);
            emit contactsLoaded();
        }
    });
}

void TelegramClient::addContact(const QString &phone, const QString &firstName, const QString &lastName)
{
    QJsonObject imported;
    imported.insert(QStringLiteral("phone_number"), phone);
    imported.insert(QStringLiteral("first_name"), firstName);
    imported.insert(QStringLiteral("last_name"), lastName);
    QJsonObject ireq = makeRequest(QStringLiteral("importContacts"));
    ireq.insert(QStringLiteral("contacts"), QJsonArray{imported});
    sendRequest(ireq, [this, phone, firstName, lastName](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("importedContacts")) {
            const QJsonArray ids = resp.value(QStringLiteral("user_ids")).toArray();
            if (!ids.isEmpty()) {
                const qint64 userId = ids.first().toVariant().toLongLong();
                if (userId > 0) {
                    QJsonObject req = makeRequest(QStringLiteral("addContact"));
                    req.insert(QStringLiteral("user_id"), userId);
                    req.insert(QStringLiteral("contact"), QJsonObject{
                        {QStringLiteral("phone_number"), phone},
                        {QStringLiteral("first_name"), firstName},
                        {QStringLiteral("last_name"), lastName}});
                    req.insert(QStringLiteral("share_phone_number"), true);
                    sendRequest(req, [this](const QJsonObject &r2) {
                        if (r2.value(QStringLiteral("@type")).toString() == QLatin1String("ok")) {
                            loadContacts();
                            emit operationOk(QStringLiteral("addContact"));
                        } else if (r2.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
                            emit operationFailed(QStringLiteral("addContact"), r2.value(QStringLiteral("message")).toString());
                        }
                    });
                    return;
                }
            }
            emit operationFailed(QStringLiteral("addContact"), QStringLiteral("El número no tiene cuenta de Telegram"));
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("addContact"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::removeContact(qint64 userId)
{
    QJsonObject req = makeRequest(QStringLiteral("removeContacts"));
    req.insert(QStringLiteral("user_ids"), QJsonArray{userId});
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            loadContacts();
    });
}

void TelegramClient::openUserProfile(qint64 userId)
{
    ensureUser(userId);
    QJsonObject req = makeRequest(QStringLiteral("getUserFullInfo"));
    req.insert(QStringLiteral("user_id"), userId);
    sendRequest(req, [this, userId](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("userFullInfo")) {
            m_fullInfoCache.insert(userId, resp);
            emit fullInfoReady(userId, resp.toVariantMap());
        }
    });
}

void TelegramClient::blockUser(qint64 userId, bool block)
{
    QJsonObject req = makeRequest(QStringLiteral("setMessageSenderBlockList"));
    req.insert(QStringLiteral("sender_id"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("messageSenderUser")},
        {QStringLiteral("user_id"), userId}});
    if (block)
        req.insert(QStringLiteral("block_list"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("blockListMain")}});
    else
        req.insert(QStringLiteral("block_list"), QJsonValue::Null);
    sendRequest(req);
}

// ---------------------------------------------------------------------------
// Profile & settings
// ---------------------------------------------------------------------------

void TelegramClient::setName(const QString &firstName, const QString &lastName)
{
    QJsonObject req = makeRequest(QStringLiteral("setName"));
    req.insert(QStringLiteral("first_name"), firstName);
    req.insert(QStringLiteral("last_name"), lastName);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok")) {
            sendRequest(makeRequest(QStringLiteral("getMe")), [this](const QJsonObject &me) {
                if (me.value(QStringLiteral("@type")).toString() == QLatin1String("user"))
                    processUser(me);
            });
            emit operationOk(QStringLiteral("setName"));
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("setName"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::setBio(const QString &bio)
{
    QJsonObject req = makeRequest(QStringLiteral("setBio"));
    req.insert(QStringLiteral("bio"), bio);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("setBio"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("setBio"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::setUsername(const QString &username)
{
    QJsonObject req = makeRequest(QStringLiteral("setUsername"));
    req.insert(QStringLiteral("username"), username);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok")) {
            sendRequest(makeRequest(QStringLiteral("getMe")), [this](const QJsonObject &me) {
                if (me.value(QStringLiteral("@type")).toString() == QLatin1String("user"))
                    processUser(me);
            });
            emit operationOk(QStringLiteral("setUsername"));
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            emit operationFailed(QStringLiteral("setUsername"), resp.value(QStringLiteral("message")).toString());
        }
    });
}

void TelegramClient::setProfilePhoto(const QString &path)
{
    QJsonObject req = makeRequest(QStringLiteral("setProfilePhoto"));
    req.insert(QStringLiteral("photo"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("inputChatPhotoStatic")},
        {QStringLiteral("photo"), inputFile(path)}});
    req.insert(QStringLiteral("is_public"), true);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("setProfilePhoto"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("setProfilePhoto"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::setPhoneNumber(const QString &phone)
{
    QJsonObject req = makeRequest(QStringLiteral("sendPhoneNumberCode"));
    req.insert(QStringLiteral("phone_number"), phone);
    req.insert(QStringLiteral("type"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("phoneNumberCodeTypeChange")}});
    sendRequest(req, [this](const QJsonObject &resp) {
        const QString t = resp.value(QStringLiteral("@type")).toString();
        if (t == QLatin1String("authenticationCodeInfo"))
            emit operationOk(QStringLiteral("phoneNumberCodeSent"));
        else if (t == QLatin1String("error"))
            emit operationFailed(QStringLiteral("setPhoneNumber"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::setPassword(const QString &oldPassword, const QString &newPassword, const QString &hint)
{
    QJsonObject req = makeRequest(QStringLiteral("setPassword"));
    req.insert(QStringLiteral("old_password"), oldPassword);
    req.insert(QStringLiteral("new_password"), newPassword);
    req.insert(QStringLiteral("new_hint"), hint);
    req.insert(QStringLiteral("set_recovery_email_address"), false);
    req.insert(QStringLiteral("new_recovery_email_address"), QString());
    sendRequest(req, [this](const QJsonObject &resp) {
        const QString t = resp.value(QStringLiteral("@type")).toString();
        if (t == QLatin1String("passwordState"))
            emit operationOk(QStringLiteral("setPassword"));
        else if (t == QLatin1String("error"))
            emit operationFailed(QStringLiteral("setPassword"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::checkPhoneChangeCode(const QString &code)
{
    QJsonObject req = makeRequest(QStringLiteral("checkPhoneNumberCode"));
    req.insert(QStringLiteral("code"), code);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("setPhoneNumber"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("setPhoneNumber"), resp.value(QStringLiteral("message")).toString());
    });
}

QVariantMap TelegramClient::activeSessions()
{
    sendRequest(makeRequest(QStringLiteral("getActiveSessions")), [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("sessions"))
            emit sessionsReady(resp.toVariantMap());
    });
    return QVariantMap();
}

void TelegramClient::terminateSession(qint64 sessionId)
{
    QJsonObject req = makeRequest(QStringLiteral("terminateSession"));
    req.insert(QStringLiteral("session_id"), QString::number(sessionId));
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            activeSessions();
    });
}

void TelegramClient::terminateOtherSessions()
{
    sendRequest(makeRequest(QStringLiteral("terminateAllOtherSessions")), [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            activeSessions();
    });
}

QVariantMap TelegramClient::storageStatistics()
{
    QJsonObject req = makeRequest(QStringLiteral("getStorageStatistics"));
    req.insert(QStringLiteral("chat_limit"), 50);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("storageStatistics"))
            emit storageReady(resp.toVariantMap());
    });
    return QVariantMap();
}

void TelegramClient::optimizeStorage()
{
    QJsonObject req = makeRequest(QStringLiteral("optimizeStorage"));
    req.insert(QStringLiteral("size"), 0);
    req.insert(QStringLiteral("ttl"), 0);
    req.insert(QStringLiteral("count"), 0);
    req.insert(QStringLiteral("immunity_delay"), 60);
    req.insert(QStringLiteral("file_types"), QJsonArray());
    req.insert(QStringLiteral("chat_ids"), QJsonArray());
    req.insert(QStringLiteral("exclude_chat_ids"), QJsonArray());
    req.insert(QStringLiteral("return_deleted_file_statistics"), false);
    req.insert(QStringLiteral("chat_limit"), 50);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("storageStatistics"))
            emit storageReady(resp.toVariantMap());
    });
}

void TelegramClient::setOptionBool(const QString &name, bool value)
{
    QJsonObject req = makeRequest(QStringLiteral("setOption"));
    req.insert(QStringLiteral("name"), name);
    req.insert(QStringLiteral("value"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("optionValueBoolean")},
        {QStringLiteral("value"), value}});
    sendRequest(req);
}

void TelegramClient::setOptionString(const QString &name, const QString &value)
{
    QJsonObject req = makeRequest(QStringLiteral("setOption"));
    req.insert(QStringLiteral("name"), name);
    req.insert(QStringLiteral("value"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("optionValueString")},
        {QStringLiteral("value"), value}});
    sendRequest(req);
}

QString TelegramClient::optionString(const QString &name)
{
    const QJsonObject v = m_options.value(name);
    return v.value(QStringLiteral("value")).toString();
}

void TelegramClient::setLocalApiCredentials(const QString &apiId, const QString &apiHash)
{
    QSettings s(settingsPath(), QSettings::IniFormat);
    s.setValue(QStringLiteral("api_id"), apiId.toInt());
    s.setValue(QStringLiteral("api_hash"), apiHash);
    s.sync();
    emit operationOk(QStringLiteral("apiCredentials"));
}

QString TelegramClient::localApiId() const
{
    QSettings s(settingsPath(), QSettings::IniFormat);
    return QString::number(s.value(QStringLiteral("api_id"), kDefaultApiId).toInt());
}

QString TelegramClient::localApiHash() const
{
    QSettings s(settingsPath(), QSettings::IniFormat);
    return s.value(QStringLiteral("api_hash"), QString::fromLatin1(kDefaultApiHash)).toString();
}

void TelegramClient::clearTdlibData()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (m_selfTest)
        base += QStringLiteral("/selftest");
    if (m_accountIndex > 0)
        base += QStringLiteral("/account-%1").arg(m_accountIndex);
    QDir(base + QStringLiteral("/tdlib-db")).removeRecursively();
    QDir(base + QStringLiteral("/tdlib-files")).removeRecursively();
    qInfo() << "TDLib data cleared (API credentials changed)";
}

void TelegramClient::ensureCredentialsFresh()
{
    // TDLib binds the database to the api_id used at creation. If the user
    // entered new API credentials, start from a clean database (there is no
    // usable session with different credentials anyway).
    QSettings s(settingsPath(), QSettings::IniFormat);
    const QString apiId = QString::number(s.value(QStringLiteral("api_id"), kDefaultApiId).toInt());
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (m_selfTest)
        base += QStringLiteral("/selftest");
    if (m_accountIndex > 0)
        base += QStringLiteral("/account-%1").arg(m_accountIndex);
    QDir().mkpath(base);
    const QString markerPath = base + QStringLiteral("/tdlib-api-id.txt");
    QFile marker(markerPath);
    QString stored;
    if (marker.open(QIODevice::ReadOnly)) {
        stored = QString::fromUtf8(marker.readAll()).trimmed();
        marker.close();
    }
    if (!stored.isEmpty() && stored != apiId) {
        clearTdlibData();
        m_chats.clear();
        m_users.clear();
        m_myId = 0;
        m_authState.clear();
    } else if (stored.isEmpty()) {
        // Database predating the api_id marker: recreate it (no session yet
        // in a fresh install) so it is bound to the current credentials.
        QDir dbDir(base + QStringLiteral("/tdlib-db"));
        if (dbDir.exists() && !dbDir.entryList(QDir::Files | QDir::NoDotAndDotDot).isEmpty()) {
            clearTdlibData();
            m_chats.clear();
            m_users.clear();
            m_myId = 0;
            m_authState.clear();
        }
    }
    if (marker.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        marker.write(apiId.toUtf8());
        marker.close();
    }
}

QString TelegramClient::callUserName() const
{
    if (!m_callUserId)
        return QString();
    const QString name = userDisplayName(m_callUserId);
    return name.isEmpty() ? QStringLiteral("Usuario %1").arg(m_callUserId) : name;
}

static QJsonObject callProtocol()
{
    QJsonObject p;
    p.insert(QStringLiteral("udp_p2p"), true);
    p.insert(QStringLiteral("udp_reflector"), true);
    p.insert(QStringLiteral("min_layer"), 65);
    p.insert(QStringLiteral("max_layer"), 92);
    p.insert(QStringLiteral("library_versions"), QJsonArray{QStringLiteral("12.0.0")});
    return p;
}

QString TelegramClient::callUserPhotoPath()
{
    return m_callUserId ? userPhotoPath(m_callUserId) : QString();
}

void TelegramClient::startCall(qint64 userId, bool isVideo)
{
    QJsonObject req = makeRequest(QStringLiteral("createCall"));
    req.insert(QStringLiteral("user_id"), userId);
    req.insert(QStringLiteral("protocol"), callProtocol());
    req.insert(QStringLiteral("is_video"), isVideo);
    sendRequest(req, [this, userId, isVideo](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("callId")) {
            m_callId = resp.value(QStringLiteral("id")).toInt();
            m_callUserId = userId;
            m_callIsVideo = isVideo;
            m_callIsOutgoing = true;
            m_callState = QStringLiteral("pending");
            m_callEmojis.clear();
            m_callError.clear();
            qInfo() << "call started" << m_callId << userId << "video" << isVideo;
            emit callChanged();
        } else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            m_callError = resp.value(QStringLiteral("message")).toString();
            emit operationFailed(QStringLiteral("call"), m_callError);
            emit callChanged();
        }
    });
}

void TelegramClient::acceptCall()
{
    if (!m_callId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("acceptCall"));
    req.insert(QStringLiteral("call_id"), m_callId);
    req.insert(QStringLiteral("protocol"), callProtocol());
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error")) {
            m_callError = resp.value(QStringLiteral("message")).toString();
            emit callChanged();
        }
    });
}

void TelegramClient::discardCall()
{
    if (!m_callId)
        return;
    QJsonObject req = makeRequest(QStringLiteral("discardCall"));
    req.insert(QStringLiteral("call_id"), m_callId);
    req.insert(QStringLiteral("is_disconnected"), false);
    req.insert(QStringLiteral("invite_link"), QString());
    req.insert(QStringLiteral("duration"), 0);
    req.insert(QStringLiteral("is_video"), m_callIsVideo);
    req.insert(QStringLiteral("connection_id"), QStringLiteral("0"));
    sendRequest(req, nullptr, true);
    m_callState = QStringLiteral("discarded");
    emit callChanged();
    emit callFinished();
}

void TelegramClient::clearCall()
{
    m_callId = 0;
    m_callState.clear();
    m_callUserId = 0;
    m_callUserName.clear();
    m_callIsVideo = false;
    m_callIsOutgoing = false;
    m_callEmojis.clear();
    m_callError.clear();
    emit callChanged();
}

void TelegramClient::testNotification()
{
    if (m_proxyMode) {
        static_cast<DBusTdJsonClient*>(m_td)->testNotification();
    } else {
        emit notificationRequested(0, QStringLiteral("Sailgram"),
                                   QStringLiteral("Las notificaciones del sistema funcionan correctamente."));
    }
}

void TelegramClient::reloadCredentials()
{
    resetLocalState();
    if (m_proxyMode) {
        DBusTdJsonClient *dbus = static_cast<DBusTdJsonClient*>(m_td);
        dbus->reloadClient();
        m_authState.clear();
        emit authStateChanged();
        return;
    }
    if (m_td) {
        disconnect(m_td, nullptr, this, nullptr);
        m_td->stopClient();
        m_td->deleteLater();
        m_td = nullptr;
    }
    m_authState.clear();
    m_started = false;
    start();
}

void TelegramClient::setLanguage(const QString &languageCode)
{
    setOptionString(QStringLiteral("language_pack_id"), languageCode);
    setOptionString(QStringLiteral("system_language_code"), languageCode);
}

// ---------------------------------------------------------------------------
// Group management
// ---------------------------------------------------------------------------

QVariantMap TelegramClient::chatFullInfo(qint64 chatId)
{
    const QJsonObject chat = m_chats.value(chatId);
    const QJsonObject type = chat.value(QStringLiteral("type")).toObject();
    const QString tt = type.value(QStringLiteral("@type")).toString();
    if (tt == QLatin1String("chatTypeBasicGroup")) {
        const qint64 gid = type.value(QStringLiteral("basic_group_id")).toVariant().toLongLong();
        if (m_fullInfoCache.contains(gid))
            return m_fullInfoCache.value(gid).toVariantMap();
        QJsonObject req = makeRequest(QStringLiteral("getBasicGroupFullInfo"));
        req.insert(QStringLiteral("basic_group_id"), gid);
        sendRequest(req, [this, gid, chatId](const QJsonObject &resp) {
            if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("basicGroupFullInfo")) {
                m_fullInfoCache.insert(gid, resp);
                emit fullInfoReady(chatId, resp.toVariantMap());
            }
        });
    } else if (tt == QLatin1String("chatTypeSupergroup")) {
        const qint64 gid = type.value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
        if (m_fullInfoCache.contains(gid))
            return m_fullInfoCache.value(gid).toVariantMap();
        QJsonObject req = makeRequest(QStringLiteral("getSupergroupFullInfo"));
        req.insert(QStringLiteral("supergroup_id"), gid);
        sendRequest(req, [this, gid, chatId](const QJsonObject &resp) {
            if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("supergroupFullInfo")) {
                m_fullInfoCache.insert(gid, resp);
                emit fullInfoReady(chatId, resp.toVariantMap());
            }
        });
    } else if (tt == QLatin1String("chatTypePrivate")) {
        const qint64 uid = type.value(QStringLiteral("user_id")).toVariant().toLongLong();
        if (m_fullInfoCache.contains(uid))
            return m_fullInfoCache.value(uid).toVariantMap();
        openUserProfile(uid);
    }
    return QVariantMap();
}

QVariantMap TelegramClient::mediaItem(const QJsonObject &m)
{
    const QJsonObject content = m.value(QStringLiteral("content")).toObject();
    const QString t = content.value(QStringLiteral("@type")).toString();
    QVariantMap e;
    e.insert(QStringLiteral("messageId"), m.value(QStringLiteral("id")).toVariant().toLongLong());
    e.insert(QStringLiteral("date"), m.value(QStringLiteral("date")).toInt());
    QString kind;
    QString title;
    QString subtitle;
    QString url;
    int thumbId = 0;
    int fileId = 0;

    auto fileIdOf = [](const QJsonObject &file) {
        return file.value(QStringLiteral("id")).toInt();
    };

    if (t == QLatin1String("messagePhoto")) {
        kind = QStringLiteral("photo");
        const QJsonArray sizes = content.value(QStringLiteral("photo")).toObject()
                .value(QStringLiteral("sizes")).toArray();
        if (!sizes.isEmpty()) {
            thumbId = fileIdOf(sizes.first().toObject().value(QStringLiteral("photo")).toObject());
            fileId = fileIdOf(sizes.last().toObject().value(QStringLiteral("photo")).toObject());
        }
        title = QStringLiteral("Foto");
    } else if (t == QLatin1String("messageVideo")) {
        kind = QStringLiteral("video");
        const QJsonObject v = content.value(QStringLiteral("video")).toObject();
        thumbId = fileIdOf(v.value(QStringLiteral("thumbnail")).toObject()
                           .value(QStringLiteral("file")).toObject());
        fileId = fileIdOf(v.value(QStringLiteral("video")).toObject());
        title = v.value(QStringLiteral("file_name")).toString();
        if (title.isEmpty())
            title = QStringLiteral("Vídeo");
        subtitle = QString::number(v.value(QStringLiteral("duration")).toInt()) + " s";
    } else if (t == QLatin1String("messageAnimation")) {
        kind = QStringLiteral("animation");
        const QJsonObject a = content.value(QStringLiteral("animation")).toObject();
        thumbId = fileIdOf(a.value(QStringLiteral("thumbnail")).toObject()
                           .value(QStringLiteral("file")).toObject());
        fileId = fileIdOf(a.value(QStringLiteral("animation")).toObject());
        title = QStringLiteral("GIF");
    } else if (t == QLatin1String("messageVideoNote")) {
        kind = QStringLiteral("video");
        const QJsonObject v = content.value(QStringLiteral("video_note")).toObject();
        thumbId = fileIdOf(v.value(QStringLiteral("thumbnail")).toObject()
                           .value(QStringLiteral("file")).toObject());
        fileId = fileIdOf(v.value(QStringLiteral("video")).toObject());
        title = QStringLiteral("Videomensaje");
    } else if (t == QLatin1String("messageDocument")) {
        kind = QStringLiteral("document");
        const QJsonObject d = content.value(QStringLiteral("document")).toObject();
        thumbId = fileIdOf(d.value(QStringLiteral("thumbnail")).toObject()
                           .value(QStringLiteral("file")).toObject());
        fileId = fileIdOf(d.value(QStringLiteral("document")).toObject());
        title = d.value(QStringLiteral("file_name")).toString();
        if (title.isEmpty())
            title = QStringLiteral("Documento");
    } else if (t == QLatin1String("messageAudio")) {
        kind = QStringLiteral("audio");
        const QJsonObject a = content.value(QStringLiteral("audio")).toObject();
        fileId = fileIdOf(a.value(QStringLiteral("audio")).toObject());
        title = a.value(QStringLiteral("title")).toString();
        if (title.isEmpty())
            title = a.value(QStringLiteral("file_name")).toString();
        subtitle = a.value(QStringLiteral("performer")).toString();
        if (subtitle.isEmpty())
            subtitle = QString::number(a.value(QStringLiteral("duration")).toInt()) + " s";
    } else if (t == QLatin1String("messageVoiceNote")) {
        kind = QStringLiteral("voice");
        const QJsonObject v = content.value(QStringLiteral("voice_note")).toObject();
        fileId = fileIdOf(v.value(QStringLiteral("voice")).toObject());
        title = QStringLiteral("Nota de voz");
        subtitle = QString::number(v.value(QStringLiteral("duration")).toInt()) + " s";
    } else if (t == QLatin1String("messageText")) {
        const QString text = plainMessageText(m);
        QRegularExpression re(QStringLiteral("https?://[^\\s]+"));
        const QRegularExpressionMatch match = re.match(text);
        if (!match.hasMatch())
            return QVariantMap();
        kind = QStringLiteral("link");
        url = match.captured(0);
        title = url;
        subtitle = text;
    } else {
        return QVariantMap();
    }

    if (thumbId)
        ensureFileDownloaded(thumbId, 1);
    e.insert(QStringLiteral("kind"), kind);
    e.insert(QStringLiteral("title"), title);
    e.insert(QStringLiteral("subtitle"), subtitle);
    e.insert(QStringLiteral("thumbId"), thumbId);
    e.insert(QStringLiteral("fileId"), fileId);
    e.insert(QStringLiteral("url"), url);
    return e;
}

void TelegramClient::searchChatMedia(qint64 chatId, const QString &filter)
{
    QJsonObject req = makeRequest(QStringLiteral("searchChatMessages"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("query"), QString());
    req.insert(QStringLiteral("from_message_id"), 0);
    req.insert(QStringLiteral("offset"), 0);
    req.insert(QStringLiteral("limit"), 100);
    req.insert(QStringLiteral("filter"), QJsonObject{{QStringLiteral("@type"), filter}});
    sendRequest(req, [this, chatId, filter](const QJsonObject &resp) {
        QVariantList items;
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("foundChatMessages")) {
            const QJsonArray msgs = resp.value(QStringLiteral("messages")).toArray();
            for (const QJsonValue &v : msgs) {
                const QJsonObject m = v.toObject();
                processMessage(m, false);
                const QVariantMap item = mediaItem(m);
                if (!item.isEmpty())
                    items.append(item);
            }
        }
        emit chatMediaReady(chatId, filter, items);
    }, true);
}

void TelegramClient::loadChatMembers(qint64 chatId, const QString &query)
{
    const QJsonObject chat = m_chats.value(chatId);
    const QJsonObject type = chat.value(QStringLiteral("type")).toObject();
    const QString tt = type.value(QStringLiteral("@type")).toString();
    if (tt == QLatin1String("chatTypeBasicGroup")) {
        const qint64 gid = type.value(QStringLiteral("basic_group_id")).toVariant().toLongLong();
        QJsonObject req = makeRequest(QStringLiteral("getBasicGroupFullInfo"));
        req.insert(QStringLiteral("basic_group_id"), gid);
        sendRequest(req, [this](const QJsonObject &resp) {
            if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("basicGroupFullInfo")) {
                const QJsonArray members = resp.value(QStringLiteral("members")).toArray();
                QVariantList list;
                for (const QJsonValue &v : members) {
                    const QJsonObject m = v.toObject();
                    const QJsonObject mid = m.value(QStringLiteral("member_id")).toObject();
                    if (mid.value(QStringLiteral("@type")).toString() == QLatin1String("messageSenderUser")) {
                        const qint64 uid = mid.value(QStringLiteral("user_id")).toVariant().toLongLong();
                        ensureUser(uid);
                        QVariantMap e;
                        e.insert(QStringLiteral("userId"), uid);
                        e.insert(QStringLiteral("status"), m.value(QStringLiteral("status")).toObject().value(QStringLiteral("@type")).toString());
                        list.append(e);
                    }
                }
                emit membersReady(list);
            }
        });
    } else if (tt == QLatin1String("chatTypeSupergroup")) {
        QJsonObject req = makeRequest(QStringLiteral("searchChatMembers"));
        req.insert(QStringLiteral("chat_id"), chatId);
        req.insert(QStringLiteral("query"), query);
        req.insert(QStringLiteral("limit"), 100);
        req.insert(QStringLiteral("filter"), QJsonObject{{QStringLiteral("@type"),
            QStringLiteral("chatMembersFilterMembers")}});
        sendRequest(req, [this](const QJsonObject &resp) {
            if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("chatMembers")) {
                const QJsonArray members = resp.value(QStringLiteral("members")).toArray();
                QVariantList list;
                for (const QJsonValue &v : members) {
                    const QJsonObject m = v.toObject();
                    const QJsonObject mid = m.value(QStringLiteral("member_id")).toObject();
                    qint64 uid = 0;
                    if (mid.value(QStringLiteral("@type")).toString() == QLatin1String("messageSenderUser")) {
                        uid = mid.value(QStringLiteral("user_id")).toVariant().toLongLong();
                        ensureUser(uid);
                    }
                    QVariantMap e;
                    e.insert(QStringLiteral("userId"), uid);
                    e.insert(QStringLiteral("status"), m.value(QStringLiteral("status")).toObject().value(QStringLiteral("@type")).toString());
                    list.append(e);
                }
                emit membersReady(list);
            }
        });
    }
}

void TelegramClient::setChatMemberStatus(qint64 chatId, qint64 userId, const QString &status)
{
    QJsonObject st;
    if (status == QLatin1String("member"))
        st = QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatMemberStatusMember")}, {QStringLiteral("member_until_date"), 0}};
    else if (status == QLatin1String("banned"))
        st = QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatMemberStatusBanned")}, {QStringLiteral("banned_until_date"), 0}};
    else if (status == QLatin1String("left"))
        st = QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatMemberStatusLeft")}};
    else if (status == QLatin1String("admin")) {
        st = QJsonObject{{QStringLiteral("@type"), QStringLiteral("chatMemberStatusAdministrator")},
                         {QStringLiteral("can_be_edited"), true},
                         {QStringLiteral("rights"), QJsonObject{
                             {QStringLiteral("can_manage_chat"), true},
                             {QStringLiteral("can_change_info"), true},
                             {QStringLiteral("can_post_messages"), true},
                             {QStringLiteral("can_edit_messages"), true},
                             {QStringLiteral("can_delete_messages"), true},
                             {QStringLiteral("can_invite_users"), true},
                             {QStringLiteral("can_restrict_members"), true},
                             {QStringLiteral("can_pin_messages"), true},
                             {QStringLiteral("can_manage_topics"), true},
                             {QStringLiteral("can_promote_members"), false},
                             {QStringLiteral("can_manage_video_chats"), true},
                             {QStringLiteral("can_post_stories"), true},
                             {QStringLiteral("can_edit_stories"), true},
                             {QStringLiteral("can_delete_stories"), true},
                             {QStringLiteral("is_anonymous"), false}}}};
    } else
        return;
    QJsonObject req = makeRequest(QStringLiteral("setChatMemberStatus"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("member_id"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("messageSenderUser")},
        {QStringLiteral("user_id"), userId}});
    req.insert(QStringLiteral("status"), st);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("setChatMemberStatus"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("setChatMemberStatus"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::addChatMembers(qint64 chatId, const QVariantList &userIds)
{
    QJsonObject req = makeRequest(QStringLiteral("addChatMembers"));
    req.insert(QStringLiteral("chat_id"), chatId);
    QJsonArray ids;
    for (const QVariant &v : userIds)
        ids.append(v.toLongLong());
    req.insert(QStringLiteral("user_ids"), ids);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("failedToAddMembers"))
            emit operationOk(QStringLiteral("addChatMembers"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("addChatMembers"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::createInviteLink(qint64 chatId)
{
    QJsonObject req = makeRequest(QStringLiteral("createChatInviteLink"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("name"), QString());
    req.insert(QStringLiteral("expiration_date"), 0);
    req.insert(QStringLiteral("member_limit"), 0);
    req.insert(QStringLiteral("creates_join_request"), false);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("chatInviteLink"))
            emit linkCreated(resp.value(QStringLiteral("invite_link")).toString());
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("createInviteLink"), resp.value(QStringLiteral("message")).toString());
    });
}

QVariantMap TelegramClient::chatAdministrators(qint64 chatId)
{
    QJsonObject req = makeRequest(QStringLiteral("getChatAdministrators"));
    req.insert(QStringLiteral("chat_id"), chatId);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("chatAdministrators")) {
            const QJsonArray admins = resp.value(QStringLiteral("administrators")).toArray();
            QVariantList list;
            for (const QJsonValue &v : admins) {
                const QJsonObject a = v.toObject();
                const qint64 uid = a.value(QStringLiteral("user_id")).toVariant().toLongLong();
                ensureUser(uid);
                QVariantMap e;
                e.insert(QStringLiteral("userId"), uid);
                e.insert(QStringLiteral("customTitle"), a.value(QStringLiteral("custom_title")).toString());
                e.insert(QStringLiteral("isOwner"), a.value(QStringLiteral("is_owner")).toBool());
                list.append(e);
            }
            QVariantMap result;
            result.insert(QStringLiteral("administrators"), list);
            emit adminsReady(result);
        }
    });
    return QVariantMap();
}

// ---------------------------------------------------------------------------
// Stickers
// ---------------------------------------------------------------------------

QVariantList TelegramClient::stickerSets()
{
    if (!m_stickerSetsCache.isEmpty()) {
        emit stickersReady(m_stickerSetsCache);
        return QVariantList();
    }
    if (m_stickerSetsLoading)
        return QVariantList();
    m_stickerSetsLoading = true;
    QJsonObject req = makeRequest(QStringLiteral("getInstalledStickerSets"));
    req.insert(QStringLiteral("sticker_type"), QJsonObject{{QStringLiteral("@type"), QStringLiteral("stickerTypeRegular")}});
    sendRequest(req, [this](const QJsonObject &resp) {
        m_stickerSetsLoading = false;
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("stickerSets")) {
            const QJsonArray sets = resp.value(QStringLiteral("sets")).toArray();
            QVariantList list;
            for (const QJsonValue &v : sets) {
                const QJsonObject s = v.toObject();
                QVariantMap e;
                e.insert(QStringLiteral("id"), s.value(QStringLiteral("id")).toString());
                e.insert(QStringLiteral("title"), s.value(QStringLiteral("title")).toString());
                e.insert(QStringLiteral("name"), s.value(QStringLiteral("name")).toString());
                e.insert(QStringLiteral("size"), s.value(QStringLiteral("size")).toInt());
                const QJsonObject thumb = s.value(QStringLiteral("thumbnail")).toObject();
                const int fid = thumb.value(QStringLiteral("file")).toObject().value(QStringLiteral("id")).toInt();
                e.insert(QStringLiteral("thumbId"), fid);
                if (fid) {
                    ensureFileDownloaded(fid, 1);
                    e.insert(QStringLiteral("thumbnail"), filePath(fid));
                }
                list.append(e);
            }
            m_stickerSetsCache = list;
            emit stickersReady(list);
        }
    });
    return QVariantList();
}

QVariantList TelegramClient::stickerSet(const QString &setId)
{
    if (m_stickerSetCache.contains(setId)) {
        emit stickersReady(m_stickerSetCache.value(setId));
        return QVariantList();
    }
    QJsonObject req = makeRequest(QStringLiteral("getStickerSet"));
    req.insert(QStringLiteral("set_id"), setId);
    sendRequest(req, [this, setId](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("stickerSet")) {
            const QJsonArray stickers = resp.value(QStringLiteral("stickers")).toArray();
            QVariantList list;
            for (const QJsonValue &v : stickers) {
                const QJsonObject s = v.toObject();
                QVariantMap e;
                e.insert(QStringLiteral("emoji"), s.value(QStringLiteral("emoji")).toString());
                const QJsonObject file = s.value(QStringLiteral("sticker")).toObject();
                e.insert(QStringLiteral("fileId"), file.value(QStringLiteral("id")).toInt());
                e.insert(QStringLiteral("remoteId"), file.value(QStringLiteral("remote")).toObject().value(QStringLiteral("id")).toString());
                const int fid = file.value(QStringLiteral("id")).toInt();
                const QJsonObject thumb = s.value(QStringLiteral("thumbnail")).toObject();
                const int tfid = thumb.value(QStringLiteral("file")).toObject().value(QStringLiteral("id")).toInt();
                e.insert(QStringLiteral("thumbId"), tfid ? tfid : fid);
                if (tfid) {
                    ensureFileDownloaded(tfid, 1);
                    e.insert(QStringLiteral("thumbnail"), filePath(tfid));
                } else if (fid) {
                    ensureFileDownloaded(fid, 1);
                    e.insert(QStringLiteral("path"), filePath(fid));
                }
                list.append(e);
            }
            m_stickerSetCache.insert(setId, list);
            emit stickersReady(list);
        }
    });
    return QVariantList();
}

QVariantList TelegramClient::recentStickers()
{
    if (!m_recentStickersCache.isEmpty()) {
        emit stickersReady(m_recentStickersCache);
        return QVariantList();
    }
    QJsonObject req = makeRequest(QStringLiteral("getRecentStickers"));
    req.insert(QStringLiteral("is_attached"), false);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("stickers")) {
            const QJsonArray stickers = resp.value(QStringLiteral("stickers")).toArray();
            QVariantList list;
            for (const QJsonValue &v : stickers) {
                const QJsonObject s = v.toObject();
                QVariantMap e;
                e.insert(QStringLiteral("emoji"), s.value(QStringLiteral("emoji")).toString());
                const QJsonObject file = s.value(QStringLiteral("sticker")).toObject();
                e.insert(QStringLiteral("fileId"), file.value(QStringLiteral("id")).toInt());
                e.insert(QStringLiteral("remoteId"), file.value(QStringLiteral("remote")).toObject().value(QStringLiteral("id")).toString());
                const int fid = file.value(QStringLiteral("id")).toInt();
                const QJsonObject thumb = s.value(QStringLiteral("thumbnail")).toObject();
                const int tfid = thumb.value(QStringLiteral("file")).toObject().value(QStringLiteral("id")).toInt();
                e.insert(QStringLiteral("thumbId"), tfid ? tfid : fid);
                if (tfid) {
                    ensureFileDownloaded(tfid, 1);
                    e.insert(QStringLiteral("thumbnail"), filePath(tfid));
                } else if (fid) {
                    ensureFileDownloaded(fid, 1);
                    e.insert(QStringLiteral("path"), filePath(fid));
                }
                list.append(e);
            }
            m_recentStickersCache = list;
            emit stickersReady(list);
        }
    });
    return QVariantList();
}

void TelegramClient::searchStickerSet(const QString &name)
{
    QJsonObject req = makeRequest(QStringLiteral("searchStickerSet"));
    req.insert(QStringLiteral("name"), name);
    req.insert(QStringLiteral("ignore_cache"), false);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("stickerSet")) {
            QVariantList list;
            QVariantMap e;
            e.insert(QStringLiteral("id"), resp.value(QStringLiteral("id")).toString());
            e.insert(QStringLiteral("title"), resp.value(QStringLiteral("title")).toString());
            e.insert(QStringLiteral("name"), resp.value(QStringLiteral("name")).toString());
            list.append(e);
            emit stickersReady(list);
        }
    });
}
// ---------------------------------------------------------------------------
// Presentation helpers
// ---------------------------------------------------------------------------


QJsonObject TelegramClient::snapshotJson() const
{
    QJsonObject snap;
    snap.insert(QStringLiteral("my_id"), QString::number(m_myId));
    snap.insert(QStringLiteral("connection_state"), m_connectionState);
    snap.insert(QStringLiteral("auth_state"), m_authState);
    snap.insert(QStringLiteral("me"), m_me);
    snap.insert(QStringLiteral("my_full_info"), m_myFullInfo);
    QJsonArray chats;
    for (auto it = m_chats.constBegin(); it != m_chats.constEnd(); ++it) {
        QJsonObject c = it.value();
        // Keep the snapshot compact: full message bodies are not needed for the list.
        const QJsonObject last = c.value(QStringLiteral("last_message")).toObject();
        if (!last.isEmpty()) {
            QJsonObject mini;
            const char *keys[] = {"id", "date", "is_outgoing", "sender_id", "content", "chat_id"};
            for (const char *k : keys)
                if (last.contains(QLatin1String(k)))
                    mini.insert(QLatin1String(k), last.value(QLatin1String(k)));
            c.insert(QStringLiteral("last_message"), mini);
        }
        chats.append(c);
    }
    snap.insert(QStringLiteral("chats"), chats);
    QJsonArray users;
    for (auto it = m_users.constBegin(); it != m_users.constEnd(); ++it)
        users.append(it.value());
    snap.insert(QStringLiteral("users"), users);
    QJsonArray contacts;
    for (qint64 id : m_contactIds)
        contacts.append(QString::number(id));
    snap.insert(QStringLiteral("contact_ids"), contacts);
    return snap;
}

void TelegramClient::applySnapshot(const QJsonObject &snapshot)
{
    if (snapshot.isEmpty())
        return;
    const QString connState = snapshot.value(QStringLiteral("connection_state")).toString();
    if (!connState.isEmpty() && connState != m_connectionState) {
        m_connectionState = connState;
        qInfo() << "connectionState (snapshot):" << connState;
        emit connectionStateChanged();
    }
    const QString myIdStr = snapshot.value(QStringLiteral("my_id")).toString();
    if (!myIdStr.isEmpty() && myIdStr != QLatin1String("0"))
        m_myId = myIdStr.toLongLong();
    if (!snapshot.value(QStringLiteral("me")).toObject().isEmpty())
        m_me = snapshot.value(QStringLiteral("me")).toObject();
    if (!snapshot.value(QStringLiteral("my_full_info")).toObject().isEmpty())
        m_myFullInfo = snapshot.value(QStringLiteral("my_full_info")).toObject();
    const QJsonArray chats = snapshot.value(QStringLiteral("chats")).toArray();
    for (const QJsonValue &v : chats) {
        const QJsonObject chat = v.toObject();
        const qint64 id = chat.value(QStringLiteral("id")).toVariant().toLongLong();
        if (id)
            m_chats.insert(id, chat);
    }
    const QJsonArray users = snapshot.value(QStringLiteral("users")).toArray();
    for (const QJsonValue &v : users) {
        const QJsonObject user = v.toObject();
        const qint64 id = user.value(QStringLiteral("id")).toVariant().toLongLong();
        if (id)
            m_users.insert(id, user);
    }
    const QJsonArray contacts = snapshot.value(QStringLiteral("contact_ids")).toArray();
    QVector<qint64> contactIds;
    for (const QJsonValue &v : contacts) {
        const qint64 id = v.toString().toLongLong();
        if (id)
            contactIds.append(id);
    }
    if (!contactIds.isEmpty()) {
        m_contactIds = contactIds;
        m_contacts.setUsers(contactIds);
    }
    resortChatList();
    m_chatList.notifyFileChanged();
    emit meChanged();
    qInfo() << "snapshot applied:" << chats.size() << "chats," << users.size()
            << "users, ready in" << (QDateTime::currentMSecsSinceEpoch() - m_startedAtMs) << "ms";
}

QString TelegramClient::takePendingOpenChat()
{
    if (!m_proxyMode)
        return QString();
    return static_cast<DBusTdJsonClient*>(m_td)->takePendingOpenChat();
}

void TelegramClient::requestSnapshot()
{
    if (!m_proxyMode) {
        return;
    }
    DBusTdJsonClient *dbus = static_cast<DBusTdJsonClient*>(m_td);
    const QJsonObject snap = dbus->snapshot();
    if (!snap.isEmpty())
        applySnapshot(snap);
}

bool TelegramClient::currentChatIsForum() const
{
    const QJsonObject type = m_chats.value(m_currentChatId).value(QStringLiteral("type")).toObject();
    if (type.value(QStringLiteral("@type")).toString() != QLatin1String("chatTypeSupergroup"))
        return false;
    const qint64 gid = type.value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
    return m_supergroups.value(gid).value(QStringLiteral("is_forum")).toBool();
}

QString TelegramClient::version() const
{
    return QString::fromLatin1(APP_VERSION);
}

QString TelegramClient::tdlibVersion() const
{
    const QString v = m_options.value(QStringLiteral("version")).value(QStringLiteral("value")).toString();
    return v.isEmpty() ? QStringLiteral("—") : v;
}

QString TelegramClient::myName() const
{
    return (m_me.value(QStringLiteral("first_name")).toString() + QLatin1Char(' ')
            + m_me.value(QStringLiteral("last_name")).toString()).trimmed();
}

QString TelegramClient::myUsername() const
{
    const QJsonArray names = m_me.value(QStringLiteral("usernames")).toObject().value(QStringLiteral("active_usernames")).toArray();
    if (!names.isEmpty())
        return names.first().toString();
    return QString();
}

QString TelegramClient::myPhone() const
{
    return m_me.value(QStringLiteral("phone_number")).toString();
}

QString TelegramClient::myBio() const
{
    return m_myFullInfo.value(QStringLiteral("bio")).toObject().value(QStringLiteral("text")).toString();
}

QString TelegramClient::myPhotoPath() const
{
    const QJsonObject photo = m_me.value(QStringLiteral("profile_photo")).toObject();
    const int fid = photo.value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
    if (!fid)
        return QString();
    const_cast<TelegramClient*>(this)->ensureFileDownloaded(fid, 1);
    return filePath(fid);
}

QString TelegramClient::userDisplayName(qint64 userId) const
{
    const QJsonObject user = m_users.value(userId);
    if (user.isEmpty())
        return QStringLiteral("Usuario");
    return (user.value(QStringLiteral("first_name")).toString() + QLatin1Char(' ')
            + user.value(QStringLiteral("last_name")).toString()).trimmed();
}

bool TelegramClient::userIsOnline(qint64 userId) const
{
    const QJsonObject status = m_users.value(userId).value(QStringLiteral("status")).toObject();
    return status.value(QStringLiteral("@type")).toString() == QLatin1String("userStatusOnline");
}

QString TelegramClient::userStatusText(qint64 userId) const
{
    const QJsonObject user = m_users.value(userId);
    const QJsonObject status = user.value(QStringLiteral("status")).toObject();
    const QString st = status.value(QStringLiteral("@type")).toString();
    if (st == QLatin1String("userStatusOnline"))
        return QStringLiteral("en línea");
    if (st == QLatin1String("userStatusOffline")) {
        const qint64 was = status.value(QStringLiteral("was_online")).toVariant().toLongLong();
        if (was > 0)
            return QStringLiteral("últ. vez ") + formatDate(was);
        return QStringLiteral("desconectado");
    }
    if (st == QLatin1String("userStatusRecently"))
        return QStringLiteral("últ. vez recientemente");
    if (st == QLatin1String("userStatusLastWeek"))
        return QStringLiteral("últ. vez esta semana");
    if (st == QLatin1String("userStatusLastMonth"))
        return QStringLiteral("últ. vez este mes");
    if (user.value(QStringLiteral("type")).toObject().value(QStringLiteral("@type")).toString() == QLatin1String("userTypeBot"))
        return QStringLiteral("bot");
    return QString();
}

bool TelegramClient::chatIsVerified(qint64 chatId) const
{
    const QJsonObject chat = m_chats.value(chatId);
    const QJsonObject type = chat.value(QStringLiteral("type")).toObject();
    const QString tt = type.value(QStringLiteral("@type")).toString();
    if (tt == QLatin1String("chatTypePrivate")) {
        const qint64 uid = type.value(QStringLiteral("user_id")).toVariant().toLongLong();
        return m_users.value(uid).value(QStringLiteral("verification_status")).toObject().value(QStringLiteral("is_verified")).toBool();
    }
    if (tt == QLatin1String("chatTypeSupergroup")) {
        const qint64 gid = type.value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
        return m_supergroups.value(gid).value(QStringLiteral("verification_status")).toObject().value(QStringLiteral("is_verified")).toBool();
    }
    return false;
}

QString TelegramClient::senderName(const QJsonObject &sender) const
{
    const QString st = sender.value(QStringLiteral("@type")).toString();
    if (st == QLatin1String("messageSenderUser")) {
        const qint64 uid = sender.value(QStringLiteral("user_id")).toVariant().toLongLong();
        if (uid == m_myId)
            return myName().isEmpty() ? QStringLiteral("Tú") : myName();
        return userDisplayName(uid);
    }
    if (st == QLatin1String("messageSenderChat")) {
        const qint64 cid = sender.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        return m_chats.value(cid).value(QStringLiteral("title")).toString();
    }
    return QString();
}

QString TelegramClient::plainMessageText(const QJsonObject &message) const
{
    const QJsonObject content = message.value(QStringLiteral("content")).toObject();
    const QString t = content.value(QStringLiteral("@type")).toString();
    if (t == QLatin1String("messageText"))
        return content.value(QStringLiteral("text")).toObject().value(QStringLiteral("text")).toString();
    if (content.contains(QStringLiteral("caption"))) {
        const QString cap = content.value(QStringLiteral("caption")).toObject().value(QStringLiteral("text")).toString();
        QString kind;
        if (t == QLatin1String("messagePhoto")) kind = QStringLiteral("📷 Foto");
        else if (t == QLatin1String("messageVideo")) kind = QStringLiteral("🎬 Vídeo");
        else if (t == QLatin1String("messageAnimation")) kind = QStringLiteral("GIF");
        else if (t == QLatin1String("messageAudio")) kind = QStringLiteral("🎵 Audio");
        else if (t == QLatin1String("messageVoiceNote")) kind = QStringLiteral("🎤 Mensaje de voz");
        else if (t == QLatin1String("messageVideoNote")) kind = QStringLiteral("📹 Videomensaje");
        else if (t == QLatin1String("messageDocument")) kind = QStringLiteral("📎 Archivo");
        else if (t == QLatin1String("messageSticker")) kind = content.value(QStringLiteral("sticker")).toObject().value(QStringLiteral("emoji")).toString() + QStringLiteral(" Sticker");
        if (!kind.isEmpty())
            return cap.isEmpty() ? kind : kind + QStringLiteral(" – ") + cap;
        return cap;
    }
    if (t == QLatin1String("messagePhoto")) return QStringLiteral("📷 Foto");
    if (t == QLatin1String("messageVideo")) return QStringLiteral("🎬 Vídeo");
    if (t == QLatin1String("messageAnimation")) return QStringLiteral("GIF");
    if (t == QLatin1String("messageAudio")) {
        const QJsonObject a = content.value(QStringLiteral("audio")).toObject();
        return QStringLiteral("🎵 ") + a.value(QStringLiteral("performer")).toString() + QStringLiteral(" – ") + a.value(QStringLiteral("title")).toString();
    }
    if (t == QLatin1String("messageVoiceNote")) return QStringLiteral("🎤 Mensaje de voz");
    if (t == QLatin1String("messageVideoNote")) return QStringLiteral("📹 Videomensaje");
    if (t == QLatin1String("messageDocument"))
        return QStringLiteral("📎 ") + content.value(QStringLiteral("document")).toObject().value(QStringLiteral("file_name")).toString();
    if (t == QLatin1String("messageSticker"))
        return content.value(QStringLiteral("sticker")).toObject().value(QStringLiteral("emoji")).toString() + QStringLiteral(" Sticker");
    if (t == QLatin1String("messageLocation")) return QStringLiteral("📍 Ubicación");
    if (t == QLatin1String("messageLiveLocation")) return QStringLiteral("📍 Ubicación en vivo");
    if (t == QLatin1String("messageVenue")) return QStringLiteral("📍 ") + content.value(QStringLiteral("venue")).toObject().value(QStringLiteral("title")).toString();
    if (t == QLatin1String("messagePoll")) {
        const QJsonValue q = content.value(QStringLiteral("poll")).toObject()
                .value(QStringLiteral("question"));
        return QStringLiteral("📊 ") + (q.isObject()
                ? q.toObject().value(QStringLiteral("text")).toString() : q.toString());
    }
    if (t == QLatin1String("messageContact")) return QStringLiteral("👤 Contacto");
    if (t == QLatin1String("messageCall")) {
        const bool missed = content.value(QStringLiteral("discard_reason")).toObject().value(QStringLiteral("@type")).toString() == QLatin1String("callDiscardReasonMissed");
        return missed ? QStringLiteral("📞 Llamada perdida") : QStringLiteral("📞 Llamada");
    }
    if (t == QLatin1String("messageChatJoinByLink")) return QStringLiteral("se unió al grupo");
    if (t == QLatin1String("messageChatAddMembers")) return QStringLiteral("añadió miembros");
    if (t == QLatin1String("messageChatDeleteMember")) return QStringLiteral("eliminó a un miembro");
    if (t == QLatin1String("messageChatChangeTitle")) return QStringLiteral("cambió el título: ") + content.value(QStringLiteral("title")).toString();
    if (t == QLatin1String("messageChatChangePhoto")) return QStringLiteral("cambió la foto del grupo");
    if (t == QLatin1String("messagePinMessage")) return QStringLiteral("fijó un mensaje");
    if (t == QLatin1String("messageScreenshotTaken")) return QStringLiteral("captura de pantalla");
    if (t == QLatin1String("messageBasicGroupChatCreate")) return QStringLiteral("creó el grupo");
    if (t == QLatin1String("messageSupergroupChatCreate")) return QStringLiteral("creó el canal/grupo");
    if (t == QLatin1String("messageChatSetTimer")) return QStringLiteral("cambió el temporizador");
    if (t == QLatin1String("messageContactRegistered")) return QStringLiteral("se unió a Telegram");
    if (t == QLatin1String("messageExpiredPhoto")) return QStringLiteral("Foto caducada");
    if (t == QLatin1String("messageExpiredVideo")) return QStringLiteral("Vídeo caducado");
    if (t == QLatin1String("messagePaymentSuccessful")) return QStringLiteral("💳 Pago realizado");
    if (t == QLatin1String("messagePaymentSuccessfulBot")) return QStringLiteral("💳 Pago realizado");
    if (t == QLatin1String("messageGiftedPremium")) return QStringLiteral("🎁 Telegram Premium regalado");
    if (t == QLatin1String("messagePremiumGiveawayCreated")) return QStringLiteral("🎉 Sorteo de Premium creado");
    if (t == QLatin1String("messagePremiumGiveawayCompleted")) return QStringLiteral("🎉 Sorteo de Premium completado");
    if (t == QLatin1String("messageGiveawayCreated")) return QStringLiteral("🎉 Sorteo creado");
    if (t == QLatin1String("messageGiveawayCompleted")) return QStringLiteral("🎉 Sorteo completado");
    if (t == QLatin1String("messageInvoice")) return QStringLiteral("💳 ") + content.value(QStringLiteral("title")).toString();
    if (t == QLatin1String("messageUnsupported")) return QStringLiteral("Mensaje no compatible");
    return QStringLiteral("Mensaje");
}

QString TelegramClient::chatLastMessageText(qint64 chatId) const
{
    const QJsonObject chat = m_chats.value(chatId);
    const QJsonObject last = chat.value(QStringLiteral("last_message")).toObject();
    if (last.isEmpty())
        return QString();
    QString text = plainMessageText(last);
    const QJsonObject type = chat.value(QStringLiteral("type")).toObject();
    const QString tt = type.value(QStringLiteral("@type")).toString();
    const bool isGroup = tt == QLatin1String("chatTypeBasicGroup") || tt == QLatin1String("chatTypeSupergroup");
    if (isGroup) {
        const QString who = senderName(last.value(QStringLiteral("sender_id")).toObject());
        if (!who.isEmpty())
            text = who + QStringLiteral(": ") + text;
    }
    return text;
}

QString TelegramClient::currentChatTitle() const
{
    return m_chats.value(m_currentChatId).value(QStringLiteral("title")).toString();
}

QString TelegramClient::currentChatType() const
{
    const QJsonObject chat = m_chats.value(m_currentChatId);
    const QJsonObject type = chat.value(QStringLiteral("type")).toObject();
    const QString tt = type.value(QStringLiteral("@type")).toString();
    if (tt == QLatin1String("chatTypePrivate"))
        return QStringLiteral("private");
    if (tt == QLatin1String("chatTypeBasicGroup"))
        return QStringLiteral("group");
    if (tt == QLatin1String("chatTypeSupergroup")) {
        const qint64 gid = type.value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
        return m_supergroups.value(gid).value(QStringLiteral("is_channel")).toBool()
                ? QStringLiteral("channel") : QStringLiteral("supergroup");
    }
    if (tt == QLatin1String("chatTypeSecret"))
        return QStringLiteral("secret");
    return QString();
}

QString TelegramClient::chatStatusText(qint64 chatId) const
{
    const QJsonObject chat = m_chats.value(chatId);
    const QJsonObject type = chat.value(QStringLiteral("type")).toObject();
    const QString tt = type.value(QStringLiteral("@type")).toString();
    if (tt == QLatin1String("chatTypePrivate")) {
        const qint64 uid = type.value(QStringLiteral("user_id")).toVariant().toLongLong();
        if (uid == m_myId)
            return QStringLiteral("Mensajes guardados");
        return userStatusText(uid);
    }
    if (tt == QLatin1String("chatTypeBasicGroup")) {
        const qint64 gid = type.value(QStringLiteral("basic_group_id")).toVariant().toLongLong();
        const int count = m_basicGroups.value(gid).value(QStringLiteral("member_count")).toInt();
        return QStringLiteral("%1 miembros").arg(count);
    }
    if (tt == QLatin1String("chatTypeSupergroup")) {
        const qint64 gid = type.value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
        const QJsonObject sg = m_supergroups.value(gid);
        const int count = sg.value(QStringLiteral("member_count")).toInt();
        const int online = chat.value(QStringLiteral("online_member_count")).toInt();
        if (sg.value(QStringLiteral("is_channel")).toBool())
            return QStringLiteral("%1 suscriptores").arg(count);
        if (online > 0)
            return QStringLiteral("%1 miembros, %2 en línea").arg(count).arg(online);
        return QStringLiteral("%1 miembros").arg(count);
    }
    if (tt == QLatin1String("chatTypeSecret"))
        return QStringLiteral("Chat secreto");
    return QString();
}

QString TelegramClient::currentChatStatus() const
{
    if (!m_typingText.isEmpty())
        return m_typingText;
    return chatStatusText(m_currentChatId);
}

void TelegramClient::updateCurrentChatStatus()
{
    emit currentChatStatusChanged();
}

QString TelegramClient::currentChatPhoto() const
{
    const QJsonObject chat = m_chats.value(m_currentChatId);
    const int fid = chat.value(QStringLiteral("photo")).toObject().value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
    if (!fid)
        return QString();
    const_cast<TelegramClient*>(this)->ensureFileDownloaded(fid, 1);
    return filePath(fid);
}

bool TelegramClient::currentChatIsSecret() const
{
    const QJsonObject type = m_chats.value(m_currentChatId).value(QStringLiteral("type")).toObject();
    return type.value(QStringLiteral("@type")).toString() == QLatin1String("chatTypeSecret");
}

bool TelegramClient::currentChatCanSend() const
{
    const QJsonObject chat = m_chats.value(m_currentChatId);
    if (chat.isEmpty())
        return false;
    const QJsonObject type = chat.value(QStringLiteral("type")).toObject();
    const QString tt = type.value(QStringLiteral("@type")).toString();
    if (tt == QLatin1String("chatTypeSupergroup")) {
        const qint64 gid = type.value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
        const QJsonObject sg = m_supergroups.value(gid);
        if (sg.value(QStringLiteral("is_channel")).toBool()) {
            const QString st = sg.value(QStringLiteral("status")).toObject().value(QStringLiteral("@type")).toString();
            return st == QLatin1String("chatMemberStatusCreator") || st == QLatin1String("chatMemberStatusAdministrator");
        }
    }
    const QJsonObject perms = chat.value(QStringLiteral("permissions")).toObject();
    if (!perms.isEmpty())
        return perms.value(QStringLiteral("can_send_basic_messages")).toBool(true);
    return true;
}

qint64 TelegramClient::currentChatUnread() const
{
    return m_chats.value(m_currentChatId).value(QStringLiteral("unread_count")).toInt();
}

QString TelegramClient::currentChatDraft() const
{
    const QJsonObject draft = m_chats.value(m_currentChatId).value(QStringLiteral("draft_message")).toObject();
    return draft.value(QStringLiteral("content")).toObject().value(QStringLiteral("text")).toObject().value(QStringLiteral("text")).toString();
}

QString TelegramClient::formatEntities(const QString &text, const QJsonArray &entities) const
{
    if (entities.isEmpty()) {
        QString escaped = text.toHtmlEscaped();
        escaped.replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
        return escaped;
    }
    // Build a list of (offset, length, openTag, closeTag) in UTF-16 units.
    struct Ent { int offset; int length; QString open; QString close; int priority; };
    QVector<Ent> ents;
    for (const QJsonValue &v : entities) {
        const QJsonObject e = v.toObject();
        const QJsonObject et = e.value(QStringLiteral("type")).toObject();
        const QString t = et.value(QStringLiteral("@type")).toString();
        Ent ent;
        ent.offset = e.value(QStringLiteral("offset")).toInt();
        ent.length = e.value(QStringLiteral("length")).toInt();
        ent.priority = 0;
        if (t == QLatin1String("textEntityTypeBold")) { ent.open = QStringLiteral("<b>"); ent.close = QStringLiteral("</b>"); }
        else if (t == QLatin1String("textEntityTypeItalic")) { ent.open = QStringLiteral("<i>"); ent.close = QStringLiteral("</i>"); }
        else if (t == QLatin1String("textEntityTypeUnderline")) { ent.open = QStringLiteral("<u>"); ent.close = QStringLiteral("</u>"); }
        else if (t == QLatin1String("textEntityTypeStrikethrough")) { ent.open = QStringLiteral("<s>"); ent.close = QStringLiteral("</s>"); }
        else if (t == QLatin1String("textEntityTypeCode")) { ent.open = QStringLiteral("<code>"); ent.close = QStringLiteral("</code>"); }
        else if (t == QLatin1String("textEntityTypePre") || t == QLatin1String("textEntityTypePreCode")) { ent.open = QStringLiteral("<pre>"); ent.close = QStringLiteral("</pre>"); }
        else if (t == QLatin1String("textEntityTypeTextUrl")) {
            ent.open = QStringLiteral("<a href=\"") + et.value(QStringLiteral("url")).toString().toHtmlEscaped() + QStringLiteral("\">");
            ent.close = QStringLiteral("</a>");
        }
        else if (t == QLatin1String("textEntityTypeUrl")) { ent.open = QStringLiteral("<a href=\""); ent.close = QStringLiteral("</a>"); ent.priority = 1; }
        else if (t == QLatin1String("textEntityTypeMention")) { ent.open = QStringLiteral("<a href=\"mention:"); ent.close = QStringLiteral("</a>"); ent.priority = 1; }
        else if (t == QLatin1String("textEntityTypeMentionName")) {
            ent.open = QStringLiteral("<a href=\"user:") + QString::number(et.value(QStringLiteral("user_id")).toVariant().toLongLong()) + QStringLiteral("\">");
            ent.close = QStringLiteral("</a>");
        }
        else if (t == QLatin1String("textEntityTypeHashtag")) { ent.open = QStringLiteral("<a href=\"hashtag:"); ent.close = QStringLiteral("</a>"); ent.priority = 1; }
        else if (t == QLatin1String("textEntityTypeBotCommand")) { ent.open = QStringLiteral("<a href=\"command:"); ent.close = QStringLiteral("</a>"); ent.priority = 1; }
        else if (t == QLatin1String("textEntityTypeEmailAddress")) { ent.open = QStringLiteral("<a href=\"mailto:"); ent.close = QStringLiteral("</a>"); ent.priority = 1; }
        else if (t == QLatin1String("textEntityTypePhoneNumber")) { ent.open = QStringLiteral("<a href=\"tel:"); ent.close = QStringLiteral("</a>"); ent.priority = 1; }
        else if (t == QLatin1String("textEntityTypeBlockQuote") || t == QLatin1String("textEntityTypeExpandableBlockQuote")) { ent.open = QStringLiteral("<blockquote>"); ent.close = QStringLiteral("</blockquote>"); }
        else if (t == QLatin1String("textEntityTypeSpoiler")) { ent.open = QStringLiteral("<span style=\"background-color:#888888\">"); ent.close = QStringLiteral("</span>"); }
        else continue;
        ents.append(ent);
    }
    // Rebuild the string inserting tags at entity boundaries (UTF-16 offsets).
    struct Tag { int pos; QString text; int order; };
    QVector<Tag> events;
    for (const Ent &e : ents) {
        QString open = e.open;
        if (e.priority == 1) {
            const QString sub = text.mid(e.offset, e.length).toHtmlEscaped();
            open = e.open + sub + QStringLiteral("\">");
        }
        events.append(Tag{e.offset, open, 0});
        events.append(Tag{e.offset + e.length, e.close, 1});
    }
    std::stable_sort(events.begin(), events.end(), [](const Tag &a, const Tag &b) {
        if (a.pos != b.pos) return a.pos < b.pos;
        return a.order > b.order;
    });
    QString out;
    int cursor = 0;
    for (const Tag &ev : events) {
        if (ev.pos > cursor) {
            QString seg = text.mid(cursor, ev.pos - cursor).toHtmlEscaped();
            seg.replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
            out += seg;
            cursor = ev.pos;
        }
        out += ev.text;
    }
    if (cursor < text.length()) {
        QString seg = text.mid(cursor).toHtmlEscaped();
        seg.replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
        out += seg;
    }
    return out;
}

QString TelegramClient::fileSizeString(qint64 bytes) const
{
    if (bytes < 1024)
        return QStringLiteral("%1 B").arg(bytes);
    if (bytes < 1024 * 1024)
        return QStringLiteral("%1 KB").arg(double(bytes) / 1024.0, 0, 'f', 1);
    if (bytes < 1024LL * 1024 * 1024)
        return QStringLiteral("%1 MB").arg(double(bytes) / (1024.0 * 1024.0), 0, 'f', 1);
    return QStringLiteral("%1 GB").arg(double(bytes) / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
}

QString TelegramClient::formatDuration(int seconds) const
{
    const int h = seconds / 3600;
    const int m = (seconds % 3600) / 60;
    const int s = seconds % 60;
    if (h > 0)
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(s, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QLatin1Char('0'));
}

QString TelegramClient::formatTime(qint64 unixTime) const
{
    if (!unixTime)
        return QString();
    return QDateTime::fromMSecsSinceEpoch(unixTime * 1000).toString(QStringLiteral("HH:mm"));
}

QString TelegramClient::formatDate(qint64 unixTime) const
{
    if (!unixTime)
        return QString();
    const QDateTime dt = QDateTime::fromMSecsSinceEpoch(unixTime * 1000);
    const QDateTime now = QDateTime::currentDateTime();
    if (dt.date() == now.date())
        return dt.toString(QStringLiteral("HH:mm"));
    if (dt.date().year() == now.date().year())
        return dt.toString(QStringLiteral("d MMM"));
    return dt.toString(QStringLiteral("d MMM yyyy"));
}

QString TelegramClient::chatInitials(const QString &title) const
{
    QString t = title.trimmed();
    if (t.isEmpty())
        return QStringLiteral("?");
    // Skip leading emoji-ish characters for initials.
    const QStringList words = t.split(QLatin1Char(' '), QString::SkipEmptyParts);
    QString initials;
    for (const QString &w : words) {
        if (w.isEmpty())
            continue;
        const QChar c = w.at(0);
        if (c.isLetterOrNumber()) {
            initials += c.toUpper();
            if (initials.length() >= 2)
                break;
        }
    }
    if (initials.isEmpty())
        initials = t.left(1).toUpper();
    return initials;
}

int TelegramClient::avatarColor(const QString &title) const
{
    uint h = 0;
    for (int i = 0; i < title.length(); ++i)
        h = h * 31 + title.at(i).unicode();
    return int(h % 7);
}

QVariantMap TelegramClient::chatInfo(qint64 chatId) const
{
    QVariantMap map = m_chats.value(chatId).toVariantMap();
    map.insert(QStringLiteral("statusText"), chatStatusText(chatId));
    map.insert(QStringLiteral("isVerified"), chatIsVerified(chatId));
    const QJsonObject type = m_chats.value(chatId).value(QStringLiteral("type")).toObject();
    const QString tt = type.value(QStringLiteral("@type")).toString();
    if (tt == QLatin1String("chatTypePrivate")) {
        const qint64 uid = type.value(QStringLiteral("user_id")).toVariant().toLongLong();
        map.insert(QStringLiteral("userId"), uid);
        map.insert(QStringLiteral("username"), m_users.value(uid).value(QStringLiteral("usernames")).toObject().value(QStringLiteral("active_usernames")).toArray().first().toString());
        map.insert(QStringLiteral("phone"), m_users.value(uid).value(QStringLiteral("phone_number")).toString());
        map.insert(QStringLiteral("bio"), m_fullInfoCache.value(uid).value(QStringLiteral("bio")).toObject().value(QStringLiteral("text")).toString());
    } else if (tt == QLatin1String("chatTypeSupergroup")) {
        const qint64 gid = type.value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
        const QJsonObject sg = m_supergroups.value(gid);
        map.insert(QStringLiteral("isChannel"), sg.value(QStringLiteral("is_channel")).toBool());
        map.insert(QStringLiteral("isForum"), sg.value(QStringLiteral("is_forum")).toBool());
        map.insert(QStringLiteral("username"), sg.value(QStringLiteral("usernames")).toObject().value(QStringLiteral("active_usernames")).toArray().first().toString());
        map.insert(QStringLiteral("memberCount"), sg.value(QStringLiteral("member_count")).toInt());
        map.insert(QStringLiteral("slowModeDelay"), sg.value(QStringLiteral("slow_mode_delay")).toInt());
        const QJsonObject videoChat = m_chats.value(chatId).value(QStringLiteral("video_chat")).toObject();
        map.insert(QStringLiteral("videoChatActive"), videoChat.value(QStringLiteral("has_participants")).toBool());
        map.insert(QStringLiteral("linkedChatId"), m_fullInfoCache.value(gid).value(QStringLiteral("linked_chat_id")).toVariant().toLongLong());
        map.insert(QStringLiteral("description"), m_fullInfoCache.value(gid).value(QStringLiteral("description")).toString());
        map.insert(QStringLiteral("inviteLink"), m_fullInfoCache.value(gid).value(QStringLiteral("invite_link")).toObject().value(QStringLiteral("invite_link")).toString());
    } else if (tt == QLatin1String("chatTypeBasicGroup")) {
        const qint64 gid = type.value(QStringLiteral("basic_group_id")).toVariant().toLongLong();
        map.insert(QStringLiteral("memberCount"), m_basicGroups.value(gid).value(QStringLiteral("member_count")).toInt());
        map.insert(QStringLiteral("description"), m_fullInfoCache.value(gid).value(QStringLiteral("description")).toString());
        map.insert(QStringLiteral("inviteLink"), m_fullInfoCache.value(gid).value(QStringLiteral("invite_link")).toObject().value(QStringLiteral("invite_link")).toString());
    }
    return map;
}

QVariantMap TelegramClient::userInfo(qint64 userId) const
{
    QVariantMap map = m_users.value(userId).toVariantMap();
    map.insert(QStringLiteral("fullName"), userDisplayName(userId));
    map.insert(QStringLiteral("statusText"), userStatusText(userId));
    map.insert(QStringLiteral("bio"), m_fullInfoCache.value(userId).value(QStringLiteral("bio")).toObject().value(QStringLiteral("text")).toString());
    map.insert(QStringLiteral("username"), m_users.value(userId).value(QStringLiteral("usernames")).toObject().value(QStringLiteral("active_usernames")).toArray().first().toString());
    map.insert(QStringLiteral("isPremium"), m_users.value(userId).value(QStringLiteral("is_premium")).toBool());
    map.insert(QStringLiteral("isBot"),
               m_users.value(userId).value(QStringLiteral("type")).toObject()
                   .value(QStringLiteral("@type")).toString() == QLatin1String("userTypeBot"));
    return map;
}

QString TelegramClient::chatPhotoPath(qint64 chatId)
{
    const QJsonObject photo = m_chats.value(chatId).value(QStringLiteral("photo")).toObject();
    int fid = photo.value(QStringLiteral("big")).toObject().value(QStringLiteral("id")).toInt();
    if (!fid)
        fid = photo.value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
    if (!fid)
        return QString();
    ensureFileDownloaded(fid, 2);
    return filePath(fid);
}

QString TelegramClient::chatAvatarPath(qint64 chatId)
{
    const QJsonObject chat = m_chats.value(chatId);
    int fid = chat.value(QStringLiteral("photo")).toObject()
            .value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
    if (!fid) {
        const QJsonObject type = chat.value(QStringLiteral("type")).toObject();
        if (type.value(QStringLiteral("@type")).toString() == QLatin1String("chatTypePrivate")) {
            const qint64 uid = type.value(QStringLiteral("user_id")).toVariant().toLongLong();
            return userAvatarPath(uid);
        }
    }
    if (!fid)
        return QString();
    ensureFileDownloaded(fid, 1);
    return filePath(fid);
}

QString TelegramClient::userAvatarPath(qint64 userId)
{
    const QJsonObject photo = m_users.value(userId).value(QStringLiteral("profile_photo")).toObject();
    int fid = photo.value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
    if (!fid)
        fid = photo.value(QStringLiteral("big")).toObject().value(QStringLiteral("id")).toInt();
    if (!fid)
        return QString();
    ensureFileDownloaded(fid, 1);
    return filePath(fid);
}

QString TelegramClient::userPhotoPath(qint64 userId)
{
    const QJsonObject photo = m_users.value(userId).value(QStringLiteral("profile_photo")).toObject();
    const int fid = photo.value(QStringLiteral("big")).toObject().value(QStringLiteral("id")).toInt();
    if (!fid)
        return QString();
    ensureFileDownloaded(fid, 2);
    return filePath(fid);
}

QVariantMap TelegramClient::messageInfo(qint64 messageId) const
{
    return m_messages_cache.value(messageId).toVariantMap();
}

QVariantMap TelegramClient::replyPreview(qint64 messageId) const
{
    QVariantMap map;
    const QJsonObject msg = m_messages_cache.value(messageId);
    map.insert(QStringLiteral("senderName"), senderName(msg.value(QStringLiteral("sender_id")).toObject()));
    map.insert(QStringLiteral("text"), plainMessageText(msg));
    map.insert(QStringLiteral("exists"), !msg.isEmpty());
    return map;
}

void TelegramClient::copyToClipboard(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}

QString TelegramClient::clipboardText() const
{
    return QGuiApplication::clipboard()->text();
}

QString TelegramClient::dataDir() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

bool TelegramClient::saveFileToDownloads(int fileId, const QString &fileName)
{
    return !saveFileToDownloadsPath(fileId, fileName).isEmpty();
}

QString TelegramClient::saveFileToDownloadsPath(int fileId, const QString &fileName)
{
    const QString src = filePath(fileId);
    if (src.isEmpty())
        return QString();
    const QString destDir = QDir::homePath() + QStringLiteral("/Downloads");
    QDir().mkpath(destDir);
    const QFileInfo sourceInfo(src);
    const QString baseName = fileName.isEmpty() ? sourceInfo.completeBaseName() : QFileInfo(fileName).completeBaseName();
    const QString suffix = fileName.isEmpty() ? sourceInfo.suffix() : QFileInfo(fileName).suffix();
    QString dest = destDir + QLatin1Char('/') + baseName
            + (suffix.isEmpty() ? QString() : QLatin1Char('.') + suffix);
    int n = 1;
    while (QFile::exists(dest)) {
        dest = destDir + QLatin1Char('/') + baseName + QStringLiteral("_%1").arg(n++)
                + (suffix.isEmpty() ? QString() : QLatin1Char('.') + suffix);
    }
    if (!QFile::copy(src, dest))
        return QString();
    return dest;
}

QVariantList TelegramClient::chatFolders()
{
    const QJsonArray folders = m_options.value(QStringLiteral("chat_folders")).value(QStringLiteral("folders")).toArray();
    QVariantList list;
    for (const QJsonValue &v : folders) {
        const QJsonObject f = v.toObject();
        const QString title = f.value(QStringLiteral("name")).toObject().value(QStringLiteral("text")).toObject().value(QStringLiteral("text")).toString().trimmed();
        if (title.isEmpty())
            continue; // unnamed/localized-only folders are not useful as tabs
        QVariantMap e;
        e.insert(QStringLiteral("id"), f.value(QStringLiteral("id")).toInt());
        e.insert(QStringLiteral("title"), title);
        list.append(e);
    }
    return list;
}

void TelegramClient::setChatFolderFilter(int folderId)
{
    m_folderFilter = folderId;
    if (folderId == 0) {
        resortChatList();
        return;
    }
    QJsonObject loadReq = makeRequest(QStringLiteral("loadChats"));
    loadReq.insert(QStringLiteral("chat_list"), QJsonObject{
        {QStringLiteral("@type"), QStringLiteral("chatListFolder")},
        {QStringLiteral("chat_folder_id"), folderId}});
    loadReq.insert(QStringLiteral("limit"), 100);
    sendRequest(loadReq, [this, folderId](const QJsonObject &) {
        QJsonObject req = makeRequest(QStringLiteral("getChats"));
        req.insert(QStringLiteral("chat_list"), QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("chatListFolder")},
            {QStringLiteral("chat_folder_id"), folderId}});
        req.insert(QStringLiteral("limit"), 100);
        sendRequest(req, [this, folderId](const QJsonObject &resp) {
            if (m_folderFilter != folderId)
                return;
            if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("chats")) {
                const QJsonArray ids = resp.value(QStringLiteral("chat_ids")).toArray();
                QVector<qint64> chatIds;
                for (const QJsonValue &v : ids) {
                    const qint64 id = v.toVariant().toLongLong();
                    chatIds.append(id);
                    ensureChat(id);
                }
                m_chatList.resetChats(chatIds);
            }
        });
    });
}

// ---------------------------------------------------------------------------
// Headless self-test against the Telegram TEST datacenter.
// Test accounts: phone 99966XYYYY, code 11111 (no real SMS involved).
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Sharing from other apps (Sailfish transfer engine)
// ---------------------------------------------------------------------------

void TelegramClient::setPendingShare(const QVariantMap &config)
{
    QVariantList resources;
    const QVariantList raw = config.value(QStringLiteral("resources")).toList();
    const QString sharedDir = dataPath(QStringLiteral("shared"));
    int n = 0;
    for (const QVariant &rv : raw) {
        QVariantMap res;
        QString path;
        QString text;
        QString mime;
        QString name;
        if (rv.type() == QVariant::String) {
            const QString s = rv.toString();
            if (s.startsWith(QLatin1Char('/')) || s.startsWith(QLatin1String("file://")))
                path = s.startsWith(QLatin1String("file://")) ? s.mid(7) : s;
            else
                text = s;
        } else {
            const QVariantMap m = rv.toMap();
            mime = m.value(QStringLiteral("type"), m.value(QStringLiteral("mimeType")).toString()).toString();
            name = m.value(QStringLiteral("name")).toString();
            const QString url = m.value(QStringLiteral("url")).toString();
            if (!url.isEmpty())
                path = url.startsWith(QLatin1String("file://")) ? url.mid(7) : url;
            const QVariant data = m.value(QStringLiteral("data"));
            if (path.isEmpty() && data.isValid()) {
                const QString ds = data.toString();
                if (ds.startsWith(QLatin1Char('/')) || ds.startsWith(QLatin1String("file://")))
                    path = ds.startsWith(QLatin1String("file://")) ? ds.mid(7) : ds;
                else
                    text = ds;
            }
            if (text.isEmpty())
                text = m.value(QStringLiteral("status")).toString();
            if (text.isEmpty())
                text = m.value(QStringLiteral("linkTitle")).toString();
        }
        if (!path.isEmpty() && QFile::exists(path)) {
            const QFileInfo fi(path);
            QString dest = sharedDir + QLatin1Char('/') + fi.fileName();
            if (QFile::exists(dest))
                dest = sharedDir + QStringLiteral("/%1-%2").arg(n++).arg(fi.fileName());
            QFile::copy(path, dest);
            res.insert(QStringLiteral("path"), dest);
            res.insert(QStringLiteral("name"), name.isEmpty() ? fi.fileName() : name);
            if (mime.isEmpty()) {
                const QString suffix = fi.suffix().toLower();
                if (suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg") || suffix == QLatin1String("png"))
                    mime = QStringLiteral("image/") + (suffix == QLatin1String("jpg") ? QStringLiteral("jpeg") : suffix);
                else if (suffix == QLatin1String("mp4")) mime = QStringLiteral("video/mp4");
                else if (suffix == QLatin1String("mp3")) mime = QStringLiteral("audio/mpeg");
                else if (suffix == QLatin1String("ogg")) mime = QStringLiteral("audio/ogg");
                else mime = QStringLiteral("application/octet-stream");
            }
            res.insert(QStringLiteral("mimeType"), mime);
            resources.append(res);
        } else if (!text.isEmpty()) {
            res.insert(QStringLiteral("text"), text);
            res.insert(QStringLiteral("mimeType"), mime.isEmpty() ? QStringLiteral("text/plain") : mime);
            resources.append(res);
        }
    }
    m_pendingShare.clear();
    m_pendingShare.insert(QStringLiteral("resources"), resources);
    m_pendingShare.insert(QStringLiteral("title"), config.value(QStringLiteral("title")).toString());
}

QVariantMap TelegramClient::takePendingShareLocal()
{
    const QVariantMap s = m_pendingShare;
    m_pendingShare.clear();
    return s;
}

QVariantMap TelegramClient::takePendingShare()
{
    if (m_proxyMode) {
        DBusTdJsonClient *dbus = static_cast<DBusTdJsonClient*>(m_td);
        return dbus->takePendingShare();
    }
    return takePendingShareLocal();
}

void TelegramClient::sendSharedTo(qint64 chatId, const QVariantList &resources)
{
    for (const QVariant &rv : resources) {
        const QVariantMap res = rv.toMap();
        const QString mime = res.value(QStringLiteral("mimeType")).toString();
        QJsonObject content;
        if (res.contains(QStringLiteral("text"))) {
            content = inputMessageText(res.value(QStringLiteral("text")).toString());
        } else {
            const QString path = res.value(QStringLiteral("path")).toString();
            if (mime.startsWith(QLatin1String("image/"))) {
                int photoWidth = 0;
                int photoHeight = 0;
                const QString prepared = preparePhoto(path, &photoWidth, &photoHeight);
                if (prepared.isEmpty() || photoWidth <= 0 || photoHeight <= 0) {
                    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageDocument"));
                    content.insert(QStringLiteral("document"), QJsonObject{
                        {QStringLiteral("@type"), QStringLiteral("inputDocument")},
                        {QStringLiteral("document"), inputFile(path)}});
                } else {
                    content.insert(QStringLiteral("@type"), QStringLiteral("inputMessagePhoto"));
                    content.insert(QStringLiteral("photo"), QJsonObject{
                        {QStringLiteral("@type"), QStringLiteral("inputPhoto")},
                        {QStringLiteral("photo"), inputFile(prepared)},
                        {QStringLiteral("width"), photoWidth},
                        {QStringLiteral("height"), photoHeight}});
                }
            } else if (mime.startsWith(QLatin1String("video/"))) {
                content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageVideo"));
                content.insert(QStringLiteral("video"), QJsonObject{
                    {QStringLiteral("@type"), QStringLiteral("inputVideo")},
                    {QStringLiteral("video"), inputFile(path)},
                    {QStringLiteral("supports_streaming"), true}});
            } else if (mime.startsWith(QLatin1String("audio/"))) {
                content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageAudio"));
                content.insert(QStringLiteral("audio"), QJsonObject{
                    {QStringLiteral("@type"), QStringLiteral("inputAudio")},
                    {QStringLiteral("audio"), inputFile(path)}});
            } else {
                content.insert(QStringLiteral("@type"), QStringLiteral("inputMessageDocument"));
                content.insert(QStringLiteral("document"), QJsonObject{
                    {QStringLiteral("@type"), QStringLiteral("inputDocument")},
                    {QStringLiteral("document"), inputFile(path)}});
            }
        }
        QJsonObject req = makeRequest(QStringLiteral("sendMessage"));
        req.insert(QStringLiteral("chat_id"), chatId);
        req.insert(QStringLiteral("options"), sendOptions());
        req.insert(QStringLiteral("input_message_content"), content);
        sendRequest(req, [this](const QJsonObject &resp) {
            if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
                emit operationFailed(QStringLiteral("share"), resp.value(QStringLiteral("message")).toString());
            else
                emit operationOk(QStringLiteral("shared"));
        });
    }
}

// ---------------------------------------------------------------------------
// Group administration extras
// ---------------------------------------------------------------------------

void TelegramClient::setChatPermissions(qint64 chatId, const QVariantMap &perms)
{
    QJsonObject p;
    p.insert(QStringLiteral("can_send_basic_messages"), perms.value(QStringLiteral("basic"), true).toBool());
    p.insert(QStringLiteral("can_send_audios"), perms.value(QStringLiteral("audios"), true).toBool());
    p.insert(QStringLiteral("can_send_documents"), perms.value(QStringLiteral("documents"), true).toBool());
    p.insert(QStringLiteral("can_send_photos"), perms.value(QStringLiteral("photos"), true).toBool());
    p.insert(QStringLiteral("can_send_videos"), perms.value(QStringLiteral("videos"), true).toBool());
    p.insert(QStringLiteral("can_send_video_notes"), perms.value(QStringLiteral("videoNotes"), true).toBool());
    p.insert(QStringLiteral("can_send_voice_notes"), perms.value(QStringLiteral("voiceNotes"), true).toBool());
    p.insert(QStringLiteral("can_send_polls"), perms.value(QStringLiteral("polls"), true).toBool());
    p.insert(QStringLiteral("can_send_other_messages"), perms.value(QStringLiteral("other"), true).toBool());
    p.insert(QStringLiteral("can_add_link_previews"), perms.value(QStringLiteral("linkPreviews"), true).toBool());
    p.insert(QStringLiteral("can_react_to_messages"), perms.value(QStringLiteral("react"), true).toBool());
    p.insert(QStringLiteral("can_change_info"), perms.value(QStringLiteral("changeInfo"), false).toBool());
    p.insert(QStringLiteral("can_invite_users"), perms.value(QStringLiteral("invite"), true).toBool());
    p.insert(QStringLiteral("can_pin_messages"), perms.value(QStringLiteral("pin"), false).toBool());
    p.insert(QStringLiteral("can_create_topics"), perms.value(QStringLiteral("topics"), false).toBool());
    QJsonObject req = makeRequest(QStringLiteral("setChatPermissions"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("permissions"), p);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("permissions"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("permissions"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::setSlowMode(qint64 chatId, int seconds)
{
    QJsonObject req = makeRequest(QStringLiteral("setChatSlowModeDelay"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("slow_mode_delay"), seconds);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("slowMode"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("slowMode"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::setDiscussionGroup(qint64 chatId, qint64 discussionChatId)
{
    QJsonObject req = makeRequest(QStringLiteral("setChatDiscussionGroup"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("discussion_chat_id"), discussionChatId);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("discussionGroup"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("discussionGroup"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::loadChatStatistics(qint64 chatId)
{
    QJsonObject req = makeRequest(QStringLiteral("getChatStatistics"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("is_dark"), true);
    sendRequest(req, [this](const QJsonObject &resp) {
        const QString t = resp.value(QStringLiteral("@type")).toString();
        if (t != QLatin1String("chatStatisticsSupergroup") && t != QLatin1String("chatStatisticsChannel"))
            return;
        QVariantMap stats;
        stats.insert(QStringLiteral("type"), t);
        auto value = [&resp](const char *name) {
            return resp.value(QLatin1String(name)).toObject().value(QStringLiteral("value")).toDouble();
        };
        stats.insert(QStringLiteral("memberCount"), value("member_count"));
        if (t == QLatin1String("chatStatisticsSupergroup")) {
            stats.insert(QStringLiteral("messageCount"), value("message_count"));
            stats.insert(QStringLiteral("viewerCount"), value("viewer_count"));
            stats.insert(QStringLiteral("senderCount"), value("sender_count"));
            const QJsonArray top = resp.value(QStringLiteral("top_senders")).toArray();
            QVariantList senders;
            for (const QJsonValue &v : top) {
                const QJsonObject s = v.toObject();
                QVariantMap e;
                const QJsonObject sender = s.value(QStringLiteral("sender_id")).toObject();
                const qint64 uid = sender.value(QStringLiteral("user_id")).toVariant().toLongLong();
                ensureUser(uid);
                e.insert(QStringLiteral("name"), userDisplayName(uid));
                e.insert(QStringLiteral("messages"), s.value(QStringLiteral("message_count")).toInt());
                senders.append(e);
            }
            stats.insert(QStringLiteral("topSenders"), senders);
        } else {
            stats.insert(QStringLiteral("meanViews"), value("mean_message_view_count"));
            stats.insert(QStringLiteral("meanShares"), value("mean_message_share_count"));
            stats.insert(QStringLiteral("meanReactions"), value("mean_message_reaction_count"));
            stats.insert(QStringLiteral("notificationsPct"),
                         resp.value(QStringLiteral("enabled_notifications_percentage")).toDouble());
        }
        emit statisticsReady(stats);
    });
}

void TelegramClient::loadChatEventLog(qint64 chatId)
{
    QJsonObject filters;
    const char *keys[] = {"message_edits", "message_deletions", "message_pins", "member_joins",
                          "member_leaves", "member_invites", "member_promotions", "member_restrictions",
                          "member_tag_changes", "info_changes", "setting_changes", "invite_link_changes",
                          "video_chat_changes", "forum_changes", "subscription_extensions"};
    for (const char *k : keys)
        filters.insert(QLatin1String(k), true);

    QJsonObject req = makeRequest(QStringLiteral("getChatEventLog"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("query"), QString());
    req.insert(QStringLiteral("from_event_id"), QStringLiteral("0"));
    req.insert(QStringLiteral("limit"), 50);
    req.insert(QStringLiteral("filters"), filters);
    req.insert(QStringLiteral("user_ids"), QJsonArray());
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("chatEvents"))
            return;
        const QJsonArray events = resp.value(QStringLiteral("events")).toArray();
        QVariantList list;
        for (const QJsonValue &v : events) {
            const QJsonObject e = v.toObject();
            const QJsonObject action = e.value(QStringLiteral("action")).toObject();
            const QString type = action.value(QStringLiteral("@type")).toString();
            QString desc;
            if (type == QLatin1String("chatEventMessageEdited")) desc = "editó un mensaje";
            else if (type == QLatin1String("chatEventMessageDeleted")) desc = "eliminó un mensaje";
            else if (type == QLatin1String("chatEventMessagePinned")) desc = "fijó un mensaje";
            else if (type == QLatin1String("chatEventMessageUnpinned")) desc = "desfijó un mensaje";
            else if (type == QLatin1String("chatEventPollStopped")) desc = "detuvo una encuesta";
            else if (type == QLatin1String("chatEventMemberJoined")) desc = "se unió al grupo";
            else if (type == QLatin1String("chatEventMemberJoinedByInviteLink")) desc = "se unió por enlace";
            else if (type == QLatin1String("chatEventMemberJoinedByRequest")) desc = "se unió por solicitud";
            else if (type == QLatin1String("chatEventMemberLeft")) desc = "abandonó el grupo";
            else if (type == QLatin1String("chatEventMemberInvited")) desc = "invitó a un miembro";
            else if (type == QLatin1String("chatEventMemberPromoted")) desc = "promovió a un administrador";
            else if (type == QLatin1String("chatEventMemberRestricted")) desc = "restringió a un miembro";
            else if (type == QLatin1String("chatEventMemberBanned")) desc = "baneó a un miembro";
            else if (type == QLatin1String("chatEventTitleChanged")) desc = "cambió el título";
            else if (type == QLatin1String("chatEventPhotoChanged")) desc = "cambió la foto";
            else if (type == QLatin1String("chatEventDescriptionChanged")) desc = "cambió la descripción";
            else if (type == QLatin1String("chatEventUsernameChanged")) desc = "cambió el usuario público";
            else if (type == QLatin1String("chatEventPermissionsChanged")) desc = "cambió los permisos";
            else if (type == QLatin1String("chatEventSlowModeDelayChanged")) desc = "cambió el modo lento";
            else if (type == QLatin1String("chatEventInviteLinkCreated")) desc = "creó un enlace de invitación";
            else if (type == QLatin1String("chatEventInviteLinkRevoked")) desc = "revocó un enlace de invitación";
            else if (type == QLatin1String("chatEventLocationChanged")) desc = "cambió la ubicación";
            else if (type == QLatin1String("chatEventLinkedChatChanged")) desc = "cambió el chat vinculado";
            else if (type == QLatin1String("chatEventSignMessagesToggled")) desc = "cambió la firma de mensajes";
            else desc = type.mid(9); // strip "chatEvent"

            QVariantMap item;
            item.insert(QStringLiteral("id"), e.value(QStringLiteral("id")).toString());
            item.insert(QStringLiteral("date"), e.value(QStringLiteral("date")).toVariant().toLongLong());
            const QJsonObject member = e.value(QStringLiteral("member_id")).toObject();
            qint64 actorId = member.value(QStringLiteral("user_id")).toVariant().toLongLong();
            if (actorId) {
                ensureUser(actorId);
                item.insert(QStringLiteral("actor"), userDisplayName(actorId));
            } else {
                item.insert(QStringLiteral("actor"), m_chats.value(member.value(QStringLiteral("chat_id")).toVariant().toLongLong()).value(QStringLiteral("title")).toString());
            }
            item.insert(QStringLiteral("description"), desc);
            list.append(item);
        }
        emit eventsReady(list);
    }, true);
}

void TelegramClient::setChatBackground(qint64 chatId, const QString &imagePath)
{
    QJsonObject req = makeRequest(QStringLiteral("setChatBackground"));
    req.insert(QStringLiteral("chat_id"), chatId);
    if (imagePath.isEmpty()) {
        req.insert(QStringLiteral("background"), QJsonValue::Null);
        req.insert(QStringLiteral("type"), QJsonValue::Null);
    } else {
        req.insert(QStringLiteral("background"), QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("inputBackgroundLocal")},
            {QStringLiteral("background"), inputFile(imagePath)}});
        req.insert(QStringLiteral("type"), QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("backgroundTypeWallpaper")},
            {QStringLiteral("is_blurred"), false},
            {QStringLiteral("is_moving"), false}});
    }
    req.insert(QStringLiteral("dark_theme_dimming"), 0);
    req.insert(QStringLiteral("only_for_self"), true);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("background"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("background"), resp.value(QStringLiteral("message")).toString());
    });
}

void TelegramClient::setChatAutoDelete(qint64 chatId, int seconds)
{
    QJsonObject req = makeRequest(QStringLiteral("setChatMessageAutoDeleteTime"));
    req.insert(QStringLiteral("chat_id"), chatId);
    req.insert(QStringLiteral("message_auto_delete_time"), seconds);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit operationOk(QStringLiteral("autoDelete"));
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("autoDelete"), resp.value(QStringLiteral("message")).toString());
    });
}

// ---------------------------------------------------------------------------
// Stories
// ---------------------------------------------------------------------------

QVariantList TelegramClient::storyChats()
{
    QVariantList list;
    for (auto it = m_activeStories.constBegin(); it != m_activeStories.constEnd(); ++it) {
        const QJsonObject as = it.value();
        const QJsonArray stories = as.value(QStringLiteral("stories")).toArray();
        if (stories.isEmpty())
            continue;
        const qint64 chatId = it.key();
        QVariantMap e;
        e.insert(QStringLiteral("chatId"), chatId);
        e.insert(QStringLiteral("title"), m_chats.value(chatId).value(QStringLiteral("title")).toString());
        const int fid = m_chats.value(chatId).value(QStringLiteral("photo")).toObject()
                .value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
        if (fid) {
            ensureFileDownloaded(fid, 1);
            e.insert(QStringLiteral("photoPath"), filePath(fid));
        } else {
            e.insert(QStringLiteral("photoPath"), QString());
        }
        e.insert(QStringLiteral("initials"), chatInitials(e.value(QStringLiteral("title")).toString()));
        e.insert(QStringLiteral("avatarColor"), avatarColor(e.value(QStringLiteral("title")).toString()));
        e.insert(QStringLiteral("storyCount"), stories.size());
        int maxId = 0;
        for (const QJsonValue &v : stories)
            maxId = qMax(maxId, v.toObject().value(QStringLiteral("story_id")).toInt());
        e.insert(QStringLiteral("hasUnread"), maxId > as.value(QStringLiteral("max_read_story_id")).toInt());
        e.insert(QStringLiteral("order"), as.value(QStringLiteral("order")).toString().toLongLong());
        e.insert(QStringLiteral("isOwn"), chatId == m_myId || m_chats.value(chatId).value(QStringLiteral("type")).toObject().value(QStringLiteral("user_id")).toVariant().toLongLong() == m_myId);
        list.append(e);
    }
    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("order")).toLongLong() > b.toMap().value(QStringLiteral("order")).toLongLong();
    });
    return list;
}

void TelegramClient::loadStories(qint64 chatId)
{
    QJsonObject req = makeRequest(QStringLiteral("getChatActiveStories"));
    req.insert(QStringLiteral("chat_id"), chatId);
    sendRequest(req, [this, chatId](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() != QLatin1String("chatActiveStories"))
            return;
        const QJsonArray infos = resp.value(QStringLiteral("stories")).toArray();
        if (infos.isEmpty()) {
            emit storiesReady(chatId, QVariantList());
            return;
        }
        // Fetch each story's content; collect when all arrive.
        auto collected = QSharedPointer<QVariantList>::create();
        auto remaining = QSharedPointer<int>::create(infos.size());
        for (const QJsonValue &v : infos) {
            const int storyId = v.toObject().value(QStringLiteral("story_id")).toInt();
            QJsonObject sreq = makeRequest(QStringLiteral("getStory"));
            sreq.insert(QStringLiteral("story_poster_chat_id"), chatId);
            sreq.insert(QStringLiteral("story_id"), storyId);
            sreq.insert(QStringLiteral("only_local"), false);
            sendRequest(sreq, [this, chatId, collected, remaining](const QJsonObject &sresp) {
                if (sresp.value(QStringLiteral("@type")).toString() == QLatin1String("story")) {
                    const QJsonObject story = sresp;
                    const QJsonObject content = story.value(QStringLiteral("content")).toObject();
                    const QString ct = content.value(QStringLiteral("@type")).toString();
                    QVariantMap e;
                    e.insert(QStringLiteral("id"), story.value(QStringLiteral("id")).toInt());
                    e.insert(QStringLiteral("date"), story.value(QStringLiteral("date")).toVariant().toLongLong());
                    e.insert(QStringLiteral("caption"), story.value(QStringLiteral("caption")).toObject().value(QStringLiteral("text")).toString());
                    e.insert(QStringLiteral("canBeDeleted"), story.value(QStringLiteral("can_be_deleted")).toBool());
                    e.insert(QStringLiteral("reactionCount"), story.value(QStringLiteral("interaction_info")).toObject().value(QStringLiteral("reaction_count")).toInt());
                    const QJsonObject chosen = story.value(QStringLiteral("chosen_reaction_type")).toObject();
                    e.insert(QStringLiteral("chosenReaction"), chosen.value(QStringLiteral("@type")).toString() == QLatin1String("reactionTypeEmoji") ? chosen.value(QStringLiteral("emoji")).toString() : QString());
                    e.insert(QStringLiteral("contentType"), ct == QLatin1String("storyContentPhoto") ? QStringLiteral("photo") : QStringLiteral("video"));
                    int fid = 0;
                    if (ct == QLatin1String("storyContentPhoto")) {
                        const QJsonArray sizes = content.value(QStringLiteral("photo")).toObject().value(QStringLiteral("sizes")).toArray();
                        if (!sizes.isEmpty())
                            fid = sizes.last().toObject().value(QStringLiteral("photo")).toObject().value(QStringLiteral("id")).toInt();
                    } else {
                        fid = content.value(QStringLiteral("video")).toObject().value(QStringLiteral("video")).toObject().value(QStringLiteral("id")).toInt();
                    }
                    if (fid) {
                        ensureFileDownloaded(fid, 3);
                        e.insert(QStringLiteral("fileId"), fid);
                        e.insert(QStringLiteral("filePath"), filePath(fid));
                    }
                    collected->append(e);
                }
                (*remaining)--;
                if (*remaining == 0) {
                    std::sort(collected->begin(), collected->end(), [](const QVariant &a, const QVariant &b) {
                        return a.toMap().value(QStringLiteral("id")).toInt() < b.toMap().value(QStringLiteral("id")).toInt();
                    });
                    emit storiesReady(chatId, *collected);
                }
            });
        }
    });
}

void TelegramClient::postStory(const QString &photoPath, const QString &caption, int privacy, int activePeriod)
{
    if (!m_myId)
        return;
    QJsonObject chatReq = makeRequest(QStringLiteral("createPrivateChat"));
    chatReq.insert(QStringLiteral("user_id"), m_myId);
    chatReq.insert(QStringLiteral("force"), false);
    sendRequest(chatReq, [this, photoPath, caption, privacy, activePeriod](const QJsonObject &chatResp) {
        if (chatResp.value(QStringLiteral("@type")).toString() != QLatin1String("chat"))
            return;
        const qint64 chatId = chatResp.value(QStringLiteral("id")).toVariant().toLongLong();
        QJsonObject req = makeRequest(QStringLiteral("postStory"));
        req.insert(QStringLiteral("chat_id"), chatId);
        req.insert(QStringLiteral("content"), QJsonObject{
            {QStringLiteral("@type"), QStringLiteral("inputStoryContentPhoto")},
            {QStringLiteral("photo"), inputFile(photoPath)}});
        req.insert(QStringLiteral("caption"), QJsonObject{{QStringLiteral("text"), caption}});
        QString privacyType = QStringLiteral("storyPrivacySettingsEveryone");
        if (privacy == 1) privacyType = QStringLiteral("storyPrivacySettingsContacts");
        else if (privacy == 2) privacyType = QStringLiteral("storyPrivacySettingsCloseFriends");
        req.insert(QStringLiteral("privacy_settings"), QJsonObject{{QStringLiteral("@type"), privacyType}});
        req.insert(QStringLiteral("active_period"), activePeriod > 0 ? activePeriod : 86400);
        req.insert(QStringLiteral("is_posted_to_chat_page"), false);
        req.insert(QStringLiteral("protect_content"), false);
        sendRequest(req, [this](const QJsonObject &resp) {
            if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("story"))
                emit storyPosted();
            else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
                emit operationFailed(QStringLiteral("postStory"), resp.value(QStringLiteral("message")).toString());
        });
    });
}

void TelegramClient::deleteStory(qint64 chatId, int storyId)
{
    QJsonObject req = makeRequest(QStringLiteral("deleteStory"));
    req.insert(QStringLiteral("story_poster_chat_id"), chatId);
    req.insert(QStringLiteral("story_id"), storyId);
    sendRequest(req, [this](const QJsonObject &resp) {
        if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("ok"))
            emit storiesChanged();
        else if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
            emit operationFailed(QStringLiteral("deleteStory"), resp.value(QStringLiteral("message")).toString());
    });
}

// ---------------------------------------------------------------------------
// Headless self-test.
//
// Modes (environment variables):
//  - default: connection test against PRODUCTION Telegram DC. Verifies TDLib
//    init, MTProto handshake, connectionStateReady and reaching the phone
//    number authorization step. No account needed.
//    NOTE: Telegram disabled the 99966XYYYY test accounts in Jan 2026
//    (tdlib/td#3083), so fake-number login is no longer possible.
//  - SAILGRAM_TEST_PHONE=<number>: full E2E with a real account. After the
//    code is requested, write it to
//    ~/.local/share/org.hensip/harbour-sailgram/selftest-code.txt
//    (the code arrives in your Telegram app). Optionally SAILGRAM_TEST_PASSWORD
//    for 2FA. The test sends/edits/deletes a message in Saved Messages.
//  - SAILGRAM_BOT_TOKEN=<token> [+ SAILGRAM_TEST_CHAT=<chat_id>]: bot login;
//    verifies getMe and (if chat given) sendMessage/edit/delete in that chat.
// ---------------------------------------------------------------------------

int TelegramClient::runSelfTest()
{
    m_selfTest = true;
    m_useTestDc = false; // test accounts are disabled server-side; use production

    const QByteArray envPhone = qgetenv("SAILGRAM_TEST_PHONE");
    const QByteArray envPassword = qgetenv("SAILGRAM_TEST_PASSWORD");
    const QByteArray envBotToken = qgetenv("SAILGRAM_BOT_TOKEN");
    const QByteArray envChat = qgetenv("SAILGRAM_TEST_CHAT");

    enum Mode { ConnectionOnly, RealAccount, Bot } mode = ConnectionOnly;
    if (!envBotToken.isEmpty())
        mode = Bot;
    else if (!envPhone.isEmpty())
        mode = RealAccount;

    QElapsedTimer elapsed;
    elapsed.start();
    bool ok = false;
    QString failReason;
    qint64 testChatId = envChat.isEmpty() ? 0 : envChat.toLongLong();
    qint64 sentMessageId = 0;
    bool connectionVerified = false;
    bool codeRequested = false;
    int codeAttempts = 0;
    qint64 lastCodeSubmit = -10000;
    const QString codeFilePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
            + QStringLiteral("/selftest-code.txt");

    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeout.start(mode == ConnectionOnly ? 90000 : 300000);

    auto finish = [&](bool success, const QString &reason) {
        ok = success;
        failReason = reason;
        loop.quit();
    };

    // Poll for the code file in RealAccount mode.
    QTimer codePoll;
    codePoll.setInterval(1000);
    QObject::connect(&codePoll, &QTimer::timeout, [&]() {
        if (mode != RealAccount || !codeRequested)
            return;
        QFile f(codeFilePath);
        if (f.exists() && f.open(QIODevice::ReadOnly)) {
            const QString code = QString::fromUtf8(f.readAll()).trimmed();
            f.close();
            if (!code.isEmpty() && elapsed.elapsed() - lastCodeSubmit > 1500) {
                fprintf(stderr, "[selftest] submitting code from file\n");
                codeAttempts++;
                lastCodeSubmit = elapsed.elapsed();
                submitCode(code);
                f.remove();
            }
        }
    });
    codePoll.start();

    auto startMessagingTest = [&](qint64 chatId) {
        testChatId = chatId;
        fprintf(stderr, "[selftest] messaging test chat=%lld\n", chatId);
        openChat(chatId);
        QTimer::singleShot(2000, [&]() {
            sendText(QStringLiteral("Sailgram selftest ") + QString::number(QDateTime::currentDateTime().toMSecsSinceEpoch()));
        });
    };

    QObject::connect(this, &TelegramClient::connectionStateChanged, [&]() {
        fprintf(stderr, "[selftest] connectionState=%s\n", qPrintable(m_connectionState));
        if (m_connectionState == QLatin1String("ready") && !connectionVerified) {
            connectionVerified = true;
            fprintf(stderr, "[selftest] MTProto connection to Telegram OK\n");
            // Synchronous execute API check (works pre-auth).
            QJsonObject ge = makeRequest(QStringLiteral("getTextEntities"));
            ge.insert(QStringLiteral("text"), QStringLiteral("hola **mundo** https://telegram.org"));
            const QJsonObject ents = m_td->execute(ge);
            if (ents.value(QStringLiteral("@type")).toString() == QLatin1String("textEntities")) {
                fprintf(stderr, "[selftest] getTextEntities OK (%d entities)\n",
                        ents.value(QStringLiteral("entities")).toArray().size());
            } else {
                finish(false, QStringLiteral("getTextEntities execute failed"));
                return;
            }
            if (mode == ConnectionOnly) {
                // Wait until auth state is waitPhoneNumber (or ready), then pass.
                if (m_authState == QLatin1String("waitPhoneNumber") || m_authState == QLatin1String("ready")) {
                    fprintf(stderr, "[selftest] PASS: connection + auth flow ready (%lld ms)\n", elapsed.elapsed());
                    finish(true, QString());
                }
            }
        }
    });

    QObject::connect(this, &TelegramClient::authStateChanged, [&]() {
        const QString st = m_authState;
        fprintf(stderr, "[selftest] authState=%s\n", qPrintable(st));
        if (mode == ConnectionOnly) {
            if ((st == QLatin1String("waitPhoneNumber") || st == QLatin1String("ready")) && connectionVerified) {
                fprintf(stderr, "[selftest] PASS: connection + auth flow ready (%lld ms)\n", elapsed.elapsed());
                finish(true, QString());
            }
            return;
        }
        if (st == QLatin1String("waitPhoneNumber")) {
            if (mode == Bot) {
                QJsonObject req = makeRequest(QStringLiteral("checkAuthenticationBotToken"));
                req.insert(QStringLiteral("token"), QString::fromUtf8(envBotToken));
                sendRequest(req, [&](const QJsonObject &resp) {
                    if (resp.value(QStringLiteral("@type")).toString() == QLatin1String("error"))
                        finish(false, QStringLiteral("bot token: ") + resp.value(QStringLiteral("message")).toString());
                });
            } else {
                submitPhone(QString::fromUtf8(envPhone));
            }
        } else if (st == QLatin1String("waitCode")) {
            codeRequested = true;
            fprintf(stderr, "[selftest] write the received code to %s\n", qPrintable(codeFilePath));
        } else if (st == QLatin1String("waitPassword")) {
            if (!envPassword.isEmpty())
                submitPassword(QString::fromUtf8(envPassword));
            else
                finish(false, QStringLiteral("2FA password required (set SAILGRAM_TEST_PASSWORD)"));
        } else if (st == QLatin1String("waitRegistration")) {
            finish(false, QStringLiteral("account does not exist; register it in an official app first"));
        } else if (st == QLatin1String("ready")) {
            fprintf(stderr, "[selftest] authorized (waiting for getMe)\n");
        } else if (st == QLatin1String("closed")) {
            if (sentMessageId || mode == ConnectionOnly)
                finish(true, QString());
        }
    });

    QObject::connect(this, &TelegramClient::meChanged, [&]() {
        if (m_myId && m_authState == QLatin1String("ready") && !testChatId) {
            fprintf(stderr, "[selftest] authorized as %lld (%s)\n", m_myId, qPrintable(myName()));
            if (mode == Bot) {
                if (envChat.isEmpty()) {
                    fprintf(stderr, "[selftest] PASS: bot login OK (%lld ms)\n", elapsed.elapsed());
                    finish(true, QString());
                }
                // with chat: startMessagingTest already triggered via chatCreated? no:
            } else {
                createSavedMessagesChat();
            }
        }
    });

    QObject::connect(this, &TelegramClient::chatCreated, [&](qint64 chatId) {
        startMessagingTest(chatId);
    });

    // Bot mode with explicit chat: start once authorized.
    QObject::connect(this, &TelegramClient::authStateChanged, [&]() {
        if (mode == Bot && m_authState == QLatin1String("ready") && testChatId && !sentMessageId) {
            QTimer::singleShot(1500, [&]() {
                if (!sentMessageId)
                    startMessagingTest(testChatId);
            });
        }
    });

    QObject::connect(this, &TelegramClient::messageSent, [&](qint64 chatId) {
        if (chatId != testChatId || sentMessageId)
            return;
        const int n = m_messages.rowCount();
        for (int i = 0; i < n; ++i) {
            const qint64 id = m_messages.messageIdAt(i);
            const QJsonObject msg = m_messages_cache.value(id);
            if (msg.value(QStringLiteral("is_outgoing")).toBool()
                    && plainMessageText(msg).startsWith(QLatin1String("Sailgram selftest"))) {
                sentMessageId = id;
                break;
            }
        }
        if (!sentMessageId) {
            finish(false, QStringLiteral("sent message not found in model"));
            return;
        }
        fprintf(stderr, "[selftest] message sent id=%lld\n", sentMessageId);
        QJsonObject req = makeRequest(QStringLiteral("getChatHistory"));
        req.insert(QStringLiteral("chat_id"), testChatId);
        req.insert(QStringLiteral("from_message_id"), 0);
        req.insert(QStringLiteral("offset"), 0);
        req.insert(QStringLiteral("limit"), 10);
        req.insert(QStringLiteral("only_local"), false);
        sendRequest(req, [&](const QJsonObject &resp) {
            const QJsonArray msgs = resp.value(QStringLiteral("messages")).toArray();
            bool verified = false;
            for (const QJsonValue &v : msgs) {
                if (v.toObject().value(QStringLiteral("id")).toVariant().toLongLong() == sentMessageId) {
                    verified = true;
                    break;
                }
            }
            if (!verified) {
                finish(false, QStringLiteral("message not in history"));
                return;
            }
            fprintf(stderr, "[selftest] history verified\n");
            editMessageText(sentMessageId, QStringLiteral("Sailgram selftest EDITED"));
            QTimer::singleShot(3000, [&]() {
                const QString txt = plainMessageText(m_messages_cache.value(sentMessageId));
                if (!txt.contains(QLatin1String("EDITED"))) {
                    finish(false, QStringLiteral("edit not applied: ") + txt);
                    return;
                }
                fprintf(stderr, "[selftest] edit verified\n");
                deleteMessages(QVariantList{sentMessageId}, true);
                QTimer::singleShot(3000, [&]() {
                    if (m_messages_cache.contains(sentMessageId)) {
                        finish(false, QStringLiteral("delete not applied"));
                        return;
                    }
                    fprintf(stderr, "[selftest] delete verified\n");
                    fprintf(stderr, "[selftest] PASS: full E2E (%lld ms)\n", elapsed.elapsed());
                    if (mode == Bot)
                        finish(true, QString());
                    else
                        logout();
                });
            });
        });
    });

    QObject::connect(this, &TelegramClient::operationFailed, [&](const QString &op, const QString &err) {
        finish(false, op + QStringLiteral(": ") + err);
    });
    QObject::connect(this, &TelegramClient::lastErrorChanged, [&]() {
        if (!m_lastError.isEmpty())
            fprintf(stderr, "[selftest] error: %s\n", qPrintable(m_lastError));
        if (mode == RealAccount && m_lastError.contains(QLatin1String("PHONE_CODE_INVALID")))
            fprintf(stderr, "[selftest] invalid code; write the correct one to %s\n", qPrintable(codeFilePath));
    });

    fprintf(stderr, "[selftest] mode=%s starting TDLib (production DC)\n",
            mode == ConnectionOnly ? "connection" : mode == Bot ? "bot" : "real-account");

    // rlottie render check (animated TGS stickers): render a synthetic Lottie.
    {
        const QString lottiePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                + QStringLiteral("/selftest-lottie.json");
        QFile lf(lottiePath);
        if (lf.open(QIODevice::WriteOnly)) {
            lf.write("{\"v\":\"5.5.7\",\"fr\":30,\"ip\":0,\"op\":30,\"w\":100,\"h\":100,"
                     "\"layers\":[{\"ty\":4,\"ip\":0,\"op\":30,\"st\":0,\"shapes\":["
                     "{\"ty\":\"el\",\"p\":{\"a\":0,\"k\":[50,50]},\"s\":{\"a\":0,\"k\":[50,50]}},"
                     "{\"ty\":\"fl\",\"c\":{\"a\":0,\"k\":[1,0,0,1]},\"o\":{\"a\":0,\"k\":100}}]}]}");
            lf.close();
        }
        const QVariantMap li = LottieImageProvider::info(lottiePath);
        LottieImageProvider provider;
        QSize sz;
        const QImage frame = provider.requestImage(
                QString::fromUtf8(QUrl::toPercentEncoding(lottiePath)) + QStringLiteral("|0|64"), &sz, QSize(64, 64));
        if (li.value(QStringLiteral("frames")).toInt() > 0 && !frame.isNull()) {
            fprintf(stderr, "[selftest] rlottie render OK (%d frames, %dx%d)\n",
                    li.value(QStringLiteral("frames")).toInt(), frame.width(), frame.height());
        } else {
            fprintf(stderr, "[selftest] WARNING: rlottie render failed\n");
        }
    }

    start();
    loop.exec();
    codePoll.stop();

    if (!ok && failReason.isEmpty())
        failReason = QStringLiteral("timeout");
    if (!ok)
        fprintf(stderr, "[selftest] FAIL: %s\n", qPrintable(failReason));
    if (m_td)
        m_td->stopClient();
    return ok ? 0 : 1;
}
