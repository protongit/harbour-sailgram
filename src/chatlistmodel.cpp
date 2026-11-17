#include "chatlistmodel.h"
#include "telegramclient.h"

#include <QJsonObject>
#include <QJsonArray>
#include <algorithm>

ChatListModel::ChatListModel(TelegramClient *client, QObject *parent)
    : QAbstractListModel(parent), m_client(client)
{
}

int ChatListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_chatIds.size();
}

int ChatListModel::rowOf(qint64 chatId) const
{
    return m_chatIds.indexOf(chatId);
}

qint64 ChatListModel::chatIdAt(int row) const
{
    if (row < 0 || row >= m_chatIds.size())
        return 0;
    return m_chatIds.at(row);
}

QVariant ChatListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_chatIds.size())
        return QVariant();

    const qint64 chatId = m_chatIds.at(index.row());
    const QJsonObject chat = m_client->chatObject(chatId);
    if (chat.isEmpty())
        return QVariant();

    const QString type = chat.value(QStringLiteral("type")).toObject().value(QStringLiteral("@type")).toString();

    switch (role) {
    case ChatIdRole:
        return chatId;
    case TitleRole:
        return chat.value(QStringLiteral("title")).toString();
    case LastMessageTextRole:
        return m_client->chatLastMessageText(chatId);
    case LastMessageDateRole: {
        const QJsonObject last = chat.value(QStringLiteral("last_message")).toObject();
        return last.value(QStringLiteral("date")).toVariant().toLongLong();
    }
    case UnreadCountRole:
        return chat.value(QStringLiteral("unread_count")).toInt();
    case UnreadMentionCountRole:
        return chat.value(QStringLiteral("unread_mention_count")).toInt();
    case IsPinnedRole: {
        const QJsonArray positions = chat.value(QStringLiteral("positions")).toArray();
        for (const QJsonValue &v : positions) {
            const QJsonObject p = v.toObject();
            const QString listType = p.value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString();
            if (listType == QLatin1String("chatListMain"))
                return p.value(QStringLiteral("is_pinned")).toBool();
        }
        return false;
    }
    case IsMutedRole: {
        const QJsonObject ns = chat.value(QStringLiteral("notification_settings")).toObject();
        return ns.value(QStringLiteral("mute_for")).toInt() != 0;
    }
    case PhotoPathRole: {
        const QJsonObject photo = chat.value(QStringLiteral("photo")).toObject();
        const QJsonObject small = photo.value(QStringLiteral("small")).toObject();
        const int fileId = small.value(QStringLiteral("id")).toInt();
        if (fileId) {
            m_client->ensureFileDownloaded(fileId, 1);
            return m_client->filePath(fileId);
        }
        return QString();
    }
    case ChatTypeRole: {
        if (type == QLatin1String("chatTypePrivate"))
            return QStringLiteral("private");
        if (type == QLatin1String("chatTypeBasicGroup"))
            return QStringLiteral("group");
        if (type == QLatin1String("chatTypeSupergroup")) {
            const qint64 sgId = chat.value(QStringLiteral("type")).toObject().value(QStringLiteral("supergroup_id")).toVariant().toLongLong();
            Q_UNUSED(sgId);
            return QStringLiteral("supergroup");
        }
        if (type == QLatin1String("chatTypeSecret"))
            return QStringLiteral("secret");
        return type;
    }
    case IsOnlineRole: {
        if (type == QLatin1String("chatTypePrivate")) {
            const qint64 userId = chat.value(QStringLiteral("type")).toObject().value(QStringLiteral("user_id")).toVariant().toLongLong();
            return m_client->userIsOnline(userId);
        }
        return false;
    }
    case IsVerifiedRole:
        return m_client->chatIsVerified(chatId);
    case IsSecretRole:
        return type == QLatin1String("chatTypeSecret");
    case LastMessageSenderRole: {
        const QJsonObject last = chat.value(QStringLiteral("last_message")).toObject();
        if (last.isEmpty())
            return QString();
        return m_client->senderName(last.value(QStringLiteral("sender_id")).toObject());
    }
    case LastMessageIsOutgoingRole: {
        const QJsonObject last = chat.value(QStringLiteral("last_message")).toObject();
        return last.value(QStringLiteral("is_outgoing")).toBool();
    }
    case LastMessageStateRole: {
        const QJsonObject last = chat.value(QStringLiteral("last_message")).toObject();
        if (last.isEmpty() || !last.value(QStringLiteral("is_outgoing")).toBool())
            return QString();
        const QJsonObject ss = last.value(QStringLiteral("sending_state")).toObject();
        const QString st = ss.value(QStringLiteral("@type")).toString();
        if (st == QLatin1String("messageSendingStatePending"))
            return QStringLiteral("pending");
        if (st == QLatin1String("messageSendingStateFailed"))
            return QStringLiteral("failed");
        const qint64 readOut = chat.value(QStringLiteral("last_read_outbox_message_id")).toVariant().toLongLong();
        if (readOut >= last.value(QStringLiteral("id")).toVariant().toLongLong())
            return QStringLiteral("read");
        return QStringLiteral("sent");
    }
    case DraftTextRole: {
        const QJsonObject draft = chat.value(QStringLiteral("draft_message")).toObject();
        return draft.value(QStringLiteral("text")).toObject().value(QStringLiteral("text")).toString();
    }
    case OrderRole: {
        const QJsonArray positions = chat.value(QStringLiteral("positions")).toArray();
        for (const QJsonValue &v : positions) {
            const QJsonObject p = v.toObject();
            const QString listType = p.value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString();
            if (listType == QLatin1String("chatListMain"))
                return p.value(QStringLiteral("order")).toString().toLongLong();
        }
        return 0;
    }
    case InitialsRole:
        return m_client->chatInitials(chat.value(QStringLiteral("title")).toString());
    case ColorRole:
        return m_client->avatarColor(chat.value(QStringLiteral("title")).toString());
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> ChatListModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[ChatIdRole] = "chatId";
    roles[TitleRole] = "title";
    roles[LastMessageTextRole] = "lastMessageText";
    roles[LastMessageDateRole] = "lastMessageDate";
    roles[UnreadCountRole] = "unreadCount";
    roles[UnreadMentionCountRole] = "unreadMentionCount";
    roles[IsPinnedRole] = "isPinned";
    roles[IsMutedRole] = "isMuted";
    roles[PhotoPathRole] = "photoPath";
    roles[ChatTypeRole] = "chatType";
    roles[IsOnlineRole] = "isOnline";
    roles[IsVerifiedRole] = "isVerified";
    roles[IsSecretRole] = "isSecret";
    roles[LastMessageSenderRole] = "lastMessageSender";
    roles[LastMessageIsOutgoingRole] = "lastMessageIsOutgoing";
    roles[LastMessageStateRole] = "lastMessageState";
    roles[DraftTextRole] = "draftText";
    roles[OrderRole] = "order";
    roles[InitialsRole] = "initials";
    roles[ColorRole] = "avatarColor";
    return roles;
}

