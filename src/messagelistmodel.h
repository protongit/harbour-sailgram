#ifndef MESSAGELISTMODEL_H
#define MESSAGELISTMODEL_H

#include <QAbstractListModel>
#include <QVector>
#include <QJsonObject>

class TelegramClient;

/**
 * Messages of the currently open chat, newest first (index 0 = newest).
 * The QML view uses verticalLayoutDirection: ListView.BottomToTop.
 */
class MessageListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        MessageIdRole = Qt::UserRole + 1,
        SenderIdRole,
        SenderNameRole,
        DateRole,
        IsOutgoingRole,
        SendingStateRole, // "", "pending", "failed", "read"
        ContentTypeRole,  // text, photo, video, animation, audio, voice, document, sticker, location, poll, contact, call, unsupported...
        TextRole,         // plain text or caption
        FormattedTextRole,// HTML for StyledText
        PhotoPathRole,
        ThumbPathRole,
        VideoPathRole,
        FilePathRole,
        FileNameRole,
        FileSizeRole,
        MimeTypeRole,
        DurationRole,
        WidthRole,
        HeightRole,
        IsAnimatedRole,
        WaveformRole,
        ReplyToMessageIdRole,
        ReplyToSenderNameRole,
        ReplyToTextRole,
        IsEditedRole,
        ViewCountRole,
        ForwardCountRole,
        IsForwardedRole,
        ForwardFromNameRole,
        LatitudeRole,
        LongitudeRole,
        PollQuestionRole,
        PollOptionsRole,
        PollTotalVotersRole,
        PollIsClosedRole,
        PollIsAnonymousRole,
        ContactNameRole,
        ContactPhoneRole,
        WebPageTitleRole,
        WebPageUrlRole,
        WebPageDescriptionRole,
        FileIdRole,
        IsDownloadingRole,
        DownloadProgressRole,
        LocalIsCompleteRole,
        StickerEmojiRole,
        CallTypeRole,
        CallDiscardReasonRole,
        CallDurationRole,
        MediaCaptionRole,
        IsSpoilerRole,
        AuthorSignatureRole,
        HasTimestampRole,
        IsPinnedRole,
        ReactionsRole,
        InlineKeyboardRole,
        StickerFormatRole,
        InvoiceTitleRole,
        InvoiceDescriptionRole,
        InvoiceAmountRole,
        InvoiceCurrencyRole,
        WebPagePhotoRole,
        IsLiveLocationRole,
        IsUnreadRole,
        ShowUnreadDividerRole,
        SenderPhotoPathRole,
        SenderInitialsRole,
        SenderColorRole,
        ShowSenderAvatarRole
    };

    explicit MessageListModel(TelegramClient *client, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setMessages(const QVector<qint64> &idsNewestFirst); // full reset
    void prependMessages(const QVector<qint64> &idsNewestFirst); // older history appended at end
    void addNewMessage(qint64 messageId);
    void removeMessages(const QVector<qint64> &ids);
    void messageChanged(qint64 messageId);
    void notifyFileChanged();
    void clear();

    Q_INVOKABLE qint64 messageIdAt(int row) const;
    Q_INVOKABLE int rowOf(qint64 messageId) const;

private:
    TelegramClient *m_client;
    QVector<qint64> m_ids;
};

#endif // MESSAGELISTMODEL_H