#ifndef USERLISTMODEL_H
#define USERLISTMODEL_H

#include <QAbstractListModel>
#include <QVector>

class TelegramClient;

/** Generic user list: contacts, search results, group members, etc. */
class UserListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        UserIdRole = Qt::UserRole + 1,
        FirstNameRole,
        LastNameRole,
        FullNameRole,
        UsernameRole,
        PhoneNumberRole,
        IsOnlineRole,
        StatusTextRole,
        PhotoPathRole,
        IsContactRole,
        IsBotRole,
        IsVerifiedRole,
        InitialsRole,
        ColorRole,
        ExtraRole // free-form (e.g. member status)
    };

    explicit UserListModel(TelegramClient *client, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setUsers(const QVector<qint64> &userIds);
    void userChanged(qint64 userId);
    void clear();
    Q_INVOKABLE qint64 userIdAt(int row) const;

private:
    TelegramClient *m_client;
    QVector<qint64> m_ids;
};

#endif // USERLISTMODEL_H