void ChatListModel::resetChats(const QVector<qint64> &chatIds)
{
    beginResetModel();
    m_allChatIds = chatIds;
    m_chatIds = filteredIds();
    endResetModel();
}

QVector<qint64> ChatListModel::filteredIds() const
{
    if (m_filter.trimmed().isEmpty())
        return m_allChatIds;
    const QString needle = m_filter.trimmed().toCaseFolded();
    QVector<qint64> ids;
    for (qint64 id : m_allChatIds) {
        const QString title = m_client->chatObject(id).value(QStringLiteral("title")).toString();
        if (title.toCaseFolded().contains(needle))
            ids.append(id);
    }
    return ids;
}

void ChatListModel::reapplyFilter()
{
    beginResetModel();
    m_chatIds = filteredIds();
    endResetModel();
}

void ChatListModel::setFilter(const QString &text)
{
    if (m_filter == text)
        return;
    m_filter = text;
    reapplyFilter();
}

void ChatListModel::chatChanged(qint64 chatId)
{
    const int row = rowOf(chatId);
    if (row >= 0) {
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx);
    }
}

void ChatListModel::chatAdded(qint64 chatId)
{
    if (m_allChatIds.contains(chatId)) {
        chatChanged(chatId);
        return;
    }
    // Only chats with a non-empty main-list position belong to this model.
    const QJsonObject chat = m_client->chatObject(chatId);
    qint64 order = 0;
    bool inMain = false;
    const QJsonArray positions = chat.value(QStringLiteral("positions")).toArray();
    for (const QJsonValue &v : positions) {
        const QJsonObject p = v.toObject();
        if (p.value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString() == QLatin1String("chatListMain")) {
            order = p.value(QStringLiteral("order")).toString().toLongLong();
            inMain = order != 0;
        }
    }
    if (!inMain)
        return;
    int pos = 0;
    while (pos < m_allChatIds.size()) {
        const QJsonObject other = m_client->chatObject(m_allChatIds.at(pos));
        qint64 otherOrder = 0;
        const QJsonArray op = other.value(QStringLiteral("positions")).toArray();
        for (const QJsonValue &v : op) {
            const QJsonObject p = v.toObject();
            if (p.value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString() == QLatin1String("chatListMain"))
                otherOrder = p.value(QStringLiteral("order")).toString().toLongLong();
        }
        if (order > otherOrder)
            break;
        ++pos;
    }
    m_allChatIds.insert(pos, chatId);
    if (!m_filter.trimmed().isEmpty()) {
        reapplyFilter();
        return;
    }
    beginInsertRows(QModelIndex(), pos, pos);
    m_chatIds.insert(pos, chatId);
    endInsertRows();
}

