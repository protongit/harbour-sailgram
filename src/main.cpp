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
#include "voicerecorder.h"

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
        if (qstrcmp(argv[i], "--historytest") == 0) {
            // Verifies the production chat-history path through the daemon:
            // open the first chat of the list and report the loaded rows.
            QCoreApplication hApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(120000);
            bool pass = false;
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            QObject::connect(&client, &TelegramClient::authStateChanged, [&]() {
                qInfo() << "[historytest] authState" << client.authState();
                if (client.authState() == "ready")
                    poll->start();
            });
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (client.chatList()->rowCount() == 0)
                    return;
                const qint64 chatId = client.chatList()->chatIdAt(0);
                const QString title = client.chatList()->data(client.chatList()->index(0),
                                                              ChatListModel::TitleRole).toString();
                poll->stop();
                qInfo() << "[historytest] opening chat" << chatId << title;
                QObject::connect(&client, &TelegramClient::loadingHistoryChanged, [&, title]() {
                    if (client.loadingHistory() || client.messages()->rowCount() <= 5)
                        return;
                    const int rows = client.messages()->rowCount();
                    qInfo() << "[historytest] PASS: loaded" << rows << "messages for" << title;
                    pass = true;
                    loop.quit();
                });
                QTimer::singleShot(15000, &loop, [&, title]() {
                    const int rows = client.messages()->rowCount();
                    if (rows > 1) {
                        qInfo() << "[historytest] PASS (settle):" << rows << "messages for" << title;
                        pass = true;
                    } else {
                        qInfo() << "[historytest] FAIL: rows" << rows << "for" << title;
                    }
                    loop.quit();
                });
                client.openChat(chatId);
            });
            client.start();
            loop.exec();
            if (!pass)
                qInfo() << "[historytest] FAIL";
            client.closeChat();
            return pass ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--readtest") == 0) {
            // Verifies "mark as read" without opening the chat.
            QCoreApplication rApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(90000);
            bool pass = false;
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            QObject::connect(&client, &TelegramClient::authStateChanged, [&]() {
                if (client.authState() == "ready")
                    poll->start();
            });
            QObject::connect(&client, &TelegramClient::operationOk, [&](const QString &op) {
                if (op == "markRead") {
                    pass = true;
                    qInfo() << "[readtest] PASS: viewMessages accepted";
                    loop.quit();
                }
            });
            QObject::connect(&client, &TelegramClient::operationFailed, [&](const QString &op, const QString &err) {
                qInfo() << "[readtest] FAIL:" << op << err;
                loop.quit();
            });
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (client.chatList()->rowCount() == 0)
                    return;
                poll->stop();
                qint64 chatId = 0;
                int unread = 0;
                QString title;
                for (int i = 0; i < client.chatList()->rowCount(); ++i) {
                    const int u = client.chatList()->data(client.chatList()->index(i),
                                                          ChatListModel::UnreadCountRole).toInt();
                    if (u > 0) {
                        chatId = client.chatList()->chatIdAt(i);
                        unread = u;
                        title = client.chatList()->data(client.chatList()->index(i),
                                                        ChatListModel::TitleRole).toString();
                        break;
                    }
                }
                if (!chatId) {
                    chatId = client.chatList()->chatIdAt(0);
                    title = client.chatList()->data(client.chatList()->index(0),
                                                    ChatListModel::TitleRole).toString();
                }
                qInfo() << "[readtest] marking" << title << "unread=" << unread;
                client.markChatAsRead(chatId);
            });
            client.start();
            loop.exec();
            if (!pass)
                qInfo() << "[readtest] FAIL";
            return pass ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--filtertest") == 0) {
            // Verifies the in-place chat list filter.
            QCoreApplication fApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(90000);
            bool pass = false;
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            QObject::connect(&client, &TelegramClient::authStateChanged, [&]() {
                if (client.authState() == "ready")
                    poll->start();
            });
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (client.chatList()->rowCount() == 0)
                    return;
                poll->stop();
                const int total = client.chatList()->rowCount();
                // Pick the first chat title and filter by its first word.
                const QString title = client.chatList()->data(client.chatList()->index(0),
                                                               ChatListModel::TitleRole).toString();
                const QString needle = title.split(QLatin1Char(' ')).first();
                client.filterChatList(needle);
                const int filtered = client.chatList()->rowCount();
                bool allMatch = filtered > 0;
                for (int i = 0; i < filtered; ++i) {
                    const QString t = client.chatList()->data(client.chatList()->index(i),
                                                              ChatListModel::TitleRole).toString();
                    if (!t.contains(needle, Qt::CaseInsensitive))
                        allMatch = false;
                }
                client.filterChatList("");
                const int restored = client.chatList()->rowCount();
                pass = allMatch && restored == total;
                qInfo() << "[filtertest]" << (pass ? "PASS" : "FAIL")
                        << "total" << total << "needle" << needle
                        << "filtered" << filtered << "restored" << restored;
                loop.quit();
            });
            client.start();
            loop.exec();
            return pass ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--calltest") == 0) {
            // Exercises the call signaling path (createCall). Calling yourself
            // is not allowed, so a clean TDLib error proves the request path.
            QCoreApplication cApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(90000);
            bool pass = false;
            bool sent = false;
            auto tryStart = [&]() {
                if (!sent && client.authState() == "ready" && client.myId()) {
                    sent = true;
                    qInfo() << "[calltest] sending createCall (self)";
                    client.startCall(client.myId(), false);
                }
            };
            QObject::connect(&client, &TelegramClient::authStateChanged, tryStart);
            QObject::connect(&client, &TelegramClient::meChanged, tryStart);
            QObject::connect(&client, &TelegramClient::operationFailed,
                             [&](const QString &op, const QString &err) {
                if (op == "call") {
                    pass = true;
                    qInfo() << "[calltest] PASS: signaling reached TDLib, error:" << err;
                    loop.quit();
                }
            });
            QObject::connect(&client, &TelegramClient::callChanged, [&]() {
                if (client.callError() != "" && !pass) {
                    pass = true;
                    qInfo() << "[calltest] PASS: call error state:" << client.callError();
                    loop.quit();
                }
            });
            client.start();
            loop.exec();
            if (!pass)
                qInfo() << "[calltest] FAIL";
            return pass ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--voicetest") == 0) {
            // Verifies sending a real recorded .ogg voice note.
            QCoreApplication vApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(90000);
            bool pass = false;
            bool sent = false;
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            // Pick the newest OGG/Opus recording (audiotest sample or voice note).
            QString voicePath;
            QDir dataDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
            QFileInfoList files = dataDir.entryInfoList(QStringList() << "audiotest-sample*",
                                                        QDir::Files, QDir::Time);
            files += dataDir.entryInfoList(QStringList() << "voice-*.ogg", QDir::Files, QDir::Time);
            for (const QFileInfo &fi : files) {
                QFile f(fi.absoluteFilePath());
                if (f.open(QIODevice::ReadOnly)) {
                    const QByteArray magic = f.read(4);
                    if (magic == QByteArrayLiteral("OggS")) {
                        voicePath = fi.absoluteFilePath();
                        break;
                    }
                }
            }
            qInfo() << "[voicetest] file" << voicePath;
            QObject::connect(&client, &TelegramClient::authStateChanged, [&]() {
                if (client.authState() == "ready")
                    poll->start();
            });
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (client.chatList()->rowCount() == 0)
                    return;
                poll->stop();
                if (sent)
                    return;
                sent = true;
                client.createSavedMessagesChat();
            });
            QObject::connect(&client, &TelegramClient::chatCreated, [&](qint64 chatId) {
                if (!sent)
                    return;
                qInfo() << "[voicetest] sending to Saved Messages" << chatId;
                client.openChat(chatId);
                QTimer::singleShot(1500, [&]() {
                    if (voicePath.isEmpty()) {
                        qInfo() << "[voicetest] FAIL: no recorded file";
                        loop.quit();
                        return;
                    }
                    client.sendVoice(voicePath, 2, "");
                });
            });
            QObject::connect(&client, &TelegramClient::operationFailed, [&](const QString &op, const QString &err) {
                if (op == "sendVoice") {
                    qInfo() << "[voicetest] FAIL:" << err;
                    loop.quit();
                }
            });
            QObject::connect(&client, &TelegramClient::messageSent, [&](qint64 chatId) {
                Q_UNUSED(chatId);
                pass = true;
                qInfo() << "[voicetest] PASS: voice note sent";
                loop.quit();
            });
            client.start();
            loop.exec();
            if (!pass)
                qInfo() << "[voicetest] FAIL (no confirmation)";
            return pass ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--audiotest") == 0) {
            // Diagnoses the audio recorder formats and records a 2s sample.
            QCoreApplication aApp(argc, argv);
            VoiceRecorder rec;
            qInfo() << "[audiotest] containers:" << rec.supportedContainers();
            qInfo() << "[audiotest] codecs:" << rec.supportedAudioCodecs();
            qInfo() << "[audiotest] inputs:" << rec.audioInputs();
            const QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                    + "/audiotest-sample";
            rec.setOutputLocation(QUrl::fromLocalFile(path));
            bool done = false;
            QObject::connect(&rec, &VoiceRecorder::stateChanged, [&]() {
                if (rec.state() == VoiceRecorder::StoppedState && rec.duration() > 0 && !done) {
                    done = true;
                    qInfo() << "[audiotest] recorded" << rec.duration() << "ms, container"
                            << rec.containerFormat() << "codec" << rec.audioCodec();
                }
            });
            rec.record();
            QTimer::singleShot(2500, &rec, [&]() { rec.stop(); });
            QTimer::singleShot(4000, &aApp, [&]() {
                const QStringList names = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                        .entryList(QStringList() << "audiotest-sample*", QDir::Files);
                for (const QString &n : names) {
                    const QString p = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/" + n;
                    QFile f(p);
                    QByteArray head;
                    if (f.open(QIODevice::ReadOnly)) {
                        head = f.read(8);
                        qInfo() << "[audiotest] file" << n << "size" << f.size()
                                << "magic" << head.toHex();
                    }
                }
                aApp.quit();
            });
            return aApp.exec();
        }

        if (qstrcmp(argv[i], "--version") == 0) {
            fprintf(stdout, "Sailgram %s\n", APP_VERSION);
            return 0;
        }

        if (qstrcmp(argv[i], "--unreadtest") == 0) {
            // Opens a chat with unread messages, marks the loaded ones read and
            // checks that the unread counter goes to zero (chat list too).
            QCoreApplication uApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(120000);
            bool pass = false;
            qint64 targetChat = 0;
            int initialUnread = 0;
            bool opened = false;
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            QObject::connect(&client, &TelegramClient::authStateChanged, [&]() {
                if (client.authState() == "ready")
                    poll->start();
            });
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (!opened && client.chatList()->rowCount() > 0) {
                    poll->stop();
                    for (int i = 0; i < client.chatList()->rowCount(); ++i) {
                        const int u = client.chatList()->data(client.chatList()->index(i),
                                                              ChatListModel::UnreadCountRole).toInt();
                        if (u > 0) {
                            targetChat = client.chatList()->chatIdAt(i);
                            initialUnread = u;
                            break;
                        }
                    }
                    if (!targetChat) {
                        qInfo() << "[unreadtest] PASS (no unread chats)";
                        pass = true;
                        loop.quit();
                        return;
                    }
                    opened = true;
                    const QString title = client.chatList()->data(client.chatList()->index(0),
                                                                  ChatListModel::TitleRole).toString();
                    Q_UNUSED(title);
                    qInfo() << "[unreadtest] chat" << targetChat << "unread" << initialUnread;
                    client.openChat(targetChat);
                    QTimer::singleShot(4000, [&]() {
                        QVariantList ids;
                        for (int i = 0; i < client.messages()->rowCount(); ++i) {
                            const qint64 id = client.messages()->messageIdAt(i);
                            const QJsonObject m = client.messageObject(id);
                            if (!m.value(QStringLiteral("is_outgoing")).toBool())
                                ids.append(id);
                        }
                        qInfo() << "[unreadtest] loaded" << client.messages()->rowCount()
                                << "messages, marking" << ids.size() << "incoming";
                        client.markMessagesRead(ids);
                        poll->start();
                    });
                    return;
                }
                if (opened && targetChat) {
                    int u = -1;
                    for (int i = 0; i < client.chatList()->rowCount(); ++i) {
                        if (client.chatList()->chatIdAt(i) == targetChat) {
                            u = client.chatList()->data(client.chatList()->index(i),
                                                        ChatListModel::UnreadCountRole).toInt();
                            break;
                        }
                    }
                    if (u == 0) {
                        pass = true;
                        qInfo() << "[unreadtest] PASS: unread is 0 (was" << initialUnread << ")";
                        loop.quit();
                    }
                }
            });
            client.start();
            loop.exec();
            if (!pass)
                qInfo() << "[unreadtest] FAIL";
            client.closeChat();
            return pass ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--secrettest") == 0) {
            // Verifies createNewSecretChat is wired end to end. Uses our own
            // user id: TDLib rejects it locally, so no real chat is created.
            QCoreApplication sApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(30000);
            bool pass = false;
            bool sent = false;
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (sent || client.authState() != "ready" || client.myId() == 0)
                    return;
                sent = true;
                qInfo() << "[secrettest] createNewSecretChat with self" << client.myId();
                client.createSecretChat(client.myId());
            });
            QObject::connect(&client, &TelegramClient::operationFailed,
                             [&](const QString &op, const QString &msg) {
                if (op != "secretChat")
                    return;
                pass = true;
                qInfo() << "[secrettest] PASS: request reached TDLib, error surfaced:" << msg;
                loop.quit();
            });
            QObject::connect(&client, &TelegramClient::chatCreated, [&](qint64 chatId) {
                pass = true;
                qInfo() << "[secrettest] PASS: chat returned" << chatId;
                loop.quit();
            });
            client.start();
            poll->start();
            loop.exec();
            if (!pass)
                qInfo() << "[secrettest] FAIL";
            return pass ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--contenttest") == 0) {
            // Verifies the data path behind the profile sections: installed
            // sticker sets and chat media search for a chat with photos.
            QCoreApplication cApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(45000);
            bool mediaPass = false;
            bool stickerPass = false;
            bool setPass = false;
            bool setRequested = false;
            bool mediaStarted = false;
            bool stickerStarted = false;
            int chatIndex = 0;
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (client.authState() != "ready")
                    return;
                if (!stickerStarted) {
                    stickerStarted = true;
                    client.stickerSets();
                }
                if (!mediaStarted && client.chatList()->rowCount() > 0) {
                    mediaStarted = true;
                    chatIndex = 0;
                    client.searchChatMedia(client.chatList()->chatIdAt(0),
                                          QStringLiteral("searchMessagesFilterPhotoAndVideo"));
                }
            });
            QObject::connect(&client, &TelegramClient::stickersReady, [&](const QVariantList &sets) {
                if (!setRequested) {
                    if (sets.isEmpty())
                        return;
                    setRequested = true;
                    stickerPass = true;
                    const QString setId = sets.first().toMap().value(QStringLiteral("id")).toString();
                    qInfo() << "[contenttest] PASS stickers:" << sets.size()
                            << "sets, opening set" << setId;
                    client.stickerSet(setId);
                    return;
                }
                if (!sets.isEmpty()) {
                    setPass = true;
                    qInfo() << "[contenttest] PASS set stickers:" << sets.size();
                } else {
                    qInfo() << "[contenttest] set stickers: empty";
                }
                if (stickerPass && mediaPass && setPass)
                    loop.quit();
            });
            QObject::connect(&client, &TelegramClient::chatMediaReady,
                             [&](qint64, const QString &, const QVariantList &items) {
                if (!items.isEmpty()) {
                    mediaPass = true;
                    qInfo() << "[contenttest] PASS media:" << items.size() << "items";
                    if (stickerPass && setPass)
                        loop.quit();
                    return;
                }
                const int rows = client.chatList()->rowCount();
                if (++chatIndex < qMin(rows, 8)) {
                    client.searchChatMedia(client.chatList()->chatIdAt(chatIndex),
                                          QStringLiteral("searchMessagesFilterPhotoAndVideo"));
                } else {
                    qInfo() << "[contenttest] media: no items in the first" << qMin(rows, 8) << "chats";
                    if (stickerPass && setPass)
                        loop.quit();
                }
            });
            client.start();
            poll->start();
            loop.exec();
            qInfo() << "[contenttest]" << (mediaPass && stickerPass && setPass ? "PASS" : "FAIL")
                    << "media" << mediaPass << "stickers" << stickerPass << "set" << setPass;
            return (mediaPass && stickerPass && setPass) ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--polltest") == 0) {
            // Creates a poll in Saved Messages, votes with the option data id
            // (not the row index), verifies the server marks it chosen and
            // deletes the test message.
            QCoreApplication pApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(60000);
            bool pass = false;
            bool started = false;
            bool voted = false;
            qint64 pollId = 0;
            bool sendQueued = false;
            bool loggedPoll = false;
            int lastRows = -1;
            const QString pollQuestion = QStringLiteral("Sailgram poll test ")
                    + QString::number(QDateTime::currentMSecsSinceEpoch());
            auto sendTestPoll = [&]() {
                if (sendQueued)
                    return;
                sendQueued = true;
                QTimer::singleShot(2000, &client, [&]() {
                    qInfo() << "[polltest] creating poll in chat" << client.currentChatId()
                            << pollQuestion;
                    client.sendPoll(pollQuestion,
                                    QVariantList() << QStringLiteral("Opción A")
                                                   << QStringLiteral("Opción B"),
                                    true, false, false, 0);
                });
            };
            QObject::connect(&client, &TelegramClient::chatCreated, [&](qint64 id) {
                qInfo() << "[polltest] private chat created" << id;
                client.openChat(id);
                sendTestPoll();
            });
            QObject::connect(&client, &TelegramClient::operationFailed,
                             [&](const QString &op, const QString &err) {
                if (op == "sendPoll" || op == "votePoll")
                    qInfo() << "[polltest]" << op << "failed:" << err;
            });
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (client.authState() != "ready")
                    return;
                if (!started && client.myId() != 0) {
                    started = true;
                    qint64 selfChat = 0;
                    for (int i = 0; i < client.chatList()->rowCount(); ++i) {
                        const qint64 cid = client.chatList()->chatIdAt(i);
                        if (client.chatInfo(cid).value(QStringLiteral("userId")).toLongLong()
                                == client.myId()) {
                            selfChat = cid;
                            break;
                        }
                    }
                    if (selfChat != 0) {
                        qInfo() << "[polltest] opening Saved Messages" << selfChat;
                        client.openChat(selfChat);
                        sendTestPoll();
                    } else {
                        qInfo() << "[polltest] creating private chat with self";
                        client.createPrivateChat(client.myId());
                    }
                }
                if (started && !voted) {
                    const int rows = client.messages() ? client.messages()->rowCount() : 0;
                    if (rows != lastRows) {
                        lastRows = rows;
                        qInfo() << "[polltest] messages rows" << rows;
                    }
                    for (int i = 0; i < rows; ++i) {
                        const qint64 mid = client.messages()->messageIdAt(i);
                        const QJsonObject msg = client.messageObject(mid);
                        const QJsonObject content = msg.value(QStringLiteral("content")).toObject();
                        if (content.value(QStringLiteral("@type")).toString()
                                != QLatin1String("messagePoll"))
                            continue;
                        const QJsonObject pollObj = content.value(QStringLiteral("poll")).toObject();
                        const QJsonValue questionValue = pollObj.value(QStringLiteral("question"));
                        const QString questionText = questionValue.isObject()
                                ? questionValue.toObject().value(QStringLiteral("text")).toString()
                                : questionValue.toString();
                        if (questionText != pollQuestion)
                            continue;
                        const QJsonArray opts = pollObj.value(QStringLiteral("options")).toArray();
                        if (!loggedPoll) {
                            loggedPoll = true;
                            qInfo() << "[polltest] poll message" << mid << "options" << opts.size();
                        }
                        if (opts.isEmpty())
                            continue;
                        pollId = mid;
                        voted = true;
                        qInfo() << "[polltest] voting option index 0 on message" << mid;
                        client.votePoll(mid, QVariantList() << 0);
                        break;
                    }
                }
                if (voted && pollId) {
                    const QJsonObject msg = client.messageObject(pollId);
                    static int voteChecks = 0;
                    if (++voteChecks % 3 == 1)
                        qInfo() << "[polltest] checking vote, poll" << pollId;
                    const QJsonArray opts = msg.value(QStringLiteral("content")).toObject()
                            .value(QStringLiteral("poll")).toObject()
                            .value(QStringLiteral("options")).toArray();
                    if (!opts.isEmpty() && opts.first().toObject()
                            .value(QStringLiteral("is_chosen")).toBool()) {
                        pass = true;
                        qInfo() << "[polltest] PASS: vote registered on" << pollId;
                        QVariantList cleanup;
                        const int rows = client.messages() ? client.messages()->rowCount() : 0;
                        for (int i = 0; i < rows; ++i) {
                            const qint64 mid = client.messages()->messageIdAt(i);
                            const QJsonObject m = client.messageObject(mid);
                            const QJsonObject c = m.value(QStringLiteral("content")).toObject();
                            if (c.value(QStringLiteral("@type")).toString() != QLatin1String("messagePoll"))
                                continue;
                            const QJsonValue q = c.value(QStringLiteral("poll")).toObject()
                                    .value(QStringLiteral("question"));
                            const QString text = q.isObject()
                                    ? q.toObject().value(QStringLiteral("text")).toString() : q.toString();
                            if (text.startsWith(QLatin1String("Sailgram poll test")))
                                cleanup.append(mid);
                        }
                        if (!cleanup.contains(pollId))
                            cleanup.append(pollId);
                        client.deleteMessages(cleanup, true);
                        qInfo() << "[polltest] cleaned" << cleanup.size() << "test polls";
                        loop.quit();
                    }
                }
            });
            client.start();
            poll->start();
            loop.exec();
            if (!pass)
                qInfo() << "[polltest] FAIL";
            return pass ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--deletetest") == 0) {
            // Sends a text message to Saved Messages, deletes it through the
            // production path and verifies it disappears from the model.
            QCoreApplication dApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(45000);
            bool pass = false;
            bool started = false;
            bool sent = false;
            bool deleting = false;
            qint64 messageId = 0;
            const QString text = QStringLiteral("Sailgram delete test ")
                    + QString::number(QDateTime::currentMSecsSinceEpoch());
            auto sendAfterOpen = [&]() {
                QTimer::singleShot(1500, &client, [&]() {
                    qInfo() << "[deletetest] sending" << text;
                    client.sendText(text);
                    sent = true;
                });
            };
            QObject::connect(&client, &TelegramClient::chatCreated, [&](qint64 id) {
                client.openChat(id);
                sendAfterOpen();
            });
            QObject::connect(&client, &TelegramClient::operationFailed,
                             [&](const QString &op, const QString &err) {
                if (op == "deleteMessages") {
                    qInfo() << "[deletetest] delete error:" << err;
                    loop.quit();
                }
            });
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (client.authState() != "ready")
                    return;
                if (!started && client.myId() != 0) {
                    started = true;
                    qint64 selfChat = 0;
                    for (int i = 0; i < client.chatList()->rowCount(); ++i) {
                        const qint64 cid = client.chatList()->chatIdAt(i);
                        if (client.chatInfo(cid).value(QStringLiteral("userId")).toLongLong()
                                == client.myId()) {
                            selfChat = cid;
                            break;
                        }
                    }
                    if (selfChat != 0) {
                        client.openChat(selfChat);
                        sendAfterOpen();
                    } else {
                        client.createPrivateChat(client.myId());
                    }
                    return;
                }
                if (sent && !deleting) {
                    const int rows = client.messages() ? client.messages()->rowCount() : 0;
                    for (int i = 0; i < rows; ++i) {
                        const qint64 mid = client.messages()->messageIdAt(i);
                        const QJsonObject msg = client.messageObject(mid);
                        const QJsonObject content = msg.value(QStringLiteral("content")).toObject();
                        const QString t = content.value(QStringLiteral("text")).toObject()
                                .value(QStringLiteral("text")).toString();
                        if (t == text) {
                            messageId = mid;
                            deleting = true;
                            qInfo() << "[deletetest] deleting message" << mid;
                            client.deleteMessages(QVariantList() << mid, true);
                            break;
                        }
                    }
                }
                if (deleting && messageId != 0) {
                    if (client.messages()->rowOf(messageId) < 0
                            || client.messageObject(messageId).isEmpty()) {
                        pass = true;
                        qInfo() << "[deletetest] PASS: message" << messageId << "removed";
                        loop.quit();
                    }
                }
            });
            client.start();
            poll->start();
            loop.exec();
            if (!pass)
                qInfo() << "[deletetest] FAIL";
            return pass ? 0 : 1;
        }

        if (qstrcmp(argv[i], "--phototest") == 0) {
            // Sends one photo or an album to Saved Messages through the real
            // path and waits for the server to confirm the upload.
            QVariantList paths;
            for (int j = i + 1; j < argc && argv[j][0] != '-'; ++j)
                paths.append(QString::fromLocal8Bit(argv[j]));
            if (paths.isEmpty()) {
                qInfo() << "[phototest] usage: --phototest <photo> [photo...]";
                return 2;
            }
            QCoreApplication pApp(argc, argv);
            TelegramClient client;
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            timeout.start(180000);
            bool started = false;
            bool sending = false;
            bool failed = false;
            int sentCount = 0;
            auto sendAfterOpen = [&]() {
                QTimer::singleShot(1500, &client, [&]() {
                    qInfo() << "[phototest] sending" << paths.size() << "photo(s)";
                    if (paths.size() == 1)
                        client.sendPhoto(paths.first().toString(), QString());
                    else
                        client.sendAlbum(paths, QString());
                    sending = true;
                });
            };
            QObject::connect(&client, &TelegramClient::chatCreated, [&](qint64 id) {
                client.openChat(id);
                sendAfterOpen();
            });
            QObject::connect(&client, &TelegramClient::operationFailed,
                             [&](const QString &op, const QString &err) {
                if (op == "sendPhoto" || op == "sendAlbum") {
                    failed = true;
                    qInfo() << "[phototest] FAIL" << op << err;
                    loop.quit();
                }
            });
            QObject::connect(&client, &TelegramClient::messageSent, [&](qint64 chatId) {
                if (!sending || chatId != client.currentChatId())
                    return;
                ++sentCount;
                qInfo() << "[phototest] delivered" << sentCount << "/" << paths.size();
                if (sentCount >= paths.size())
                    loop.quit();
            });
            QTimer *poll = new QTimer(&client);
            poll->setInterval(1000);
            QObject::connect(poll, &QTimer::timeout, [&]() {
                if (client.authState() != "ready" || started || client.myId() == 0)
                    return;
                started = true;
                qint64 selfChat = 0;
                for (int r = 0; r < client.chatList()->rowCount(); ++r) {
                    const qint64 cid = client.chatList()->chatIdAt(r);
                    if (client.chatInfo(cid).value(QStringLiteral("userId")).toLongLong()
                            == client.myId()) {
                        selfChat = cid;
                        break;
                    }
                }
                if (selfChat != 0) {
                    client.openChat(selfChat);
                    sendAfterOpen();
                } else {
                    client.createPrivateChat(client.myId());
                }
            });
            client.start();
            poll->start();
            loop.exec();
            const bool pass = !failed && sentCount >= paths.size();
            qInfo() << "[phototest]" << (pass ? "PASS" : "FAIL")
                    << sentCount << "/" << paths.size();
            return pass ? 0 : 1;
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

    // QA hook: open a chat right after the UI is ready (used by the UI tests,
    // e.g. `harbour-sailgram --openchat -100123456789`).
    qint64 startupChatId = 0;
    qint64 startupProfileId = 0;
    qint64 startupMediaChatId = 0;
    for (int i = 1; i + 1 < argc; ++i) {
        if (qstrcmp(argv[i], "--openchat") == 0)
            startupChatId = QString::fromLatin1(argv[i + 1]).toLongLong();
        else if (qstrcmp(argv[i], "--openprofile") == 0)
            startupProfileId = QString::fromLatin1(argv[i + 1]).toLongLong();
        else if (qstrcmp(argv[i], "--openmedia") == 0)
            startupMediaChatId = QString::fromLatin1(argv[i + 1]).toLongLong();
    }

    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    QScopedPointer<QQuickView> view(SailfishApp::createView());

    qmlRegisterType<VoiceRecorder>("Sailgram.Audio", 1, 0, "VoiceRecorder");

    TelegramClient client;
    view->rootContext()->setContextProperty(QStringLiteral("tg"), &client);
    view->rootContext()->setContextProperty(QStringLiteral("contextStartupChatId"),
                                            QString::number(startupChatId));
    view->rootContext()->setContextProperty(QStringLiteral("contextStartupProfileId"),
                                            QString::number(startupProfileId));
    view->rootContext()->setContextProperty(QStringLiteral("contextStartupMediaChatId"),
                                            QString::number(startupMediaChatId));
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