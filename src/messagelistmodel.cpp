#include "messagelistmodel.h"
#include "telegramclient.h"

#include <QJsonArray>

MessageListModel::MessageListModel(TelegramClient *client, QObject *parent)
    : QAbstractListModel(parent), m_client(client)
{
}

int MessageListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_ids.size();
}

qint64 MessageListModel::messageIdAt(int row) const
{
    if (row < 0 || row >= m_ids.size())
        return 0;
    return m_ids.at(row);
}

int MessageListModel::rowOf(qint64 messageId) const
{
    return m_ids.indexOf(messageId);
}

static QString formattedTextValue(const QJsonValue &v)
{
    if (v.isObject())
        return v.toObject().value(QStringLiteral("text")).toString();
    return v.toString();
}

static bool documentIsImage(const QJsonObject &doc)
{
    if (doc.value(QStringLiteral("mime_type")).toString().startsWith(QLatin1String("image/")))
        return true;
    const QString name = doc.value(QStringLiteral("file_name")).toString().toLower();
    return name.endsWith(QLatin1String(".jpg")) || name.endsWith(QLatin1String(".jpeg"))
            || name.endsWith(QLatin1String(".png")) || name.endsWith(QLatin1String(".gif"))
            || name.endsWith(QLatin1String(".webp")) || name.endsWith(QLatin1String(".bmp"))
            || name.endsWith(QLatin1String(".heic")) || name.endsWith(QLatin1String(".heif"));
}

static QString contentTypeOf(const QJsonObject &content)
{
    const QString t = content.value(QStringLiteral("@type")).toString();
    if (t == QLatin1String("messageText")) return QStringLiteral("text");
    if (t == QLatin1String("messagePhoto")) return QStringLiteral("photo");
    if (t == QLatin1String("messageVideo")) return QStringLiteral("video");
    if (t == QLatin1String("messageAnimation")) return QStringLiteral("animation");
    if (t == QLatin1String("messageAudio")) return QStringLiteral("audio");
    if (t == QLatin1String("messageVoiceNote")) return QStringLiteral("voice");
    if (t == QLatin1String("messageVideoNote")) return QStringLiteral("videonote");
    if (t == QLatin1String("messageDocument")) return QStringLiteral("document");
    if (t == QLatin1String("messageSticker")) return QStringLiteral("sticker");
    if (t == QLatin1String("messageLocation") || t == QLatin1String("messageVenue")
            || t == QLatin1String("messageLiveLocation")) return QStringLiteral("location");
    if (t == QLatin1String("messagePoll")) return QStringLiteral("poll");
    if (t == QLatin1String("messageContact")) return QStringLiteral("contact");
    if (t == QLatin1String("messageCall")) return QStringLiteral("call");
    if (t == QLatin1String("messageGame")) return QStringLiteral("game");
    if (t == QLatin1String("messageInvoice")) return QStringLiteral("invoice");
    if (t == QLatin1String("messageUnsupported")) return QStringLiteral("unsupported");
    if (t.startsWith(QLatin1String("messageChat")) || t.startsWith(QLatin1String("messageBasicGroup"))
            || t.startsWith(QLatin1String("messageSupergroup")) || t == QLatin1String("messagePinMessage")
            || t == QLatin1String("messageScreenshotTaken") || t == QLatin1String("messageContactRegistered")
            || t == QLatin1String("messageCustomServiceAction") || t == QLatin1String("messageExpiredPhoto")
            || t == QLatin1String("messageExpiredVideo") || t == QLatin1String("messagePaymentSuccessful")
            || t == QLatin1String("messageGiftedPremium") || t == QLatin1String("messagePremiumGiveaway")
            || t == QLatin1String("messageGiveaway") || t == QLatin1String("messageWebAppDataSent"))
        return QStringLiteral("service");
    return QStringLiteral("unsupported");
}