void ChatListModel::chatRemoved(qint64 chatId)
{
    m_allChatIds.removeAll(chatId);
    const int row = rowOf(chatId);
    if (row < 0)
        return;
    beginRemoveRows(QModelIndex(), row, row);
    m_chatIds.removeAt(row);
    endRemoveRows();
}

void ChatListModel::resort()
{
    if (m_allChatIds.isEmpty())
        return;
    emit layoutAboutToBeChanged();
    const QModelIndexList oldIndexes = persistentIndexList();
    const QVector<qint64> oldIds = m_chatIds;
    std::sort(m_allChatIds.begin(), m_allChatIds.end(), [this](qint64 a, qint64 b) {
        const QJsonObject ca = m_client->chatObject(a);
        const QJsonObject cb = m_client->chatObject(b);
        qint64 oa = 0, ob = 0;
        const QJsonArray pa = ca.value(QStringLiteral("positions")).toArray();
        for (const QJsonValue &v : pa) {
            const QJsonObject p = v.toObject();
            if (p.value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString() == QLatin1String("chatListMain"))
                oa = p.value(QStringLiteral("order")).toString().toLongLong();
        }
        const QJsonArray pb = cb.value(QStringLiteral("positions")).toArray();
        for (const QJsonValue &v : pb) {
            const QJsonObject p = v.toObject();
            if (p.value(QStringLiteral("list")).toObject().value(QStringLiteral("@type")).toString() == QLatin1String("chatListMain"))
                ob = p.value(QStringLiteral("order")).toString().toLongLong();
        }
        return oa > ob;
    });
    if (!m_filter.trimmed().isEmpty()) {
        m_chatIds = filteredIds();
        emit layoutChanged();
        return;
    }
    m_chatIds = m_allChatIds;
    QModelIndexList newIndexes;
    for (const QModelIndex &oldIdx : oldIndexes) {
        const int oldRow = oldIdx.row();
        if (oldRow >= 0 && oldRow < oldIds.size()) {
            const int newRow = m_chatIds.indexOf(oldIds.at(oldRow));
            newIndexes.append(index(newRow < 0 ? 0 : newRow, oldIdx.column(), oldIdx.parent()));
        }
    }
    changePersistentIndexList(oldIndexes, newIndexes);
    emit layoutChanged();
}

void ChatListModel::notifyFileChanged()
{
    if (!m_chatIds.isEmpty())
        emit dataChanged(index(0), index(m_chatIds.size() - 1));
}