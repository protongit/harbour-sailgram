import QtQuick 2.2
import QtQuick.Window 2.0
import Sailfish.Silica 1.0
import QtMultimedia 5.6

Item {
    id: messageRoot

    property var hostPage
    property var stack
    // Model row, used by ChatPage to measure the visible range.
    readonly property int modelIndex: index
    property real maxBubbleWidth: width * 0.82

    width: ListView.view ? ListView.view.width : Screen.width
    height: contentColumn.height + Theme.paddingSmall / 2

    readonly property bool isOut: model.isOutgoing
    readonly property string ctype: model.contentType
    readonly property bool isImageDocument: ctype === "document"
        && ((model.mimeType !== undefined && model.mimeType.indexOf("image/") === 0)
            || /\.(jpe?g|png|gif|webp|bmp|heic|heif)$/i.test(model.fileName || ""))
    readonly property bool isService: ctype === "service"
    readonly property bool groupChat: tg.currentChatType === "group" || tg.currentChatType === "supergroup"
    readonly property bool showSenderAvatar: !isOut && groupChat && model.showSenderAvatar === true
    // Roles can be absent on messages without keyboard/reactions.
    readonly property var inlineRows: model.inlineKeyboard !== undefined && model.inlineKeyboard !== null
                                       ? model.inlineKeyboard : []
    readonly property var reactionList: model.reactions !== undefined && model.reactions !== null
                                        ? model.reactions : []
    readonly property var pollOptionsList: model.pollOptions !== undefined && model.pollOptions !== null
                                           ? model.pollOptions : []
    readonly property string pollQuestionText: model.pollQuestion !== undefined ? model.pollQuestion : ""
    readonly property int pollVotersCount: model.pollTotalVoters !== undefined ? model.pollTotalVoters : 0
    readonly property bool pollClosed: model.pollIsClosed === true
    readonly property bool pollAnonymous: model.pollIsAnonymous === true
    readonly property var messageIdValue: model.messageId
    readonly property bool showDateSeparator: {
        if (index + 1 >= ListView.view.count)
            return true
        var olderId = tg.messages.messageIdAt(index + 1)
        var older = tg.messageInfo(olderId)
        var d1 = new Date(model.date * 1000)
        var d2 = new Date((older.date || 0) * 1000)
        return d1.toDateString() !== d2.toDateString()
    }

    function openActions() {
        hostPage.openMessageActions(model.messageId)
    }

    function handleLink(link) {
        if (link.indexOf("user:") === 0) {
            var uid = parseInt(link.substring(5))
            stack.push(Qt.resolvedUrl("../pages/ProfilePage.qml"), { userId: uid })
        } else if (link.indexOf("mention:") === 0) {
            tg.searchPublicChat(link.substring(8))
            stack.push(Qt.resolvedUrl("../pages/SearchPage.qml"), { query: link.substring(8) })
        } else if (link.indexOf("command:") === 0) {
            tg.sendText(link.substring(8))
        } else if (link.indexOf("hashtag:") === 0) {
            stack.push(Qt.resolvedUrl("../pages/SearchPage.qml"), { query: link.substring(8) })
        } else {
            Qt.openUrlExternally(link)
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: !isService
        onPressAndHold: messageRoot.openActions()
        onClicked: {
            // taps on media are handled by their own MouseAreas
        }
    }

    Column {
        id: contentColumn
        width: parent.width
        spacing: Theme.paddingSmall / 2

        // ---- date separator ----
        Label {
            visible: messageRoot.showDateSeparator
            anchors.horizontalCenter: parent.horizontalCenter
            text: new Date(model.date * 1000).toLocaleDateString(Qt.locale(), "d MMMM yyyy")
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeExtraSmall
            topPadding: Theme.paddingSmall
            bottomPadding: Theme.paddingSmall
        }

        // ---- service message ----
        Label {
            visible: isService
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width - 2 * Theme.horizontalPageMargin
            horizontalAlignment: Text.AlignHCenter
            text: model.senderName !== "" && model.text.indexOf(model.senderName) !== 0
                  ? model.senderName + " " + model.text : model.text
            wrapMode: Text.Wrap
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeExtraSmall
        }

        // ---- bubble ----
        Row {
            id: bubbleRow
            visible: !isService
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * Theme.horizontalPageMargin
            layoutDirection: isOut ? Qt.RightToLeft : Qt.LeftToRight
            spacing: Theme.paddingSmall

            Item {
                // Always reserve the avatar gutter in group chats so consecutive
                // messages from the same sender stay aligned; only the avatar
                // itself is hidden for subsequent messages.
                width: messageRoot.groupChat && !messageRoot.isOut
                       ? Theme.itemSizeSmall * 0.75 + Theme.paddingSmall : 0
                height: 1
                Avatar {
                    visible: messageRoot.showSenderAvatar
                    anchors.top: parent.top
                    anchors.right: parent.right
                    size: Theme.itemSizeSmall * 0.75
                    photoPath: model.senderPhotoPath
                    initials: model.senderInitials
                    colorIndex: model.senderColor
                }
            }

            Rectangle {
                id: bubble
                width: Math.min(bubbleContent.width + 2 * Theme.paddingMedium, messageRoot.maxBubbleWidth)
                height: bubbleContent.height + 2 * Theme.paddingSmall
                radius: Theme.paddingMedium
                color: isOut ? Theme.rgba(Theme.highlightColor, 0.22)
                             : (model.isUnread === true ? Theme.rgba(Theme.highlightColor, 0.32)
                                                        : Theme.rgba(Theme.secondaryColor, 0.14))
                border.width: model.isUnread === true && !isOut ? 2 : 0
                border.color: Theme.rgba(Theme.highlightColor, 0.85)

                Column {
                    id: bubbleContent
                    x: Theme.paddingMedium
                    y: Theme.paddingSmall
                    width: Math.min(implicitWidth, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
                    spacing: Theme.paddingSmall / 2

                    // forwarded from
                    Label {
                        visible: model.isForwarded
                        width: Math.min(implicitWidth, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
                        text: "Reenviado de " + model.forwardFromName
                        color: Theme.highlightColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                        truncationMode: TruncationMode.Fade
                    }

                    // sender (incoming group messages)
                    Label {
                        visible: !isOut && (tg.currentChatType === "group" || tg.currentChatType === "supergroup")
                        width: Math.min(implicitWidth, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
                        text: model.senderName + (model.authorSignature !== "" ? " (" + model.authorSignature + ")" : "")
                        color: Theme.highlightColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                        font.bold: true
                        truncationMode: TruncationMode.Fade
                    }

                    // reply preview
                    Rectangle {
                        visible: model.replyToMessageId !== 0 && model.replyToMessageId !== undefined
                        width: Math.min(messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium,
                                        Math.max(Theme.itemSizeLarge,
                                                 Math.max(replySender.implicitWidth, replyTextLabel.implicitWidth) + Theme.paddingLarge))
                        height: replyContent.height + Theme.paddingSmall
                        color: Theme.rgba(Theme.highlightColor, 0.15)
                        radius: Theme.paddingSmall / 2

                        MouseArea {
                            anchors.fill: parent
                            onClicked: hostPage.jumpToMessage(model.replyToMessageId)
                        }

                        Row {
                            id: replyContent
                            x: Theme.paddingSmall
                            y: Theme.paddingSmall / 2
                            spacing: Theme.paddingSmall

                            Rectangle {
                                width: 3
                                height: replyColumn.height
                                color: Theme.highlightColor
                            }
                            Column {
                                id: replyColumn
                                width: Math.min(messageRoot.maxBubbleWidth - 4 * Theme.paddingMedium,
                                                Math.max(replySender.implicitWidth, replyTextLabel.implicitWidth))
                                Label {
                                    id: replySender
                                    width: parent.width
                                    text: model.replyToSenderName
                                    color: Theme.highlightColor
                                    font.pixelSize: Theme.fontSizeExtraSmall
                                    maximumLineCount: 1
                                    truncationMode: TruncationMode.Fade
                                }
                                Label {
                                    id: replyTextLabel
                                    width: parent.width
                                    text: model.replyToText
                                    color: Theme.secondaryColor
                                    font.pixelSize: Theme.fontSizeExtraSmall
                                    maximumLineCount: 1
                                    truncationMode: TruncationMode.Fade
                                }
                            }
                        }
                    }

                    // ---- content ----
                    Loader {
                        id: contentLoader
                        sourceComponent: {
                            switch (ctype) {
                            case "text": return textComponent
                            case "photo": return photoComponent
                            case "video": return videoComponent
                            case "animation": return videoComponent
                            case "videonote": return videoComponent
                            case "sticker": return stickerComponent
                            case "document": return messageRoot.isImageDocument
                                                   ? photoComponent : documentComponent
                            case "audio": return audioComponent
                            case "voice": return voiceComponent
                            case "location": return locationComponent
                            case "poll": return pollComponent
                            case "contact": return contactComponent
                            case "call": return callComponent
                            case "invoice": return invoiceComponent
                            default: return unsupportedComponent
                            }
                        }
                    }

                    // inline bot keyboard
                    Column {
                        visible: messageRoot.inlineRows.length > 0
                        width: messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium
                        spacing: Theme.paddingSmall / 2
                        Repeater {
                            model: messageRoot.inlineRows
                            delegate: Row {
                                id: inlineRow
                                property var rowData: modelData
                                spacing: Theme.paddingSmall / 2
                                width: parent.width
                                Repeater {
                                    model: inlineRow.rowData
                                    delegate: Button {
                                        text: modelData.text
                                        height: Theme.itemSizeExtraSmall
                                        width: (inlineRow.width - (inlineRow.rowData.length - 1) * Theme.paddingSmall / 2) / inlineRow.rowData.length
                                        onClicked: {
                                            var t = modelData.type
                                            if (t === "inlineKeyboardButtonTypeUrl" || t === "inlineKeyboardButtonTypeLoginUrl" || t === "inlineKeyboardButtonTypeWebApp") {
                                                Qt.openUrlExternally(modelData.url)
                                            } else if (t === "inlineKeyboardButtonTypeCallback" || t === "inlineKeyboardButtonTypeCallbackWithPassword") {
                                                tg.pressInlineButton(messageRoot.model.messageId, modelData.data)
                                            } else if (t === "inlineKeyboardButtonTypeCopyText") {
                                                tg.copyToClipboard(modelData.copyText)
                                            } else if (t === "inlineKeyboardButtonTypeUser") {
                                                stack.push(Qt.resolvedUrl("../pages/ProfilePage.qml"), { userId: modelData.userId })
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // reactions
                    Flow {
                        visible: messageRoot.reactionList.length > 0
                        width: messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium
                        height: childrenRect.height
                        spacing: Theme.paddingSmall / 2
                        Repeater {
                            model: messageRoot.reactionList
                            delegate: Rectangle {
                                width: reactionLabel.implicitWidth + Theme.paddingMedium
                                height: reactionLabel.implicitHeight + Theme.paddingSmall / 2
                                radius: height / 2
                                color: modelData.isChosen ? Theme.rgba(Theme.highlightColor, 0.4) : Theme.rgba(Theme.secondaryColor, 0.2)
                                Label {
                                    id: reactionLabel
                                    anchors.centerIn: parent
                                    text: modelData.emoji + " " + modelData.count
                                    font.pixelSize: Theme.fontSizeExtraSmall
                                    color: Theme.primaryColor
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: tg.addReaction(messageRoot.model.messageId, modelData.emoji)
                                }
                            }
                        }
                    }

                    // caption for media
                    Label {
                        visible: model.mediaCaption !== "" && ctype !== "text"
                        width: Math.min(implicitWidth, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
                        text: model.mediaCaption
                        textFormat: Text.StyledText
                        wrapMode: Text.Wrap
                        color: Theme.primaryColor
                        font.pixelSize: Theme.fontSizeSmall
                        linkColor: Theme.highlightColor
                        onLinkActivated: messageRoot.handleLink(link)
                    }

                    // web page preview
                    Rectangle {
                        visible: model.webPageTitle !== ""
                        width: Math.min(messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium, 300)
                        height: webCol.height + 2 * Theme.paddingSmall
                        color: Theme.rgba(Theme.highlightColor, 0.10)
                        radius: Theme.paddingSmall / 2

                        Column {
                            id: webCol
                            x: Theme.paddingSmall
                            y: Theme.paddingSmall
                            width: parent.width - 2 * Theme.paddingSmall
                            spacing: 2
                            Image {
                                width: parent.width
                                height: 90
                                visible: model.webPagePhoto !== ""
                                source: model.webPagePhoto !== "" ? "file://" + model.webPagePhoto : ""
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                            }
                            Label {
                                width: parent.width
                                text: model.webPageTitle
                                color: Theme.highlightColor
                                font.pixelSize: Theme.fontSizeExtraSmall
                                font.bold: true
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                            }
                            Label {
                                width: parent.width
                                visible: model.webPageDescription !== ""
                                text: model.webPageDescription
                                color: Theme.secondaryColor
                                font.pixelSize: Theme.fontSizeExtraSmall
                                wrapMode: Text.Wrap
                                maximumLineCount: 3
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Qt.openUrlExternally(model.webPageUrl)
                        }
                    }

                    // ---- footer: time + state ----
                    Row {
                        anchors.right: parent.right
                        spacing: Theme.paddingSmall / 2

                        Label {
                            visible: model.isEdited
                            text: "editado"
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Label {
                            visible: model.viewCount > 0
                            text: "👁 " + model.viewCount
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Label {
                            text: tg.formatTime(model.date)
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Label {
                            visible: isOut
                            text: model.sendingState === "read" ? "✓✓"
                                : model.sendingState === "pending" ? "🕓"
                                : model.sendingState === "failed" ? "⚠"
                                : "✓"
                            color: model.sendingState === "read" ? Theme.highlightColor
                                 : model.sendingState === "failed" ? Theme.errorColor
                                 : Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                }
            }
        }
    }

    // ================= content components =================

    Component {
        id: textComponent
        Label {
            width: Math.min(implicitWidth, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
            text: model.formattedText
            textFormat: Text.StyledText
            wrapMode: Text.Wrap
            color: Theme.primaryColor
            font.pixelSize: Theme.fontSizeMedium
            linkColor: Theme.highlightColor
            onLinkActivated: messageRoot.handleLink(link)
        }
    }

    Component {
        id: photoComponent
        Item {
            width: Math.min(model.mediaWidth > 0 ? model.mediaWidth : 300, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
            height: model.mediaWidth > 0 && model.mediaHeight > 0
                    ? width * model.mediaHeight / model.mediaWidth
                    : width * 0.75

            Image {
                anchors.fill: parent
                source: model.photoPath !== "" ? "file://" + model.photoPath
                       : (model.thumbPath !== "" ? "file://" + model.thumbPath : "")
                fillMode: Image.PreserveAspectCrop
                smooth: true
                asynchronous: true
            }

            Rectangle {
                anchors.fill: parent
                visible: model.photoPath === "" && model.thumbPath === "" && !model.isDownloading
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.5)
                IconButton {
                    anchors.centerIn: parent
                    icon.source: "image://theme/icon-m-cloud-download"
                    onClicked: tg.downloadFile(model.fileId)
                }
            }

            BusyIndicator {
                anchors.centerIn: parent
                running: model.isDownloading
                size: BusyIndicatorSize.Medium
            }

            Label {
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                visible: model.isDownloading
                text: Math.round(model.downloadProgress * 100) + "%"
                color: Theme.primaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    var full = model.photoPath
                    var thumb = model.thumbPath
                    if (full === "" && thumb === "" && model.fileId)
                        tg.downloadFile(model.fileId)
                    stack.push(Qt.resolvedUrl("../pages/MediaViewerPage.qml"), {
                        photoPath: full,
                        fallbackPath: thumb,
                        fileId: model.fileId,
                        caption: model.mediaCaption
                    })
                }
            }
        }
    }

    Component {
        id: videoComponent
        Item {
            width: Math.min(model.mediaWidth > 0 ? model.mediaWidth : 300, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
            height: model.mediaWidth > 0 && model.mediaHeight > 0
                    ? width * model.mediaHeight / model.mediaWidth
                    : width * 0.6

            Image {
                anchors.fill: parent
                source: model.thumbPath !== "" ? "file://" + model.thumbPath : ""
                fillMode: Image.PreserveAspectCrop
                smooth: true
            }
            Rectangle {
                anchors.fill: parent
                color: Theme.rgba("black", 0.25)
            }
            IconButton {
                anchors.centerIn: parent
                icon.source: model.localIsComplete ? "image://theme/icon-m-play" : "image://theme/icon-m-cloud-download"
                onClicked: {
                    if (model.localIsComplete && model.videoPath !== "") {
                        stack.push(Qt.resolvedUrl("../pages/VideoPlayerPage.qml"), {
                            videoPath: model.videoPath
                        })
                    } else {
                        tg.downloadFile(model.fileId)
                    }
                }
            }
            Label {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: Theme.paddingSmall
                text: tg.formatDuration(model.duration)
                color: "white"
                font.pixelSize: Theme.fontSizeExtraSmall
            }
            BusyIndicator {
                anchors.centerIn: parent
                running: model.isDownloading
                size: BusyIndicatorSize.Medium
            }
        }
    }

    Component {
        id: stickerComponent
        Item {
            width: Math.min(192, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
            height: width

            // Video stickers (WebM) play inline.
            Video {
                anchors.fill: parent
                visible: model.stickerFormat === "stickerFormatWebm" && model.localIsComplete
                source: visible ? "file://" + model.filePath : ""
                autoPlay: true
                muted: true
                fillMode: VideoOutput.PreserveAspectFit
                onStopped: if (visible) play()
            }

            // Animated Lottie stickers (TGS) rendered with rlottie.
            Item {
                id: tgsAnim
                anchors.fill: parent
                visible: model.stickerFormat === "stickerFormatTgs" && model.localIsComplete
                property var meta: visible ? tg.lottieInfo(model.filePath) : ({})
                property int frame: 0
                Image {
                    anchors.fill: parent
                    cache: false
                    asynchronous: true
                    source: tgsAnim.visible ? "image://lottie/" + encodeURIComponent(model.filePath) + "|" + tgsAnim.frame + "|192" : ""
                    fillMode: Image.PreserveAspectFit
                }
                Timer {
                    interval: Math.max(16, Math.round(1000 / (tgsAnim.meta.fps || 30)))
                    running: tgsAnim.visible && (tgsAnim.meta.frames || 0) > 0
                    repeat: true
                    onTriggered: tgsAnim.frame = (tgsAnim.frame + 1) % tgsAnim.meta.frames
                }
            }

            // Static stickers (WebP) and fallbacks.
            Image {
                anchors.fill: parent
                visible: (model.stickerFormat !== "stickerFormatWebm" && model.stickerFormat !== "stickerFormatTgs") || !model.localIsComplete
                source: model.thumbPath !== "" ? "file://" + model.thumbPath
                       : (model.filePath !== "" && model.stickerFormat !== "stickerFormatTgs" ? "file://" + model.filePath : "")
                fillMode: Image.PreserveAspectFit
                smooth: true
            }
        }
    }

    Component {
        id: invoiceComponent
        Column {
            width: Math.min(implicitWidth, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
            spacing: Theme.paddingSmall / 2
            Label {
                width: parent.width
                text: "💳 " + model.invoiceTitle
                wrapMode: Text.Wrap
                color: Theme.primaryColor
                font.pixelSize: Theme.fontSizeSmall
                font.bold: true
            }
            Label {
                width: parent.width
                visible: model.invoiceDescription !== ""
                text: model.invoiceDescription
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }
            Label {
                width: parent.width
                text: (model.invoiceAmount / 100).toFixed(2) + " " + model.invoiceCurrency
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
            }
            Label {
                width: parent.width
                text: "Los pagos no están disponibles en Sailgram"
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                font.italic: true
            }
        }
    }

    Component {
        id: documentComponent
        Row {
            spacing: Theme.paddingMedium
            width: Math.min(implicitWidth, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)

            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                icon.source: model.localIsComplete ? "image://theme/icon-m-document" : "image://theme/icon-m-cloud-download"
                onClicked: {
                    if (model.localIsComplete) {
                        var saved = tg.saveFileToDownloadsPath(model.fileId, model.fileName)
                        if (saved !== "")
                            Qt.openUrlExternally("file://" + saved)
                    } else {
                        tg.downloadFile(model.fileId)
                    }
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, messageRoot.maxBubbleWidth - Theme.itemSizeMedium - 3 * Theme.paddingMedium)
                Label {
                    width: parent.width
                    text: model.fileName
                    color: Theme.primaryColor
                    font.pixelSize: Theme.fontSizeSmall
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    text: model.isDownloading ? Math.round(model.downloadProgress * 100) + "%" : tg.fileSizeString(model.fileSize)
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
            }
        }
    }

    Component {
        id: audioComponent
        Row {
            spacing: Theme.paddingMedium

            Audio {
                id: audioPlayer
                source: model.localIsComplete && model.filePath !== "" ? "file://" + model.filePath : ""
            }

            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                icon.source: !model.localIsComplete ? "image://theme/icon-m-cloud-download"
                           : audioPlayer.playbackState === Audio.PlayingState ? "image://theme/icon-m-pause"
                           : "image://theme/icon-m-play"
                onClicked: {
                    if (!model.localIsComplete) {
                        tg.downloadFile(model.fileId)
                    } else if (audioPlayer.playbackState === Audio.PlayingState) {
                        audioPlayer.pause()
                    } else {
                        audioPlayer.play()
                    }
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    text: model.fileName !== "" ? model.fileName : "Audio"
                    color: Theme.primaryColor
                    font.pixelSize: Theme.fontSizeSmall
                }
                Label {
                    text: tg.formatDuration(model.duration)
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
            }
        }
    }

    Component {
        id: voiceComponent
        Row {
            spacing: Theme.paddingMedium

            Audio {
                id: voicePlayer
                source: model.localIsComplete && model.filePath !== "" ? "file://" + model.filePath : ""
            }

            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                icon.source: !model.localIsComplete ? "image://theme/icon-m-cloud-download"
                           : voicePlayer.playbackState === Audio.PlayingState ? "image://theme/icon-m-pause"
                           : "image://theme/icon-m-play"
                onClicked: {
                    if (!model.localIsComplete) {
                        tg.downloadFile(model.fileId)
                    } else if (voicePlayer.playbackState === Audio.PlayingState) {
                        voicePlayer.pause()
                    } else {
                        voicePlayer.play()
                    }
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                Label {
                    text: "Mensaje de voz · " + tg.formatDuration(model.duration)
                    color: Theme.primaryColor
                    font.pixelSize: Theme.fontSizeSmall
                }

                Item {
                    id: waveformItem
                    width: Math.min(messageRoot.maxBubbleWidth - 4 * Theme.paddingMedium - Theme.iconSizeMedium, 320)
                    height: Theme.paddingLarge
                    property var samples: tg.waveformValues(model.waveform)
                    property real progress: voicePlayer.duration > 0
                                            ? voicePlayer.position / voicePlayer.duration : 0

                    Row {
                        anchors.fill: parent
                        spacing: 1
                        Repeater {
                            id: waveformRepeater
                            model: Math.min(waveformItem.samples.length, 56)
                            delegate: Rectangle {
                                width: Math.max(1, (waveformItem.width - (waveformRepeater.count - 1))
                                                    / Math.max(1, waveformRepeater.count))
                                height: Math.max(2, waveformItem.height * (waveformItem.samples[index] / 31))
                                anchors.bottom: parent.bottom
                                radius: 1
                                color: (index / Math.max(1, waveformRepeater.count)) < waveformItem.progress
                                       ? Theme.highlightColor
                                       : Theme.rgba(Theme.primaryColor, 0.5)
                            }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: locationComponent
        Item {
            width: locationRow.width
            height: locationRow.height

        Row {
            id: locationRow
            spacing: Theme.paddingMedium
            Image {
                anchors.verticalCenter: parent.verticalCenter
                source: "image://theme/icon-m-location"
                width: Theme.iconSizeMedium
                height: width
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    text: model.isLiveLocation ? "Ubicación en vivo" : "Ubicación"
                    color: model.isLiveLocation ? Theme.highlightColor : Theme.primaryColor
                    font.pixelSize: Theme.fontSizeSmall
                }
                Label {
                    text: model.latitude.toFixed(5) + ", " + model.longitude.toFixed(5)
                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: Qt.openUrlExternally("https://www.openstreetmap.org/?mlat=" + model.latitude + "&mlon=" + model.longitude + "#map=15/" + model.latitude + "/" + model.longitude)
        }
        }
    }

    Component {
        id: pollComponent
        Column {
            id: pollCol
            width: messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium
            spacing: Theme.paddingSmall

            Label {
                width: parent.width
                text: "📊 " + messageRoot.pollQuestionText
                wrapMode: Text.Wrap
                color: Theme.primaryColor
                font.pixelSize: Theme.fontSizeSmall
                font.bold: true
            }

            Repeater {
                model: messageRoot.pollOptionsList
                delegate: Rectangle {
                    width: pollCol.width
                    height: optColumn.height + Theme.paddingSmall
                    radius: Theme.paddingSmall
                    color: modelData.isChosen ? Theme.rgba(Theme.highlightColor, 0.30)
                                              : Theme.rgba(Theme.secondaryColor, 0.12)
                    border.width: modelData.isChosen ? 1 : 0
                    border.color: Theme.rgba(Theme.highlightColor, 0.7)

                    Column {
                        id: optColumn
                        x: Theme.paddingSmall
                        y: Theme.paddingSmall / 2
                        width: parent.width - 2 * Theme.paddingSmall
                        spacing: 2
                        Row {
                            width: parent.width
                            spacing: Theme.paddingSmall
                            Label {
                                width: parent.width - pctLabel.width - Theme.paddingSmall
                                text: (modelData.isChosen ? "✓ " : "") + modelData.text
                                wrapMode: Text.Wrap
                                color: Theme.primaryColor
                                font.pixelSize: Theme.fontSizeSmall
                            }
                            Label {
                                id: pctLabel
                                text: messageRoot.pollVotersCount > 0
                                      ? Math.round(100 * modelData.voterCount / messageRoot.pollVotersCount) + "%" : ""
                                color: Theme.secondaryColor
                                font.pixelSize: Theme.fontSizeExtraSmall
                            }
                        }
                        ProgressBar {
                            width: parent.width
                            height: Theme.paddingSmall
                            minimumValue: 0
                            maximumValue: Math.max(1, messageRoot.pollVotersCount)
                            value: modelData.voterCount
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        enabled: !messageRoot.pollClosed
                        onClicked: tg.votePoll(messageRoot.messageIdValue, [index])
                    }
                }
            }

            Label {
                width: parent.width
                text: messageRoot.pollVotersCount + " votos"
                      + (messageRoot.pollClosed ? " · cerrada" : "")
                      + (messageRoot.pollAnonymous ? " · anónima" : "")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }
        }
    }

    Component {
        id: contactComponent
        Row {
            spacing: Theme.paddingMedium
            Image {
                anchors.verticalCenter: parent.verticalCenter
                source: "image://theme/icon-m-contact"
                width: Theme.iconSizeMedium
                height: width
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    text: model.contactName
                    color: Theme.primaryColor
                    font.pixelSize: Theme.fontSizeSmall
                }
                Label {
                    text: model.contactPhone
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
            }
        }
    }

    Component {
        id: callComponent
        Row {
            spacing: Theme.paddingMedium
            Image {
                anchors.verticalCenter: parent.verticalCenter
                source: "image://theme/icon-m-phone"
                width: Theme.iconSizeSmall
                height: width
                opacity: model.callDiscardReason === "missed" ? 1.0 : 0.6
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: (model.callType === "video" ? "Videollamada" : "Llamada") +
                      (model.callDiscardReason === "missed" ? " perdida" :
                       model.callDiscardReason === "declined" ? " rechazada" : "") +
                      (model.callDuration > 0 ? " · " + tg.formatDuration(model.callDuration) : "")
                color: model.callDiscardReason === "missed" ? Theme.errorColor : Theme.primaryColor
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }

    Component {
        id: unsupportedComponent
        Label {
            width: Math.min(implicitWidth, messageRoot.maxBubbleWidth - 2 * Theme.paddingMedium)
            text: "Mensaje no compatible con esta versión"
            wrapMode: Text.Wrap
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeSmall
            font.italic: true
        }
    }

    // ================= actions are handled by ChatPage dialogs =================
}