QVariant MessageListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_ids.size())
        return QVariant();

    const qint64 msgId = m_ids.at(index.row());
    const QJsonObject msg = m_client->messageObject(msgId);
    if (msg.isEmpty())
        return QVariant();

    const QJsonObject content = msg.value(QStringLiteral("content")).toObject();
    const QString ctype = contentTypeOf(content);
    const bool outgoing = msg.value(QStringLiteral("is_outgoing")).toBool();

    // Main file of the message (for download status / generic file roles)
    QJsonObject mainFile;
    if (ctype == QLatin1String("photo")) {
        const QJsonArray sizes = content.value(QStringLiteral("photo")).toObject().value(QStringLiteral("sizes")).toArray();
        if (!sizes.isEmpty())
            mainFile = sizes.last().toObject().value(QStringLiteral("photo")).toObject();
    } else if (ctype == QLatin1String("video")) {
        mainFile = content.value(QStringLiteral("video")).toObject().value(QStringLiteral("video")).toObject();
    } else if (ctype == QLatin1String("animation")) {
        mainFile = content.value(QStringLiteral("animation")).toObject().value(QStringLiteral("animation")).toObject();
    } else if (ctype == QLatin1String("audio")) {
        mainFile = content.value(QStringLiteral("audio")).toObject().value(QStringLiteral("audio")).toObject();
    } else if (ctype == QLatin1String("voice")) {
        mainFile = content.value(QStringLiteral("voice_note")).toObject().value(QStringLiteral("voice")).toObject();
    } else if (ctype == QLatin1String("videonote")) {
        mainFile = content.value(QStringLiteral("video_note")).toObject().value(QStringLiteral("video")).toObject();
    } else if (ctype == QLatin1String("document")) {
        mainFile = content.value(QStringLiteral("document")).toObject().value(QStringLiteral("document")).toObject();
    } else if (ctype == QLatin1String("sticker")) {
        mainFile = content.value(QStringLiteral("sticker")).toObject().value(QStringLiteral("sticker")).toObject();
    }
    const int mainFileId = mainFile.value(QStringLiteral("id")).toInt();

    switch (role) {
    case MessageIdRole:
        return msgId;
    case SenderIdRole: {
        const QJsonObject sender = msg.value(QStringLiteral("sender_id")).toObject();
        const QString st = sender.value(QStringLiteral("@type")).toString();
        if (st == QLatin1String("messageSenderUser"))
            return sender.value(QStringLiteral("user_id")).toVariant().toLongLong();
        if (st == QLatin1String("messageSenderChat"))
            return sender.value(QStringLiteral("chat_id")).toVariant().toLongLong();
        return QVariant();
    }
    case SenderNameRole:
        return m_client->senderName(msg.value(QStringLiteral("sender_id")).toObject());
    case DateRole:
        return msg.value(QStringLiteral("date")).toVariant().toLongLong();
    case IsOutgoingRole:
        return outgoing;
    case SendingStateRole: {
        const QJsonObject ss = msg.value(QStringLiteral("sending_state")).toObject();
        const QString st = ss.value(QStringLiteral("@type")).toString();
        if (st == QLatin1String("messageSendingStatePending"))
            return QStringLiteral("pending");
        if (st == QLatin1String("messageSendingStateFailed"))
            return QStringLiteral("failed");
        if (outgoing) {
            const QJsonObject chat = m_client->chatObject(msg.value(QStringLiteral("chat_id")).toVariant().toLongLong());
            const qint64 readOut = chat.value(QStringLiteral("last_read_outbox_message_id")).toVariant().toLongLong();
            if (readOut >= msgId)
                return QStringLiteral("read");
            return QStringLiteral("sent");
        }
        return QString();
    }
    case ContentTypeRole:
        return ctype;
    case TextRole: {
        if (ctype == QLatin1String("text"))
            return content.value(QStringLiteral("text")).toObject().value(QStringLiteral("text")).toString();
        if (content.contains(QStringLiteral("caption")))
            return content.value(QStringLiteral("caption")).toObject().value(QStringLiteral("text")).toString();
        if (ctype == QLatin1String("service"))
            return m_client->plainMessageText(msg);
        return QString();
    }
    case FormattedTextRole: {
        QJsonObject ft;
        if (ctype == QLatin1String("text"))
            ft = content.value(QStringLiteral("text")).toObject();
        else if (content.contains(QStringLiteral("caption")))
            ft = content.value(QStringLiteral("caption")).toObject();
        if (ft.isEmpty())
            return QString();
        return m_client->formatEntities(ft.value(QStringLiteral("text")).toString(),
                                        ft.value(QStringLiteral("entities")).toArray());
    }
    case PhotoPathRole: {
        if (ctype == QLatin1String("document")) {
            const QJsonObject doc = content.value(QStringLiteral("document")).toObject();
            if (!documentIsImage(doc))
                return QString();
            return mainFileId ? m_client->filePath(mainFileId) : QString();
        }
        if (ctype != QLatin1String("photo"))
            return QString();
        const QJsonArray sizes = content.value(QStringLiteral("photo")).toObject().value(QStringLiteral("sizes")).toArray();
        // Choose a display size: prefer type "x" (800px) or "m" (320px), else largest.
        QJsonObject chosen;
        for (const QJsonValue &v : sizes) {
            const QJsonObject s = v.toObject();
            const QString t = s.value(QStringLiteral("type")).toString();
            if (t == QLatin1String("x") || t == QLatin1String("m")) {
                chosen = s;
                if (t == QLatin1String("x"))
                    break;
            }
        }
        if (chosen.isEmpty() && !sizes.isEmpty())
            chosen = sizes.last().toObject();
        const QJsonObject f = chosen.value(QStringLiteral("photo")).toObject();
        const int fid = f.value(QStringLiteral("id")).toInt();
        if (!fid)
            return QString();
        m_client->ensureFileDownloaded(fid, 2);
        return m_client->filePath(fid);
    }
    case ThumbPathRole: {
        QJsonObject thumb;
        if (ctype == QLatin1String("photo")) {
            const QJsonArray sizes = content.value(QStringLiteral("photo")).toObject().value(QStringLiteral("sizes")).toArray();
            if (!sizes.isEmpty())
                thumb = sizes.first().toObject().value(QStringLiteral("photo")).toObject();
        } else if (ctype == QLatin1String("video")) {
            thumb = content.value(QStringLiteral("video")).toObject().value(QStringLiteral("thumbnail")).toObject().value(QStringLiteral("file")).toObject();
        } else if (ctype == QLatin1String("animation")) {
            thumb = content.value(QStringLiteral("animation")).toObject().value(QStringLiteral("thumbnail")).toObject().value(QStringLiteral("file")).toObject();
        } else if (ctype == QLatin1String("sticker")) {
            thumb = content.value(QStringLiteral("sticker")).toObject().value(QStringLiteral("thumbnail")).toObject().value(QStringLiteral("file")).toObject();
        } else if (ctype == QLatin1String("document")) {
            thumb = content.value(QStringLiteral("document")).toObject().value(QStringLiteral("thumbnail")).toObject().value(QStringLiteral("file")).toObject();
        } else if (ctype == QLatin1String("audio")) {
            thumb = content.value(QStringLiteral("audio")).toObject().value(QStringLiteral("album_cover_thumbnail")).toObject().value(QStringLiteral("file")).toObject();
        } else if (ctype == QLatin1String("videonote")) {
            thumb = content.value(QStringLiteral("video_note")).toObject().value(QStringLiteral("thumbnail")).toObject().value(QStringLiteral("file")).toObject();
        }
        const int fid = thumb.value(QStringLiteral("id")).toInt();
        if (!fid)
            return QString();
        m_client->ensureFileDownloaded(fid, 1);
        return m_client->filePath(fid);
    }
    case VideoPathRole: {
        if (mainFileId && (ctype == QLatin1String("video") || ctype == QLatin1String("animation") || ctype == QLatin1String("videonote")))
            return m_client->filePath(mainFileId);
        return QString();
    }
    case FilePathRole:
        return mainFileId ? m_client->filePath(mainFileId) : QString();
    case FileNameRole: {
        if (ctype == QLatin1String("document"))
            return content.value(QStringLiteral("document")).toObject().value(QStringLiteral("file_name")).toString();
        if (ctype == QLatin1String("audio")) {
            const QJsonObject a = content.value(QStringLiteral("audio")).toObject();
            return a.value(QStringLiteral("title")).toString();
        }
        if (mainFileId) {
            const QJsonObject f = m_client->fileObject(mainFileId);
            return f.value(QStringLiteral("local")).toObject().value(QStringLiteral("path")).toString();
        }
        return QString();
    }
    case FileSizeRole:
        return mainFile.value(QStringLiteral("size")).toVariant().toLongLong();
    case MimeTypeRole: {
        if (ctype == QLatin1String("document"))
            return content.value(QStringLiteral("document")).toObject().value(QStringLiteral("mime_type")).toString();
        if (ctype == QLatin1String("audio"))
            return content.value(QStringLiteral("audio")).toObject().value(QStringLiteral("mime_type")).toString();
        if (ctype == QLatin1String("video"))
            return content.value(QStringLiteral("video")).toObject().value(QStringLiteral("mime_type")).toString();
        if (ctype == QLatin1String("voice"))
            return content.value(QStringLiteral("voice_note")).toObject().value(QStringLiteral("mime_type")).toString();
        return QString();
    }
    case DurationRole: {
        if (ctype == QLatin1String("video"))
            return content.value(QStringLiteral("video")).toObject().value(QStringLiteral("duration")).toInt();
        if (ctype == QLatin1String("animation"))
            return content.value(QStringLiteral("animation")).toObject().value(QStringLiteral("duration")).toInt();
        if (ctype == QLatin1String("audio"))
            return content.value(QStringLiteral("audio")).toObject().value(QStringLiteral("duration")).toInt();
        if (ctype == QLatin1String("voice"))
            return content.value(QStringLiteral("voice_note")).toObject().value(QStringLiteral("duration")).toInt();
        if (ctype == QLatin1String("videonote"))
            return content.value(QStringLiteral("video_note")).toObject().value(QStringLiteral("duration")).toInt();
        if (ctype == QLatin1String("call"))
            return content.value(QStringLiteral("duration")).toInt();
        return 0;
    }
    case WidthRole: {
        if (ctype == QLatin1String("video"))
            return content.value(QStringLiteral("video")).toObject().value(QStringLiteral("width")).toInt();
        if (ctype == QLatin1String("animation"))
            return content.value(QStringLiteral("animation")).toObject().value(QStringLiteral("width")).toInt();
        if (ctype == QLatin1String("sticker"))
            return content.value(QStringLiteral("sticker")).toObject().value(QStringLiteral("width")).toInt();
        if (ctype == QLatin1String("photo")) {
            const QJsonArray sizes = content.value(QStringLiteral("photo")).toObject().value(QStringLiteral("sizes")).toArray();
            if (!sizes.isEmpty())
                return sizes.last().toObject().value(QStringLiteral("width")).toInt();
        }
        return 0;
    }
    case HeightRole: {
        if (ctype == QLatin1String("video"))
            return content.value(QStringLiteral("video")).toObject().value(QStringLiteral("height")).toInt();
        if (ctype == QLatin1String("animation"))
            return content.value(QStringLiteral("animation")).toObject().value(QStringLiteral("height")).toInt();
        if (ctype == QLatin1String("sticker"))
            return content.value(QStringLiteral("sticker")).toObject().value(QStringLiteral("height")).toInt();
        if (ctype == QLatin1String("photo")) {
            const QJsonArray sizes = content.value(QStringLiteral("photo")).toObject().value(QStringLiteral("sizes")).toArray();
            if (!sizes.isEmpty())
                return sizes.last().toObject().value(QStringLiteral("height")).toInt();
        }
        return 0;
    }
    case IsAnimatedRole: {
        if (ctype == QLatin1String("sticker")) {
            const QJsonObject s = content.value(QStringLiteral("sticker")).toObject();
            return s.value(QStringLiteral("is_animated")).toBool() || s.value(QStringLiteral("is_video")).toBool();
        }
        return ctype == QLatin1String("animation");
    }
    case WaveformRole:
        if (ctype == QLatin1String("voice"))
            return content.value(QStringLiteral("voice_note")).toObject().value(QStringLiteral("waveform")).toString();
        return QString();
    case ReplyToMessageIdRole: {
        const QJsonObject rt = msg.value(QStringLiteral("reply_to")).toObject();
        if (rt.value(QStringLiteral("@type")).toString() == QLatin1String("messageReplyToMessage"))
            return rt.value(QStringLiteral("message_id")).toVariant().toLongLong();
        return QVariant();
    }
    case ReplyToSenderNameRole: {
        const qint64 rid = data(index, ReplyToMessageIdRole).toLongLong();
        if (!rid)
            return QString();
        const QJsonObject rm = m_client->messageObject(rid);
        return m_client->senderName(rm.value(QStringLiteral("sender_id")).toObject());
    }
    case ReplyToTextRole: {
        const qint64 rid = data(index, ReplyToMessageIdRole).toLongLong();
        if (!rid)
            return QString();
        const QJsonObject rm = m_client->messageObject(rid);
        return m_client->plainMessageText(rm);
    }
    case IsEditedRole:
        return msg.value(QStringLiteral("edit_date")).toVariant().toLongLong() > 0;
    case ViewCountRole:
        return msg.value(QStringLiteral("interaction_info")).toObject().value(QStringLiteral("view_count")).toInt();
    case ForwardCountRole:
        return msg.value(QStringLiteral("interaction_info")).toObject().value(QStringLiteral("forward_count")).toInt();
    case IsForwardedRole:
        return msg.contains(QStringLiteral("forward_info")) && !msg.value(QStringLiteral("forward_info")).isNull();
    case ForwardFromNameRole: {
        const QJsonObject fi = msg.value(QStringLiteral("forward_info")).toObject();
        const QJsonObject origin = fi.value(QStringLiteral("origin")).toObject();
        const QString ot = origin.value(QStringLiteral("@type")).toString();
        if (ot == QLatin1String("messageOriginUser"))
            return m_client->userDisplayName(origin.value(QStringLiteral("sender_user_id")).toVariant().toLongLong());
        if (ot == QLatin1String("messageOriginHiddenUser"))
            return origin.value(QStringLiteral("sender_user_name")).toString();
        if (ot == QLatin1String("messageOriginChat"))
            return m_client->chatObject(origin.value(QStringLiteral("sender_chat_id")).toVariant().toLongLong()).value(QStringLiteral("title")).toString();
        if (ot == QLatin1String("messageOriginChannel"))
            return m_client->chatObject(origin.value(QStringLiteral("chat_id")).toVariant().toLongLong()).value(QStringLiteral("title")).toString();
        return QString();
    }
    case LatitudeRole: {
        QJsonObject loc = content.value(QStringLiteral("location")).toObject();
        if (loc.value(QStringLiteral("@type")).toString().isEmpty() && loc.contains(QStringLiteral("location")))
            loc = loc.value(QStringLiteral("location")).toObject(); // liveLocation wrapper
        return loc.value(QStringLiteral("latitude")).toDouble();
    }
    case LongitudeRole: {
        QJsonObject loc = content.value(QStringLiteral("location")).toObject();
        if (loc.value(QStringLiteral("@type")).toString().isEmpty() && loc.contains(QStringLiteral("location")))
            loc = loc.value(QStringLiteral("location")).toObject();
        return loc.value(QStringLiteral("longitude")).toDouble();
    }
    case PollQuestionRole:
        return formattedTextValue(content.value(QStringLiteral("poll")).toObject()
                                 .value(QStringLiteral("question")));
    case PollOptionsRole: {
        const QJsonArray opts = content.value(QStringLiteral("poll")).toObject().value(QStringLiteral("options")).toArray();
        QVariantList list;
        for (const QJsonValue &v : opts) {
            const QJsonObject o = v.toObject();
            QVariantMap m;
            m.insert(QStringLiteral("text"), formattedTextValue(o.value(QStringLiteral("text"))));
            m.insert(QStringLiteral("voterCount"), o.value(QStringLiteral("voter_count")).toInt());
            m.insert(QStringLiteral("isChosen"), o.value(QStringLiteral("is_chosen")).toBool());
            m.insert(QStringLiteral("data"), o.value(QStringLiteral("id")).toString());
            list.append(m);
        }
        return list;
    }
    case PollTotalVotersRole:
        return content.value(QStringLiteral("poll")).toObject().value(QStringLiteral("total_voter_count")).toInt();
    case PollIsClosedRole:
        return content.value(QStringLiteral("poll")).toObject().value(QStringLiteral("is_closed")).toBool();
    case PollIsAnonymousRole:
        return content.value(QStringLiteral("poll")).toObject().value(QStringLiteral("is_anonymous")).toBool();
    case ContactNameRole: {
        const QJsonObject c = content.value(QStringLiteral("contact")).toObject();
        return (c.value(QStringLiteral("first_name")).toString() + QLatin1Char(' ') + c.value(QStringLiteral("last_name")).toString()).trimmed();
    }
    case ContactPhoneRole:
        return content.value(QStringLiteral("contact")).toObject().value(QStringLiteral("phone_number")).toString();
    case WebPageTitleRole:
        return content.value(QStringLiteral("web_page")).toObject().value(QStringLiteral("title")).toString();
    case WebPageUrlRole:
        return content.value(QStringLiteral("web_page")).toObject().value(QStringLiteral("url")).toString();
    case WebPageDescriptionRole:
        return content.value(QStringLiteral("web_page")).toObject().value(QStringLiteral("description")).toString();
    case FileIdRole:
        return mainFileId;
    case IsDownloadingRole: {
        const QJsonObject local = mainFile.value(QStringLiteral("local")).toObject();
        return local.value(QStringLiteral("is_downloading_active")).toBool();
    }
    case DownloadProgressRole: {
        const qint64 size = mainFile.value(QStringLiteral("size")).toVariant().toLongLong();
        const qint64 done = mainFile.value(QStringLiteral("local")).toObject().value(QStringLiteral("downloaded_size")).toVariant().toLongLong();
        if (size <= 0)
            return 0.0;
        return double(done) / double(size);
    }
    case LocalIsCompleteRole:
        return mainFileId ? m_client->fileIsComplete(mainFileId) : false;
    case StickerEmojiRole:
        return content.value(QStringLiteral("sticker")).toObject().value(QStringLiteral("emoji")).toString();
    case CallTypeRole:
        return content.value(QStringLiteral("is_video")).toBool() ? QStringLiteral("video") : QStringLiteral("voice");
    case CallDiscardReasonRole: {
        const QString r = content.value(QStringLiteral("discard_reason")).toObject().value(QStringLiteral("@type")).toString();
        if (r == QLatin1String("callDiscardReasonMissed")) return QStringLiteral("missed");
        if (r == QLatin1String("callDiscardReasonDeclined")) return QStringLiteral("declined");
        if (r == QLatin1String("callDiscardReasonDisconnected")) return QStringLiteral("disconnected");
        if (r == QLatin1String("callDiscardReasonEnded")) return QStringLiteral("ended");
        if (r == QLatin1String("callDiscardReasonHungUp")) return QStringLiteral("hungup");
        return r;
    }
    case CallDurationRole:
        return content.value(QStringLiteral("duration")).toInt();
    case MediaCaptionRole: {
        if (content.contains(QStringLiteral("caption")))
            return content.value(QStringLiteral("caption")).toObject().value(QStringLiteral("text")).toString();
        return QString();
    }
    case IsSpoilerRole:
        return content.value(QStringLiteral("has_spoiler")).toBool()
                || content.value(QStringLiteral("photo")).toObject().value(QStringLiteral("has_spoilers")).toBool();
    case AuthorSignatureRole:
        return msg.value(QStringLiteral("author_signature")).toString();
    case HasTimestampRole:
        return true;
    case IsPinnedRole:
        return msg.value(QStringLiteral("is_pinned")).toBool();
    case ReactionsRole: {
        const QJsonArray reactions = msg.value(QStringLiteral("interaction_info")).toObject()
                .value(QStringLiteral("reactions")).toObject().value(QStringLiteral("reactions")).toArray();
        QVariantList list;
        for (const QJsonValue &v : reactions) {
            const QJsonObject r = v.toObject();
            const QJsonObject rt = r.value(QStringLiteral("type")).toObject();
            QVariantMap e;
            if (rt.value(QStringLiteral("@type")).toString() == QLatin1String("reactionTypeEmoji"))
                e.insert(QStringLiteral("emoji"), rt.value(QStringLiteral("emoji")).toString());
            else
                e.insert(QStringLiteral("emoji"), QStringLiteral("⭐"));
            e.insert(QStringLiteral("count"), r.value(QStringLiteral("total_count")).toInt());
            e.insert(QStringLiteral("isChosen"), r.value(QStringLiteral("is_chosen")).toBool());
            list.append(e);
        }
        return list;
    }
    case InlineKeyboardRole: {
        const QJsonObject markup = msg.value(QStringLiteral("reply_markup")).toObject();
        if (markup.value(QStringLiteral("@type")).toString() != QLatin1String("replyMarkupInlineKeyboard"))
            return QVariantList();
        QVariantList rows;
        const QJsonArray rowsArr = markup.value(QStringLiteral("rows")).toArray();
        for (const QJsonValue &rv : rowsArr) {
            QVariantList buttons;
            const QJsonArray rowArr = rv.toArray();
            for (const QJsonValue &bv : rowArr) {
                const QJsonObject b = bv.toObject();
                const QJsonObject bt = b.value(QStringLiteral("type")).toObject();
                const QString btt = bt.value(QStringLiteral("@type")).toString();
                QVariantMap e;
                e.insert(QStringLiteral("text"), b.value(QStringLiteral("text")).toString());
                e.insert(QStringLiteral("type"), btt);
                e.insert(QStringLiteral("url"), bt.value(QStringLiteral("url")).toString());
                e.insert(QStringLiteral("data"), bt.value(QStringLiteral("data")).toString());
                e.insert(QStringLiteral("userId"), bt.value(QStringLiteral("user_id")).toVariant().toLongLong());
                e.insert(QStringLiteral("copyText"), bt.value(QStringLiteral("text")).toString());
                buttons.append(e);
            }
            rows.append(buttons);
        }
        return rows;
    }
    case StickerFormatRole: {
        const QString fmt = content.value(QStringLiteral("sticker")).toObject()
                .value(QStringLiteral("format")).toObject().value(QStringLiteral("@type")).toString();
        if ((fmt == QLatin1String("stickerFormatWebm") || fmt == QLatin1String("stickerFormatTgs")) && mainFileId)
            m_client->ensureFileDownloaded(mainFileId, 2);
        return fmt;
    }
    case InvoiceTitleRole:
        return content.value(QStringLiteral("title")).toString();
    case InvoiceDescriptionRole:
        return content.value(QStringLiteral("description")).toString();
    case InvoiceAmountRole:
        return content.value(QStringLiteral("total_amount")).toVariant().toLongLong();
    case InvoiceCurrencyRole:
        return content.value(QStringLiteral("currency")).toString();
    case IsLiveLocationRole:
        return content.value(QStringLiteral("@type")).toString() == QLatin1String("messageLiveLocation");
    case IsUnreadRole:
        return m_client->isMessageUnread(msg);
    case ShowUnreadDividerRole: {
        if (!m_client->isMessageUnread(msg))
            return false;
        const int row = index.row();
        if (row + 1 >= m_ids.size())
            return true;
        const QJsonObject older = m_client->messageObject(m_ids.at(row + 1));
        return older.isEmpty() || !m_client->isMessageUnread(older);
    }
    case SenderPhotoPathRole: {
        const QJsonObject sender = msg.value(QStringLiteral("sender_id")).toObject();
        if (sender.value(QStringLiteral("@type")).toString() == QLatin1String("messageSenderUser")) {
            const qint64 uid = sender.value(QStringLiteral("user_id")).toVariant().toLongLong();
            const QJsonObject photo = m_client->userObject(uid).value(QStringLiteral("profile_photo")).toObject();
            const int fid = photo.value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
            if (fid) {
                m_client->ensureFileDownloaded(fid, 1);
                return m_client->filePath(fid);
            }
        } else if (sender.value(QStringLiteral("@type")).toString() == QLatin1String("messageSenderChat")) {
            const qint64 cid = sender.value(QStringLiteral("chat_id")).toVariant().toLongLong();
            const int fid = m_client->chatObject(cid).value(QStringLiteral("photo")).toObject()
                    .value(QStringLiteral("small")).toObject().value(QStringLiteral("id")).toInt();
            if (fid) {
                m_client->ensureFileDownloaded(fid, 1);
                return m_client->filePath(fid);
            }
        }
        return QString();
    }
    case SenderInitialsRole:
        return m_client->chatInitials(m_client->senderName(msg.value(QStringLiteral("sender_id")).toObject()));
    case SenderColorRole:
        return m_client->avatarColor(m_client->senderName(msg.value(QStringLiteral("sender_id")).toObject()));
    case ShowSenderAvatarRole: {
        if (msg.value(QStringLiteral("is_outgoing")).toBool())
            return false;
        const int row = index.row();
        if (row + 1 >= m_ids.size())
            return true;
        const QJsonObject older = m_client->messageObject(m_ids.at(row + 1));
        if (older.isEmpty())
            return true;
        const QJsonObject s1 = msg.value(QStringLiteral("sender_id")).toObject();
        const QJsonObject s2 = older.value(QStringLiteral("sender_id")).toObject();
        return s1.value(QStringLiteral("@type")).toString() != s2.value(QStringLiteral("@type")).toString()
                || s1.value(QStringLiteral("user_id")) != s2.value(QStringLiteral("user_id"))
                || s1.value(QStringLiteral("chat_id")) != s2.value(QStringLiteral("chat_id"));
    }
    case WebPagePhotoRole: {
        const QJsonObject page = content.value(QStringLiteral("web_page")).toObject();
        const QJsonArray sizes = page.value(QStringLiteral("photo")).toObject().value(QStringLiteral("sizes")).toArray();
        int fid = 0;
        for (const QJsonValue &v : sizes) {
            const QJsonObject s = v.toObject();
            const QString t = s.value(QStringLiteral("type")).toString();
            if (t == QLatin1String("m") || t == QLatin1String("x")) {
                fid = s.value(QStringLiteral("photo")).toObject().value(QStringLiteral("id")).toInt();
                if (t == QLatin1String("x"))
                    break;
            }
        }
        if (!fid && !sizes.isEmpty())
            fid = sizes.first().toObject().value(QStringLiteral("photo")).toObject().value(QStringLiteral("id")).toInt();
        if (!fid)
            return QString();
        m_client->ensureFileDownloaded(fid, 1);
        return m_client->filePath(fid);
    }
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> MessageListModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[MessageIdRole] = "messageId";
    roles[SenderIdRole] = "senderId";
    roles[SenderNameRole] = "senderName";
    roles[DateRole] = "date";
    roles[IsOutgoingRole] = "isOutgoing";
    roles[SendingStateRole] = "sendingState";
    roles[ContentTypeRole] = "contentType";
    roles[TextRole] = "text";
    roles[FormattedTextRole] = "formattedText";
    roles[PhotoPathRole] = "photoPath";
    roles[ThumbPathRole] = "thumbPath";
    roles[VideoPathRole] = "videoPath";
    roles[FilePathRole] = "filePath";
    roles[FileNameRole] = "fileName";
    roles[FileSizeRole] = "fileSize";
    roles[MimeTypeRole] = "mimeType";
    roles[DurationRole] = "duration";
    roles[WidthRole] = "mediaWidth";
    roles[HeightRole] = "mediaHeight";
    roles[IsAnimatedRole] = "isAnimated";
    roles[WaveformRole] = "waveform";
    roles[ReplyToMessageIdRole] = "replyToMessageId";
    roles[ReplyToSenderNameRole] = "replyToSenderName";
    roles[ReplyToTextRole] = "replyToText";
    roles[IsEditedRole] = "isEdited";
    roles[ViewCountRole] = "viewCount";
    roles[ForwardCountRole] = "forwardCount";
    roles[IsForwardedRole] = "isForwarded";
    roles[ForwardFromNameRole] = "forwardFromName";
    roles[LatitudeRole] = "latitude";
    roles[LongitudeRole] = "longitude";
    roles[PollQuestionRole] = "pollQuestion";
    roles[PollOptionsRole] = "pollOptions";
    roles[PollTotalVotersRole] = "pollTotalVoters";
    roles[PollIsClosedRole] = "pollIsClosed";
    roles[PollIsAnonymousRole] = "pollIsAnonymous";
    roles[ContactNameRole] = "contactName";
    roles[ContactPhoneRole] = "contactPhone";
    roles[WebPageTitleRole] = "webPageTitle";
    roles[WebPageUrlRole] = "webPageUrl";
    roles[WebPageDescriptionRole] = "webPageDescription";
    roles[FileIdRole] = "fileId";
    roles[IsDownloadingRole] = "isDownloading";
    roles[DownloadProgressRole] = "downloadProgress";
    roles[LocalIsCompleteRole] = "localIsComplete";
    roles[StickerEmojiRole] = "stickerEmoji";
    roles[CallTypeRole] = "callType";
    roles[CallDiscardReasonRole] = "callDiscardReason";
    roles[CallDurationRole] = "callDuration";
    roles[MediaCaptionRole] = "mediaCaption";
    roles[IsSpoilerRole] = "isSpoiler";
    roles[AuthorSignatureRole] = "authorSignature";
    roles[HasTimestampRole] = "hasTimestamp";
    roles[IsPinnedRole] = "isPinned";
    roles[ReactionsRole] = "reactions";
    roles[InlineKeyboardRole] = "inlineKeyboard";
    roles[StickerFormatRole] = "stickerFormat";
    roles[InvoiceTitleRole] = "invoiceTitle";
    roles[InvoiceDescriptionRole] = "invoiceDescription";
    roles[InvoiceAmountRole] = "invoiceAmount";
    roles[InvoiceCurrencyRole] = "invoiceCurrency";
    roles[WebPagePhotoRole] = "webPagePhoto";
    roles[IsLiveLocationRole] = "isLiveLocation";
    roles[IsUnreadRole] = "isUnread";
    roles[ShowUnreadDividerRole] = "showUnreadDivider";
    roles[SenderPhotoPathRole] = "senderPhotoPath";
    roles[SenderInitialsRole] = "senderInitials";
    roles[SenderColorRole] = "senderColor";
    roles[ShowSenderAvatarRole] = "showSenderAvatar";
    return roles;
}

