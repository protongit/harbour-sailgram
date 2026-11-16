#include "userlistmodel.h"
#include "telegramclient.h"

#include <QJsonObject>

UserListModel::UserListModel(TelegramClient *client, QObject *parent)
    : QAbstractListModel(parent), m_client(client)
{
}

int UserListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_ids.size();
}

qint64 UserListModel::userIdAt(int row) const
{
    if (row < 0 || row >= m_ids.size())
        return 0;
    return m_ids.at(row);
}

QVariant UserListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_ids.size())
        return QVariant();

    const qint64 userId = m_ids.at(index.row());
    const QJsonObject user = m_client->userObject(userId);
    if (user.isEmpty())
        return QVariant();

    const QString first = user.value(QStringLiteral("first_name")).toString();
    const QString last = user.value(QStringLiteral("last_name")).toString();

    switch (role) {
    case UserIdRole:
        return userId;
    case FirstNameRole:
        return first;
    case LastNameRole:
        return last;
    case FullNameRole:
        return (first + QLatin1Char(' ') + last).trimmed();
    case UsernameRole: {
        const QJsonObject un = user.value(QStringLiteral("usernames")).toObject();
        const QString active = un.value(QStringLiteral("active_usernames")).toArray().first().toString();
        if (!active.isEmpty())
            return active;
        return user.value(QStringLiteral("username")).toString();
    }
    case PhoneNumberRole:
        return user.value(QStringLiteral("phone_number")).toString();
    case IsOnlineRole:
        return m_client->userIsOnline(userId);
    case StatusTextRole:
        return m_client->userStatusText(userId);
    case PhotoPathRole: {
        const QJsonObject photo = user.value(QStringLiteral("profile_photo")).toObject();
        const QJsonObject small = photo.value(QStringLiteral("small")).toObject();
        const int fid = small.value(QStringLiteral("id")).toInt();
        if (!fid)
            return QString();
        m_client->ensureFileDownloaded(fid, 1);
        return m_client->filePath(fid);
    }
    case IsContactRole:
        return user.value(QStringLiteral("is_contact")).toBool();
    case IsBotRole:
        return user.value(QStringLiteral("type")).toObject().value(QStringLiteral("@type")).toString() == QLatin1String("userTypeBot");
    case IsVerifiedRole:
        return user.value(QStringLiteral("verification_status")).toObject().value(QStringLiteral("is_verified")).toBool();
    case InitialsRole:
        return m_client->chatInitials((first + QLatin1Char(' ') + last).trimmed());
    case ColorRole:
        return m_client->avatarColor((first + QLatin1Char(' ') + last).trimmed());
    case ExtraRole:
        return QString();
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> UserListModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[UserIdRole] = "userId";
    roles[FirstNameRole] = "firstName";
    roles[LastNameRole] = "lastName";
    roles[FullNameRole] = "fullName";
    roles[UsernameRole] = "username";
    roles[PhoneNumberRole] = "phoneNumber";
    roles[IsOnlineRole] = "isOnline";
    roles[StatusTextRole] = "statusText";
    roles[PhotoPathRole] = "photoPath";
    roles[IsContactRole] = "isContact";
    roles[IsBotRole] = "isBot";
    roles[IsVerifiedRole] = "isVerified";
    roles[InitialsRole] = "initials";
    roles[ColorRole] = "avatarColor";
    roles[ExtraRole] = "extra";
    return roles;
}

void UserListModel::setUsers(const QVector<qint64> &userIds)
{
    beginResetModel();
    m_ids = userIds;
    endResetModel();
}

void UserListModel::userChanged(qint64 userId)
{
    const int row = m_ids.indexOf(userId);
    if (row >= 0) {
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx);
    }
}

void UserListModel::clear()
{
    beginResetModel();
    m_ids.clear();
    endResetModel();
}