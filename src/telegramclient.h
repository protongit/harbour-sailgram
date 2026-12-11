#ifndef TELEGRAMCLIENT_H
#define TELEGRAMCLIENT_H

#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QHash>
#include <QVector>
#include <QSet>
#include <QTimer>
#include <functional>

#include "tdjsonclient.h"
#include "dbustdjsonclient.h"
#include "chatlistmodel.h"
#include "messagelistmodel.h"
#include "userlistmodel.h"

class TelegramClient : public QObject
{
    Q_OBJECT

    // Authorization / connection
    Q_PROPERTY(QString authState READ authState NOTIFY authStateChanged)
    Q_PROPERTY(QString authInfo READ authInfo NOTIFY authInfoChanged)
    Q_PROPERTY(int authCodeLength READ authCodeLength NOTIFY authInfoChanged)
    Q_PROPERTY(QString connectionState READ connectionState NOTIFY connectionStateChanged)
    Q_PROPERTY(bool ready READ isReady NOTIFY authStateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(int avatarRevision READ avatarRevision NOTIFY avatarRevisionChanged)

    // Own account
    Q_PROPERTY(qint64 myId READ myId NOTIFY meChanged)
    Q_PROPERTY(QString myName READ myName NOTIFY meChanged)
    Q_PROPERTY(QString myUsername READ myUsername NOTIFY meChanged)
    Q_PROPERTY(QString myPhone READ myPhone NOTIFY meChanged)
    Q_PROPERTY(QString myBio READ myBio NOTIFY meChanged)
    Q_PROPERTY(QString myPhotoPath READ myPhotoPath NOTIFY meChanged)

    // Models
    Q_PROPERTY(ChatListModel* chatList READ chatList CONSTANT)
    Q_PROPERTY(ChatListModel* archiveList READ archiveList CONSTANT)
    Q_PROPERTY(MessageListModel* messages READ messages CONSTANT)
    Q_PROPERTY(UserListModel* contacts READ contacts CONSTANT)
    Q_PROPERTY(UserListModel* searchUsers READ searchUsers CONSTANT)
    Q_PROPERTY(ChatListModel* searchChats READ searchChats CONSTANT)
    Q_PROPERTY(MessageListModel* searchMessages READ searchMessages CONSTANT)
    Q_PROPERTY(MessageListModel* scheduledMessages READ scheduledMessages CONSTANT)

    // Current chat
    Q_PROPERTY(qint64 currentChatId READ currentChatId NOTIFY currentChatChanged)
    Q_PROPERTY(QString currentChatTitle READ currentChatTitle NOTIFY currentChatChanged)
    Q_PROPERTY(QString currentChatType READ currentChatType NOTIFY currentChatChanged)
    Q_PROPERTY(QString currentChatStatus READ currentChatStatus NOTIFY currentChatStatusChanged)
    Q_PROPERTY(QString currentChatPhoto READ currentChatPhoto NOTIFY currentChatChanged)
    Q_PROPERTY(bool currentChatIsSecret READ currentChatIsSecret NOTIFY currentChatChanged)
    Q_PROPERTY(bool currentChatCanSend READ currentChatCanSend NOTIFY currentChatChanged)
    Q_PROPERTY(qint64 currentChatUnread READ currentChatUnread NOTIFY currentChatChanged)
    Q_PROPERTY(bool currentChatIsForum READ currentChatIsForum NOTIFY currentChatChanged)
    Q_PROPERTY(bool loadingHistory READ loadingHistory NOTIFY loadingHistoryChanged)
    Q_PROPERTY(bool historyFilling READ historyFilling NOTIFY historyFillingChanged)
    Q_PROPERTY(bool hasMoreHistory READ hasMoreHistory NOTIFY hasMoreHistoryChanged)
    Q_PROPERTY(QString currentChatDraft READ currentChatDraft NOTIFY currentChatDraftChanged)
    Q_PROPERTY(qint64 pinnedMessageId READ pinnedMessageId NOTIFY pinnedMessageChanged)
    Q_PROPERTY(QString pinnedMessageText READ pinnedMessageText NOTIFY pinnedMessageChanged)
    Q_PROPERTY(qint64 firstUnreadMessageId READ firstUnreadMessageId NOTIFY firstUnreadChanged)
    Q_PROPERTY(qint64 currentChatReplyTo READ currentChatReplyTo NOTIFY currentChatReplyToChanged)
    Q_PROPERTY(int currentTopicId READ currentTopicId NOTIFY currentTopicChanged)
    Q_PROPERTY(QString currentTopicName READ currentTopicName NOTIFY currentTopicChanged)
    Q_PROPERTY(QString typingText READ typingText NOTIFY typingTextChanged)
    Q_PROPERTY(QVariantList chatFolders READ chatFolders NOTIFY chatFoldersChanged)
    Q_PROPERTY(QVariantList storyChats READ storyChats NOTIFY storiesChanged)

    // Calls (signaling only; media needs tgcalls/WebRTC)
    Q_PROPERTY(bool callActive READ callActive NOTIFY callChanged)
    Q_PROPERTY(int callId READ callId NOTIFY callChanged)
    Q_PROPERTY(QString callState READ callState NOTIFY callChanged)
    Q_PROPERTY(qint64 callUserId READ callUserId NOTIFY callChanged)
    Q_PROPERTY(QString callUserName READ callUserName NOTIFY callChanged)
    Q_PROPERTY(bool callIsVideo READ callIsVideo NOTIFY callChanged)
    Q_PROPERTY(bool callIsOutgoing READ callIsOutgoing NOTIFY callChanged)
    Q_PROPERTY(QString callEmojis READ callEmojis NOTIFY callChanged)
    Q_PROPERTY(QString callError READ callError NOTIFY callChanged)
    Q_PROPERTY(QVariantList botKeyboard READ botKeyboard NOTIFY botKeyboardChanged)
    Q_PROPERTY(QString botKeyboardPlaceholder READ botKeyboardPlaceholder NOTIFY botKeyboardChanged)

    // Misc
    Q_PROPERTY(int totalUnread READ totalUnread NOTIFY unreadCountChanged)
    Q_PROPERTY(int totalUnreadMuted READ totalUnreadMuted NOTIFY unreadCountChanged)
    Q_PROPERTY(bool useTestDc READ useTestDc WRITE setUseTestDc NOTIFY useTestDcChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool proxyMode READ proxyMode CONSTANT)

public:
    explicit TelegramClient(QObject *parent = nullptr);
    ~TelegramClient() override;

    // ---- property getters ----
    QString authState() const { return m_authState; }
    QString authInfo() const { return m_authInfo; }
    int authCodeLength() const { return m_authCodeLength; }
    QString connectionState() const { return m_connectionState; }
    bool isReady() const { return m_authState == QLatin1String("ready"); }
    QString lastError() const { return m_lastError; }
    int avatarRevision() const { return m_avatarRevision; }
    qint64 myId() const { return m_myId; }
    QString myName() const;
    QString myUsername() const;
    QString myPhone() const;
    QString myBio() const;
    QString myPhotoPath() const;
    ChatListModel *chatList() { return &m_chatList; }
    ChatListModel *archiveList() { return &m_archiveList; }
    MessageListModel *messages() { return &m_messages; }
    UserListModel *contacts() { return &m_contacts; }
    UserListModel *searchUsers() { return &m_searchUsers; }
    ChatListModel *searchChats() { return &m_searchChats; }
    MessageListModel *searchMessages() { return &m_searchMessages; }
    MessageListModel *scheduledMessages() { return &m_scheduledMessages; }
    qint64 currentChatId() const { return m_currentChatId; }
    QString currentChatTitle() const;
    QString currentChatType() const;
    QString currentChatStatus() const;
    QString currentChatPhoto() const;
    bool currentChatIsSecret() const;
    bool currentChatCanSend() const;
    qint64 currentChatUnread() const;
    bool currentChatIsForum() const;
    bool loadingHistory() const { return m_loadingHistory; }
    bool historyFilling() const { return m_historyFilling; }
    bool hasMoreHistory() const { return m_hasMoreHistory; }
    QString currentChatDraft() const;
    qint64 pinnedMessageId() const { return m_pinnedMessageId; }
    QString pinnedMessageText() const { return m_pinnedMessageText; }
    qint64 firstUnreadMessageId() const { return m_firstUnreadMessageId; }
    bool isMessageUnread(const QJsonObject &message) const;
    void updateFirstUnread();
    qint64 currentChatReplyTo() const { return m_replyToId; }
    int currentTopicId() const { return m_currentTopicId; }
    QString currentTopicName() const { return m_currentTopicName; }
    QString typingText() const { return m_typingText; }
    QVariantList botKeyboard() const { return m_botKeyboard; }
    QString botKeyboardPlaceholder() const { return m_botKeyboardPlaceholder; }
    int totalUnread() const { return m_totalUnread; }
    int totalUnreadMuted() const { return m_totalUnreadMuted; }
    bool useTestDc() const { return m_useTestDc; }
    void setUseTestDc(bool v);
    QString version() const;
    Q_INVOKABLE QString tdlibVersion() const;
    bool proxyMode() const { return m_proxyMode; }
    bool callActive() const { return m_callId != 0; }
    int callId() const { return m_callId; }
    QString callState() const { return m_callState; }
    qint64 callUserId() const { return m_callUserId; }
    QString callUserName() const;
    bool callIsVideo() const { return m_callIsVideo; }
    bool callIsOutgoing() const { return m_callIsOutgoing; }
    QString callEmojis() const { return m_callEmojis; }
    QString callError() const { return m_callError; }

    // ---- lifecycle ----
    Q_INVOKABLE void start();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void cancelAuth();
    Q_INVOKABLE void clearError();

    // ---- authentication ----
    Q_INVOKABLE void submitPhone(const QString &phone);
    Q_INVOKABLE void submitCode(const QString &code);
    Q_INVOKABLE void submitPassword(const QString &password);
    Q_INVOKABLE void registerUser(const QString &firstName, const QString &lastName);
    Q_INVOKABLE void resendCode();
    Q_INVOKABLE void requestQrLogin();

    // ---- chats ----
    Q_INVOKABLE void loadMoreChats();
    Q_INVOKABLE void filterChatList(const QString &text);
    Q_INVOKABLE void openChat(qint64 chatId);
    Q_INVOKABLE void closeChat();
    Q_INVOKABLE void loadOlderMessages();
    Q_INVOKABLE void markAsRead();
    Q_INVOKABLE void markChatAsRead(qint64 chatId);
    Q_INVOKABLE void markAllChatsAsRead();
    Q_INVOKABLE void markMessagesRead(const QVariantList &messageIds);
    Q_INVOKABLE void setTyping();
    Q_INVOKABLE void setReplyTo(qint64 messageId);
    Q_INVOKABLE void saveDraft(const QString &text);
    Q_INVOKABLE void togglePinChat(qint64 chatId);
    Q_INVOKABLE void toggleMuteChat(qint64 chatId);
    Q_INVOKABLE void deleteChatHistory(qint64 chatId, bool revoke);
    Q_INVOKABLE void leaveChat(qint64 chatId);
    Q_INVOKABLE void deleteCurrentChat();
    Q_INVOKABLE void joinChat(qint64 chatId);
    Q_INVOKABLE void joinChatByLink(const QString &link);
    Q_INVOKABLE void createPrivateChat(qint64 userId);
    Q_INVOKABLE void createSecretChat(qint64 userId);
    Q_INVOKABLE void createSavedMessagesChat();
    Q_INVOKABLE void createGroup(const QString &title, const QVariantList &userIds);
    Q_INVOKABLE void createChannel(const QString &title, const QString &description, bool isChannel);
    Q_INVOKABLE void setChatTitle(qint64 chatId, const QString &title);
    Q_INVOKABLE void setChatDescription(qint64 chatId, const QString &description);
    Q_INVOKABLE void setChatPhoto(qint64 chatId, const QString &path);
    Q_INVOKABLE void setChatUsername(qint64 chatId, const QString &username);
    Q_INVOKABLE void loadArchive();
    Q_INVOKABLE void archiveChat(qint64 chatId, bool archive);
    Q_INVOKABLE void shareUserContact(qint64 userId, qint64 toChatId);

    // ---- messages ----
    Q_INVOKABLE void sendText(const QString &text);
    Q_INVOKABLE void sendTextAdvanced(const QString &text, bool silent, qint64 sendDate);
    Q_INVOKABLE void translateMessage(qint64 messageId, const QString &languageCode);
    Q_INVOKABLE void toggleMarkedAsUnread(qint64 chatId);
    Q_INVOKABLE void pressInlineButton(qint64 messageId, const QString &dataBase64);
    Q_INVOKABLE void pressBotButton(const QString &text, const QString &type, const QString &url);
    Q_INVOKABLE void sendPhoto(const QString &path, const QString &caption);
    Q_INVOKABLE void sendVideo(const QString &path, const QString &caption);
    Q_INVOKABLE void sendDocument(const QString &path, const QString &caption);
    Q_INVOKABLE void sendAudio(const QString &path, const QString &caption);
    Q_INVOKABLE void sendVoice(const QString &path, int duration, const QString &waveform);
    Q_INVOKABLE void sendVideoNote(const QString &path, int duration);
    Q_INVOKABLE void loadPinnedMessage();
    Q_INVOKABLE void openMessageLink(const QString &url);
    Q_INVOKABLE void copyMessageLink(qint64 messageId);
    Q_INVOKABLE void loadForumTopics(qint64 chatId);
    Q_INVOKABLE void loadTopicIcon(const QString &emojiId);
    Q_INVOKABLE void loadMessageReactions(qint64 chatId, qint64 messageId);
    Q_INVOKABLE void createForumTopic(qint64 chatId, const QString &name);
    Q_INVOKABLE void openTopic(int topicId);
    Q_INVOKABLE void closeTopic();
    Q_INVOKABLE void deleteForumTopic(qint64 chatId, int topicId);
    Q_INVOKABLE void renameForumTopic(qint64 chatId, int topicId, const QString &name);
    Q_INVOKABLE void pinForumTopic(qint64 chatId, int topicId, bool pin);
    Q_INVOKABLE QVariantMap lottieInfo(const QString &path);
    Q_INVOKABLE QVariantList waveformValues(const QString &base64);
    Q_INVOKABLE void openBotStart(const QString &username, const QString &param);
    Q_INVOKABLE void importPhoneContacts(const QVariantList &contacts);
    Q_INVOKABLE void sendAnimation(const QString &path, const QString &caption);
    Q_INVOKABLE void sendSticker(const QString &fileIdOrPath);
    Q_INVOKABLE void sendLocation(double lat, double lon);
    Q_INVOKABLE void sendLiveLocation(double lat, double lon, int period);
    Q_INVOKABLE void updateLiveLocation(double lat, double lon);
    Q_INVOKABLE void stopLiveLocation();
    Q_INVOKABLE void reactToStory(qint64 chatId, int storyId, const QString &emoji);
    Q_INVOKABLE void sendContact(const QString &phone, const QString &firstName, const QString &lastName);
    Q_INVOKABLE void sendPoll(const QString &question, const QVariantList &options, bool anonymous, bool multipleChoice, bool quiz, int correctOption);
    Q_INVOKABLE void sendAlbum(const QVariantList &paths, const QString &caption);
    Q_INVOKABLE void loadScheduledMessages();
    Q_INVOKABLE void sendScheduledNow(qint64 messageId);
    Q_INVOKABLE void getPrivacySetting(const QString &setting);
    Q_INVOKABLE void setPrivacySetting(const QString &setting, int level);
    Q_INVOKABLE void searchInlineResults(const QString &botUsername, const QString &query);
    Q_INVOKABLE void sendInlineResult(const QString &queryId, const QString &resultId);
    Q_INVOKABLE void submitEmail(const QString &email);
    Q_INVOKABLE void submitEmailCode(const QString &code);
    Q_INVOKABLE void deleteAccount(const QString &reason, const QString &password);
    Q_INVOKABLE void editMessageText(qint64 messageId, const QString &text);
    Q_INVOKABLE void deleteMessages(const QVariantList &messageIds, bool revoke);
    Q_INVOKABLE void forwardMessages(qint64 fromChatId, const QVariantList &messageIds, qint64 toChatId);
    Q_INVOKABLE void pinMessage(qint64 messageId, bool pin);
    Q_INVOKABLE void downloadFile(int fileId);
    Q_INVOKABLE void cancelDownload(int fileId);
    Q_INVOKABLE void addReaction(qint64 messageId, const QString &emoji);
    Q_INVOKABLE void votePoll(qint64 messageId, const QVariantList &optionIds);
    Q_INVOKABLE void stopPoll(qint64 messageId);
    Q_INVOKABLE void reportChat(qint64 chatId, const QString &reason);

    // ---- search ----
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void searchInChat(const QString &query);
    Q_INVOKABLE void searchInChatFiltered(const QString &query, const QString &filter);
    Q_INVOKABLE void jumpToMessage(qint64 messageId);
    Q_INVOKABLE void searchPublicChat(const QString &username);
    Q_INVOKABLE void clearSearch();

    // ---- contacts / users ----
    Q_INVOKABLE void loadContacts();
    Q_INVOKABLE void addContact(const QString &phone, const QString &firstName, const QString &lastName);
    Q_INVOKABLE void removeContact(qint64 userId);
    Q_INVOKABLE void openUserProfile(qint64 userId);
    Q_INVOKABLE void blockUser(qint64 userId, bool block);

    // ---- profile / settings ----
    Q_INVOKABLE void setName(const QString &firstName, const QString &lastName);
    Q_INVOKABLE void setBio(const QString &bio);
    Q_INVOKABLE void setUsername(const QString &username);
    Q_INVOKABLE void setProfilePhoto(const QString &path);
    Q_INVOKABLE void setPhoneNumber(const QString &phone);
    Q_INVOKABLE void checkPhoneChangeCode(const QString &code);
    Q_INVOKABLE void setPassword(const QString &oldPassword, const QString &newPassword, const QString &hint);
    Q_INVOKABLE QVariantMap activeSessions();
    Q_INVOKABLE void terminateSession(qint64 sessionId);
    Q_INVOKABLE void terminateOtherSessions();
    Q_INVOKABLE QVariantMap storageStatistics();
    Q_INVOKABLE void optimizeStorage();
    Q_INVOKABLE void setOptionBool(const QString &name, bool value);
    Q_INVOKABLE void setOptionString(const QString &name, const QString &value);
    Q_INVOKABLE QString optionString(const QString &name);
    Q_INVOKABLE void setLocalApiCredentials(const QString &apiId, const QString &apiHash);
    Q_INVOKABLE QString localApiId() const;
    Q_INVOKABLE QString localApiHash() const;
    Q_INVOKABLE void reloadCredentials();
    Q_INVOKABLE void testNotification();
    Q_INVOKABLE void startCall(qint64 userId, bool isVideo);
    Q_INVOKABLE QString callUserPhotoPath();
    Q_INVOKABLE void acceptCall();
    Q_INVOKABLE void discardCall();
    Q_INVOKABLE void clearCall();
    void clearTdlibData();
    Q_INVOKABLE void setLanguage(const QString &languageCode);
    Q_INVOKABLE void setNotificationSettings(qint64 chatId, bool mute, int muteFor);
    Q_INVOKABLE void setScopeNotifications(const QString &scope, bool enabled, int muteFor);

    // ---- group management ----
    Q_INVOKABLE QVariantMap chatFullInfo(qint64 chatId);
    Q_INVOKABLE void loadChatMembers(qint64 chatId, const QString &query);
    Q_INVOKABLE void searchChatMedia(qint64 chatId, const QString &filter);
    Q_INVOKABLE QString downloadPath(int fileId) const { return filePath(fileId); }
    Q_INVOKABLE void setChatMemberStatus(qint64 chatId, qint64 userId, const QString &status);
    Q_INVOKABLE void addChatMembers(qint64 chatId, const QVariantList &userIds);
    Q_INVOKABLE void createInviteLink(qint64 chatId);
    Q_INVOKABLE QVariantMap chatAdministrators(qint64 chatId);
    Q_INVOKABLE void setChatPermissions(qint64 chatId, const QVariantMap &perms);
    Q_INVOKABLE void setSlowMode(qint64 chatId, int seconds);
    Q_INVOKABLE void setDiscussionGroup(qint64 chatId, qint64 discussionChatId);
    Q_INVOKABLE void loadChatStatistics(qint64 chatId);
    Q_INVOKABLE void loadChatEventLog(qint64 chatId);
    Q_INVOKABLE void setChatBackground(qint64 chatId, const QString &imagePath);
    Q_INVOKABLE void setChatAutoDelete(qint64 chatId, int seconds);
    Q_INVOKABLE QVariantMap takePendingShare();
    Q_INVOKABLE void sendSharedTo(qint64 chatId, const QVariantList &resources);
    void setPendingShare(const QVariantMap &config);
    QVariantMap takePendingShareLocal();

    // ---- stickers ----
    Q_INVOKABLE QVariantList stickerSets();
    Q_INVOKABLE QVariantList stickerSet(const QString &setId);
    Q_INVOKABLE QVariantList recentStickers();
    Q_INVOKABLE void searchStickerSet(const QString &name);

    // ---- helpers exposed to QML ----
    Q_INVOKABLE QVariantMap chatInfo(qint64 chatId) const;
    Q_INVOKABLE QVariantMap userInfo(qint64 userId) const;
    Q_INVOKABLE QString userPhotoPath(qint64 userId);
    Q_INVOKABLE QString chatPhotoPath(qint64 chatId);
    QString chatAvatarPath(qint64 chatId);
    QString userAvatarPath(qint64 userId);
    Q_INVOKABLE QVariantMap messageInfo(qint64 messageId) const;
    Q_INVOKABLE QVariantMap replyPreview(qint64 messageId) const;
    Q_INVOKABLE QString formatEntities(const QString &text, const QJsonArray &entities) const;
    Q_INVOKABLE QString fileSizeString(qint64 bytes) const;
    Q_INVOKABLE QString formatDuration(int seconds) const;
    Q_INVOKABLE QString formatTime(qint64 unixTime) const;
    Q_INVOKABLE QString formatDate(qint64 unixTime) const;
    Q_INVOKABLE QString chatInitials(const QString &title) const;
    Q_INVOKABLE int avatarColor(const QString &title) const;
    Q_INVOKABLE QString plainMessageText(const QJsonObject &message) const;
    Q_INVOKABLE QString senderName(const QJsonObject &sender) const;
    Q_INVOKABLE void requestChat(qint64 chatId);
    Q_INVOKABLE void requestUser(qint64 userId);
    Q_INVOKABLE void copyToClipboard(const QString &text);
    Q_INVOKABLE QString clipboardText() const;
    Q_INVOKABLE QString dataDir() const;
    Q_INVOKABLE bool saveFileToDownloads(int fileId, const QString &fileName);
    Q_INVOKABLE QString saveFileToDownloadsPath(int fileId, const QString &fileName);
    QVariantList chatFolders();
    Q_INVOKABLE void setChatFolderFilter(int folderId);

    // ---- stories ----
    QVariantList storyChats();
    Q_INVOKABLE void loadStories(qint64 chatId);
    Q_INVOKABLE void postStory(const QString &photoPath, const QString &caption, int privacy, int activePeriod);
    Q_INVOKABLE void deleteStory(qint64 chatId, int storyId);

    // ---- internal access for models ----
    QJsonObject chatObject(qint64 chatId) const { return m_chats.value(chatId); }
    QJsonObject userObject(qint64 userId) const { return m_users.value(userId); }
    QJsonObject messageObject(qint64 messageId) const { return m_messages_cache.value(messageId); }
    QJsonObject fileObject(int fileId) const { return m_files.value(fileId); }
    QString filePath(int fileId) const;
    bool fileIsComplete(int fileId) const;
    double fileProgress(int fileId) const;
    QString userDisplayName(qint64 userId) const;
    QString userStatusText(qint64 userId) const;
    bool userIsOnline(qint64 userId) const;
    bool chatIsVerified(qint64 chatId) const;
    QString chatLastMessageText(qint64 chatId) const;
    QString chatStatusText(qint64 chatId) const;
    void ensureFileDownloaded(int fileId, int priority);
    void ensureUser(qint64 userId);
    void ensureChat(qint64 chatId);

    // Self-test entry (headless). Returns exit code.
    int runSelfTest();

    // Daemon mode: own TDLib, publish notifications, serve D-Bus clients.
    void setDaemonMode(bool v) { m_daemonMode = v; }
    Q_INVOKABLE void setUiActive(bool active);

    // Multi-account: each account uses its own TDLib database directory.
    void setAccountIndex(int index);
    int accountIndex() const { return m_accountIndex; }
    Q_INVOKABLE QVariantList accounts();
    Q_INVOKABLE void switchAccount(int index);
    Q_INVOKABLE void resetLocalState();

    // Raw JSON channel (used by the D-Bus daemon to serve UI clients).
    void sendRawJson(const QJsonObject &obj);
    QJsonObject executeRawJson(const QJsonObject &obj);

    // Startup cache: the daemon serves its warm chat/user cache in one call so
    // a fresh UI paints the chat list immediately (no per-chat round trips).
    QJsonObject snapshotJson() const;
    void applySnapshot(const QJsonObject &snapshot);
    Q_INVOKABLE void requestSnapshot();
    Q_INVOKABLE QString takePendingOpenChat();
    void ensureCredentialsFresh();

signals:
    void authStateChanged();
    void authInfoChanged();
    void connectionStateChanged();
    void lastErrorChanged();
    void meChanged();
    void currentChatChanged();
    void currentChatStatusChanged();
    void currentChatDraftChanged();
    void currentChatReplyToChanged();
    void loadingHistoryChanged();
    void historyFillingChanged();
    void hasMoreHistoryChanged();
    void typingTextChanged();
    void botKeyboardChanged();
    void chatFoldersChanged();
    void storiesChanged();
    void storiesReady(qint64 chatId, const QVariantList &storyList);
    void storyPosted();
    void privacySettingReady(const QString &setting, int level);
    void inlineResultsReady(const QString &queryId, const QVariantList &results);
    void scheduledMessagesLoaded();
    void pinnedMessageChanged();
    void firstUnreadChanged();
    void chatOpenedFromLink(qint64 chatId, qint64 messageId);
    void contactsImported(int count);
    void transportReady();
    void callChanged();
    void incomingCall(int callId, qint64 userId, bool isVideo);
    void callFinished();
    void avatarRevisionChanged();
    void currentTopicChanged();
    void forumTopicsReady(const QVariantList &topicsList);
    void topicIconReady(const QString &emojiId, const QString &path);
    void messageReactionsReady(qint64 chatId, qint64 messageId,
                               const QVariantList &reactions, const QString &reason);
    void forumTopicCreated(int topicId);
    void fileReady(int fileId, const QString &path);
    void translationReady(qint64 messageId, const QString &translatedText);
    void callbackAnswerReceived(const QString &answerText, bool showAlert);
    void botLocationRequested();
    void unreadCountChanged();
    void useTestDcChanged();
    void contactsLoaded();
    void searchCompleted();
    void chatCreated(qint64 chatId);
    void chatJoined(qint64 chatId);
    void linkCreated(const QString &link);
    void sessionsReady(const QVariantMap &sessionsData);
    void storageReady(const QVariantMap &statsData);
    void stickersReady(const QVariantList &sets);
    void membersReady(const QVariantList &membersList);
    void chatMediaReady(qint64 chatId, const QString &filter, const QVariantList &items);
    void adminsReady(const QVariantMap &admins);
    void statisticsReady(const QVariantMap &statsData);
    void eventsReady(const QVariantList &eventsList);
    void fullInfoReady(qint64 chatId, const QVariantMap &info);
    void messageSent(qint64 chatId);
    void operationOk(const QString &op);
    void operationFailed(const QString &op, const QString &error);
    void notificationRequested(qint64 chatId, const QString &title, const QString &text);
    void qrLoginLink(const QString &link);
    void tdJsonReceived(const QJsonObject &obj);

private slots:
    void onResponse(const QJsonObject &response);
    void onUpdate(const QJsonObject &update);

private:
    void sendRequest(const QJsonObject &request, std::function<void(const QJsonObject &)> callback = nullptr, bool silentError = false);
    QJsonObject makeRequest(const QString &type) const;
    void handleAuthState(const QJsonObject &state);
    void sendTdlibParameters();
    void handleUpdate(const QString &type, const QJsonObject &update);
    void processChat(const QJsonObject &chat);
    void processUser(const QJsonObject &user);
    void processMessage(const QJsonObject &message, bool isNew);
    void processFile(const QJsonObject &file);
    void resortChatList();
    void updateUnreadCounts();
    void updateCurrentChatStatus();
    void loadHistory(qint64 fromMessageId);
    void setLastError(const QString &error);
    QString settingsPath() const;
    QString dataPath(const QString &subdir) const;
    QString encryptionKey();
    QJsonObject inputMessageText(const QString &text) const;
    QJsonObject inputFile(const QString &pathOrId) const;
    QString preparePhoto(const QString &path, int *width, int *height);
    QString mediaCaption(const QJsonObject &content) const;
    QVariantMap mediaItem(const QJsonObject &message);
    void updateBotKeyboard(const QJsonObject &message);
    void clearBotKeyboard();

    TdJsonClient *m_td;
    bool m_proxyMode;
    bool m_daemonMode;
    int m_accountIndex;
    quint64 m_nextExtra;
    QHash<quint64, std::function<void(const QJsonObject &)>> m_callbacks;
    QSet<quint64> m_silentExtras;
    int m_autoFill;
    int m_photoSeq;
    qint64 m_startedAtMs;
    bool m_parametersSent;
    bool m_keySent;
    int m_avatarRevision;
    QSet<int> m_completedFiles;
    int m_callId;
    QString m_callState;
    qint64 m_callUserId;
    QString m_callUserName;
    bool m_callIsVideo;
    bool m_callIsOutgoing;
    QString m_callEmojis;
    QString m_callError;

    QString m_authState;
    QString m_authInfo;
    int m_authCodeLength;
    QString m_connectionState;
    QString m_lastError;
    bool m_useTestDc;
    bool m_started;

    qint64 m_myId;
    QJsonObject m_me;
    QJsonObject m_myFullInfo;

    QHash<qint64, QJsonObject> m_chats;
    QHash<qint64, QJsonObject> m_users;
    QHash<qint64, QJsonObject> m_messages_cache;
    QHash<int, QJsonObject> m_files;
    QHash<qint64, QJsonObject> m_basicGroups;
    QHash<QString, QString> m_topicIconPaths;
    QHash<int, QString> m_topicIconFiles;
    QSet<QString> m_topicIconPending;
    QVariantList m_stickerSetsCache;
    QHash<QString, QVariantList> m_stickerSetCache;
    QVariantList m_recentStickersCache;
    bool m_stickerSetsLoading;
    bool m_stickerPreloaded;
    QHash<qint64, QJsonObject> m_supergroups;
    QHash<QString, QJsonObject> m_options;
    QHash<qint64, QJsonObject> m_fullInfoCache;
    QHash<qint64, QJsonObject> m_activeStories;
    QVariantMap m_pendingShare;
    QSet<qint64> m_requestedUsers;
    QSet<qint64> m_requestedChats;
    QSet<int> m_downloadingFiles;

    ChatListModel m_chatList;
    ChatListModel m_archiveList;
    MessageListModel m_messages;
    UserListModel m_contacts;
    UserListModel m_searchUsers;
    ChatListModel m_searchChats;
    MessageListModel m_searchMessages;
    MessageListModel m_scheduledMessages;
    QVector<qint64> m_contactIds;
    int m_folderFilter; // 0 = all, else chat folder id

    qint64 m_currentChatId;
    bool m_loadingHistory;
    bool m_historyFilling;
    bool m_hasMoreHistory;
    qint64 m_replyToId;
    qint64 m_liveLocationMessageId;
    int m_liveLocationPeriod;
    int m_currentTopicId;
    QString m_currentTopicName;
    QHash<int, QJsonObject> m_forumTopics;
    qint64 m_pinnedMessageId;
    QString m_pinnedMessageText;
    qint64 m_firstUnreadMessageId;
    QString m_typingText;
    QVariantList m_botKeyboard;
    QString m_botKeyboardPlaceholder;
    QTimer m_typingTimer;
    QHash<qint64, QString> m_chatActions; // chatId -> action text
    int m_totalUnread;
    int m_totalUnreadMuted;
    bool m_chatsLoaded;
    bool m_archiveLoaded;
    QVector<qint64> m_archiveChatIds;

    // self test
    bool m_selfTest;
    QTimer m_selfTestTimer;
    QString m_selfTestPhone;
};

#endif // TELEGRAMCLIENT_H