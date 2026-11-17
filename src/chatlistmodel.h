#ifndef CHATLISTMODEL_H
#define CHATLISTMODEL_H

#include <QAbstractListModel>
#include <QVector>

class TelegramClient;

class ChatListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        ChatIdRole = Qt::UserRole + 1,
        TitleRole,
        LastMessageTextRole,
        LastMessageDateRole,
        UnreadCountRole,
        UnreadMentionCountRole,
        IsPinnedRole,
        IsMutedRole,
        PhotoPathRole,
        ChatTypeRole,
        IsOnlineRole,
        IsVerifiedRole,
        IsSecretRole,
        LastMessageSenderRole,
        LastMessageIsOutgoingRole,
        LastMessageStateRole,
        DraftTextRole,
        OrderRole,
        InitialsRole,
        ColorRole
    };

    explicit ChatListModel(TelegramClient *client, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void resetChats(const QVector<qint64> &chatIds);
    void chatChanged(qint64 chatId);
    void chatAdded(qint64 chatId);
    void chatRemoved(qint64 chatId);
    void resort();
    void notifyFileChanged();

    void setFilter(const QString &text);

    Q_INVOKABLE qint64 chatIdAt(int row) const;

private:
    int rowOf(qint64 chatId) const;
    QVector<qint64> filteredIds() const;
    void reapplyFilter();
    TelegramClient *m_client;
    QVector<qint64> m_allChatIds; // sorted by position order, descending
    QVector<qint64> m_chatIds;    // visible (filtered) ids
    QString m_filter;
};

#endif // CHATLISTMODEL_H