void MessageListModel::setMessages(const QVector<qint64> &idsNewestFirst)
{
    beginResetModel();
    m_ids = idsNewestFirst;
    endResetModel();
}

void MessageListModel::prependMessages(const QVector<qint64> &idsNewestFirst)
{
    // Older messages go to the end of the newest-first vector.
    if (idsNewestFirst.isEmpty())
        return;
    const int first = m_ids.size();
    beginInsertRows(QModelIndex(), first, first + idsNewestFirst.size() - 1);
    for (qint64 id : idsNewestFirst) {
        if (!m_ids.contains(id))
            m_ids.append(id);
    }
    endInsertRows();
}

void MessageListModel::addNewMessage(qint64 messageId)
{
    if (m_ids.contains(messageId)) {
        messageChanged(messageId);
        return;
    }
    beginInsertRows(QModelIndex(), 0, 0);
    m_ids.prepend(messageId);
    endInsertRows();
}

void MessageListModel::removeMessages(const QVector<qint64> &ids)
{
    for (qint64 id : ids) {
        const int row = m_ids.indexOf(id);
        if (row >= 0) {
            beginRemoveRows(QModelIndex(), row, row);
            m_ids.removeAt(row);
            endRemoveRows();
        }
    }
}

void MessageListModel::messageChanged(qint64 messageId)
{
    const int row = rowOf(messageId);
    if (row >= 0) {
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx);
    }
}

void MessageListModel::notifyFileChanged()
{
    if (!m_ids.isEmpty())
        emit dataChanged(index(0), index(m_ids.size() - 1));
}

void MessageListModel::clear()
{
    beginResetModel();
    m_ids.clear();
    endResetModel();
}