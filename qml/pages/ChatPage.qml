import QtQuick 2.2
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import QtMultimedia 5.6
import QtPositioning 5.2
import Sailgram.Audio 1.0
import "../components"

Page {
    id: chatPage
    objectName: "ChatPage"
    allowedOrientations: defaultAllowedOrientations

    property real chatId: 0
    property real editingMessageId: 0
    property bool pickingAttachment: false
    property bool searchMode: false
    property string inlineQueryId: ""
    property var inlineResults: []
    property int livePendingPeriod: 0
    property bool liveActive: false
    property bool unreadJumpPending: true
    property bool unreadJumpRequested: false
    // Read receipts are postponed a moment so the "unread" highlight stays
    // visible right after opening/jumping instead of vanishing instantly.
    property bool readArmed: false
    property real lastMarkedMessageId: 0
    property bool locationPending: false
    property string locationError: ""
    readonly property bool isForum: tg.currentChatIsForum
    readonly property real headerAvatarSize: Math.min(Theme.itemSizeMedium, 72)
    property alias messageList: messageList

    onStatusChanged: {
        if (status === PageStatus.Active && chatId !== 0) {
            chatPage.unreadJumpPending = true
            chatPage.unreadJumpRequested = false
            chatPage.lastMarkedMessageId = 0
            chatPage.readArmed = false
            unreadFallbackTimer.restart()
            tg.openChat(chatId)
            if (composer.text === "" && tg.currentChatDraft !== "")
                composer.text = tg.currentChatDraft
        }
    }

    Component.onDestruction: {
        if (chatId !== 0) {
            chatPage.markVisibleRead()
            tg.saveDraft(composer.text)
            tg.closeChat()
        }
    }

    function replyTo(messageId) {
        editingMessageId = 0
        tg.setReplyTo(messageId)
        composer.forceActiveFocus()
    }

    function startEdit(messageId) {
        var info = tg.messageInfo(messageId)
        var content = info.content || {}
        var text = ""
        if (content["@type"] === "messageText")
            text = (content.text || {}).text || ""
        else if (content.caption)
            text = content.caption.text || ""
        editingMessageId = messageId
        tg.setReplyTo(0)
        composer.text = text
        composer.forceActiveFocus()
    }

    function cancelComposeMode() {
        editingMessageId = 0
        tg.setReplyTo(0)
        composer.text = ""
    }

    function sendCurrent() {
        var text = composer.text.trim()
        if (editingMessageId !== 0) {
            if (text !== "")
                tg.editMessageText(editingMessageId, text)
            editingMessageId = 0
            composer.text = ""
            focusComposerTimer.restart()
            return
        }
        if (text === "")
            return
        tg.sendText(text)
        composer.text = ""
        tg.saveDraft("")
        // Tapping the send button steals focus; give it back to the composer.
        composer.forceActiveFocus()
        focusComposerTimer.restart()
    }

    Timer {
        id: focusComposerTimer
        interval: 100
        onTriggered: composer.forceActiveFocus()
    }

    function forwardMessage(messageId) {
        pageStack.push(Qt.resolvedUrl("ForwardPage.qml"), {
            fromChatId: chatId,
            messageIds: [messageId]
        })
    }

    function openInfo() {
        var t = tg.currentChatType
        if (t === "private") {
            var info = tg.chatInfo(chatId)
            if (info.userId && info.userId !== tg.myId)
                pageStack.push(Qt.resolvedUrl("ProfilePage.qml"), { userId: info.userId })
        } else {
            pageStack.push(Qt.resolvedUrl("ChatInfoPage.qml"), { chatId: chatId })
        }
    }

    // ---- header (inside a SilicaFlickable so the pulley menu works) ----
    SilicaFlickable {
        id: headerFlick
        width: parent.width
        height: topArea.height
        contentHeight: topArea.height
        // The pulley menu is a child of this flickable; it must be stacked
        // above the pinned banner, messages and overlays.
        z: 100
        clip: false

        PullDownMenu {
            id: chatMenu
            // The default Sailfish background is translucent; this menu is
            // inside the header flickable and would otherwise overlap the
            // message list text without dimming it.
            background: Component {
                Rectangle {
                    anchors.fill: parent
                    opacity: chatMenu.active ? 1.0 : 0.0
                    color: Theme.highlightBackgroundColor
                }
            }

            MenuItem {
                text: "Buscar en el chat"
                onClicked: {
                    chatPage.searchMode = true
                    chatSearchField.forceActiveFocus()
                }
            }
            MenuItem {
                text: "Llamada de voz"
                visible: tg.currentChatType === "private"
                onClicked: {
                    var info = tg.chatInfo(chatPage.chatId)
                    if (info.userId) {
                        tg.startCall(info.userId, false)
                        pageStack.push(Qt.resolvedUrl("CallPage.qml"))
                    }
                }
            }
            MenuItem {
                text: "Videollamada"
                visible: tg.currentChatType === "private"
                onClicked: {
                    var info = tg.chatInfo(chatPage.chatId)
                    if (info.userId) {
                        tg.startCall(info.userId, true)
                        pageStack.push(Qt.resolvedUrl("CallPage.qml"))
                    }
                }
            }
            MenuItem {
                text: "Temas del foro"
                visible: chatPage.isForum
                onClicked: pageStack.push(Qt.resolvedUrl("ForumTopicsPage.qml"), { chatId: chatPage.chatId })
            }
            MenuItem {
                text: "Información del chat"
                onClicked: chatPage.openInfo()
            }
            MenuItem {
                text: "Silenciar / activar notificaciones"
                onClicked: tg.toggleMuteChat(chatPage.chatId)
            }
            MenuItem {
                text: (tg.currentChatType === "private" || tg.currentChatType === "secret")
                      ? "Eliminar chat"
                      : (tg.chatInfo(chatPage.chatId).isChannel === true ? "Salir del canal" : "Salir del grupo")
                onClicked: deleteRemorse.execute(
                    (tg.currentChatType === "private" || tg.currentChatType === "secret")
                        ? "Eliminando chat" : "Saliendo del chat",
                    function() { tg.deleteCurrentChat() })
            }
        }

        Column {
            id: topArea
            width: parent.width

            PageHeader {
                id: header
                width: parent.width
                title: tg.currentChatTitle
                description: tg.currentChatStatus
                rightMargin: Theme.horizontalPageMargin
                Avatar {
                    parent: header.extraContent
                    anchors.verticalCenter: parent.verticalCenter
                    size: chatPage.headerAvatarSize
                    photoPath: { var r = tg.avatarRevision; return tg.currentChatPhoto }
                    initials: tg.chatInitials(tg.currentChatTitle)
                    colorIndex: tg.avatarColor(tg.currentChatTitle)
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: chatPage.openInfo()
                }
            }

            SearchField {
                id: chatSearchField
                width: parent.width
                visible: chatPage.searchMode
                placeholderText: "Buscar en este chat"
                EnterKey.iconSource: "image://theme/icon-m-search"
                EnterKey.onClicked: tg.searchInChatFiltered(text, searchFilter.currentFilter)
                onTextChanged: {
                    if (text.length === 0)
                        tg.searchInChat("")
                }
            }

            ComboBox {
                id: searchFilter
                width: parent.width
                visible: chatPage.searchMode
                label: "Filtro"
                property string currentFilter: "searchMessagesFilterEmpty"
                menu: ContextMenu {
                    MenuItem { text: "Todos los mensajes" }
                    MenuItem { text: "Fotos" }
                    MenuItem { text: "Vídeos" }
                    MenuItem { text: "Documentos" }
                    MenuItem { text: "Audio" }
                    MenuItem { text: "Notas de voz" }
                    MenuItem { text: "Enlaces" }
                    MenuItem { text: "Menciones" }
                    MenuItem { text: "Mensajes fijados" }
                }
                onCurrentIndexChanged: {
                    var filters = ["searchMessagesFilterEmpty", "searchMessagesFilterPhoto",
                                   "searchMessagesFilterVideo", "searchMessagesFilterDocument",
                                   "searchMessagesFilterAudio", "searchMessagesFilterVoiceNote",
                                   "searchMessagesFilterUrl", "searchMessagesFilterMention",
                                   "searchMessagesFilterPinned"]
                    currentFilter = filters[currentIndex] || "searchMessagesFilterEmpty"
                    if (chatSearchField.text !== "" || currentIndex > 0)
                        tg.searchInChatFiltered(chatSearchField.text, currentFilter)
                }
            }
        }
    }

    // ---- topic banner (forums) ----
    Rectangle {
        id: topicBanner
        anchors.top: headerFlick.bottom
        width: parent.width
        height: visible ? topicRow.height + 2 * Theme.paddingSmall : 0
        visible: tg.currentTopicId !== 0
        color: Theme.rgba(Theme.highlightColor, 0.18)
        z: 6

        Row {
            id: topicRow
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.paddingMedium
            Label {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - closeTopicBtn.width - Theme.paddingMedium
                text: "Tema: " + tg.currentTopicName
                truncationMode: TruncationMode.Fade
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
            }
            IconButton {
                id: closeTopicBtn
                anchors.verticalCenter: parent.verticalCenter
                icon.source: "image://theme/icon-m-close"
                icon.width: Theme.iconSizeSmall
                icon.height: Theme.iconSizeSmall
                onClicked: tg.closeTopic()
            }
        }
    }

    // ---- pinned message banner ----
    Rectangle {
        id: pinnedBanner
        anchors.top: topicBanner.bottom
        width: parent.width
        height: visible ? pinnedLabel.height + 2 * Theme.paddingSmall : 0
        visible: tg.pinnedMessageId !== 0
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.6)
        z: 6

        Label {
            id: pinnedLabel
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            anchors.verticalCenter: parent.verticalCenter
            text: "📌 " + tg.pinnedMessageText
            wrapMode: Text.Wrap
            maximumLineCount: 2
            truncationMode: TruncationMode.Elide
            color: Theme.primaryColor
            font.pixelSize: Theme.fontSizeSmall
        }
        MouseArea {
            anchors.fill: parent
            onClicked: {
                tg.jumpToMessage(tg.pinnedMessageId)
                pinnedJumpTimer.restart()
            }
        }
    }
    Timer {
        id: pinnedJumpTimer
        interval: 400
        onTriggered: {
            var row = tg.messages.rowOf(tg.pinnedMessageId)
            if (row >= 0)
                messageList.positionViewAtIndex(row, ListView.Center)
        }
    }

    // ---- messages ----
    SilicaListView {
        id: messageList
        anchors.top: pinnedBanner.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: composeArea.top
        model: tg.messages
        clip: true
        verticalLayoutDirection: ListView.BottomToTop
        spacing: Theme.paddingSmall / 2
        currentIndex: -1

        onAtYEndChanged: {
            if (atYEnd && tg.hasMoreHistory && !tg.loadingHistory && count > 0)
                tg.loadOlderMessages()
        }
        onCountChanged: chatPage.tryJumpToUnread()
        onContentYChanged: if (!chatPage.unreadJumpPending) readTimer.restart()
        onAtYBeginningChanged: if (atYBeginning) readTimer.restart()

        delegate: MessageDelegate {
            hostPage: chatPage
            stack: pageStack
        }

        VerticalScrollDecorator {}

        BusyIndicator {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: Theme.paddingMedium
            running: tg.loadingHistory
            size: BusyIndicatorSize.Small
        }
    }

    Rectangle {
        id: locationBanner
        anchors.top: messageList.top
        width: parent.width
        height: visible ? Theme.itemSizeSmall : 0
        visible: chatPage.locationPending || chatPage.locationError !== ""
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.92)
        z: 8
        Label {
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.horizontalPageMargin
            horizontalAlignment: Text.AlignHCenter
            text: chatPage.locationError !== "" ? chatPage.locationError : "Obteniendo ubicación…"
            wrapMode: Text.Wrap
            color: chatPage.locationError !== "" ? Theme.errorColor : Theme.highlightColor
            font.pixelSize: Theme.fontSizeExtraSmall
        }
    }

    // Delegates are measured in viewport coordinates with mapToItem(), which
    // is independent of the BottomToTop layout maths.
    function delegateAtCenter() {
        if (!messageList.contentItem)
            return null
        var mid = messageList.height / 2
        var items = messageList.contentItem.children
        var best = null
        var bestDist = -1
        for (var i = 0; i < items.length; ++i) {
            var it = items[i]
            if (!it || it.height === undefined || it.height <= 0)
                continue
            var p = it.mapToItem(messageList, 0, 0)
            if (p.y <= mid && p.y + it.height >= mid)
                return it
            var d = Math.abs(p.y + it.height / 2 - mid)
            if (bestDist < 0 || d < bestDist) {
                bestDist = d
                best = it
            }
        }
        return best
    }

    function jumpToUnreadRow(row) {
        // If the oldest unread message is the newest one, the natural place is
        // the bottom of the conversation (there is nothing newer to show).
        if (row === 0) {
            messageList.positionViewAtBeginning()
            return
        }
        // Centre the row first so its delegate is created, then move it so its
        // top (where the "Mensajes sin leer" divider sits) is just below the
        // top edge.
        messageList.positionViewAtIndex(row, ListView.Center)
        var item = chatPage.delegateAtCenter()
        if (!item) {
            messageList.positionViewAtIndex(row, ListView.End)
            return
        }
        var p = item.mapToItem(messageList, 0, 0)
        messageList.contentY += p.y - Theme.paddingMedium
    }

    function tryJumpToUnread() {
        if (!chatPage.unreadJumpPending || tg.loadingHistory || tg.historyFilling
                || messageList.count === 0)
            return
        if (tg.firstUnreadMessageId !== 0) {
            var row = tg.messages.rowOf(tg.firstUnreadMessageId)
            if (row >= 0) {
                chatPage.jumpToUnreadRow(row)
                chatPage.unreadJumpPending = false
                chatPage.lastMarkedMessageId = 0
                readArmTimer.restart()
                return
            }
            // Not loaded yet: fetch the history around the first unread.
            if (!chatPage.unreadJumpRequested) {
                chatPage.unreadJumpRequested = true
                tg.jumpToMessage(tg.firstUnreadMessageId)
                retryJumpTimer.restart()
            }
            return
        }
        // No unread id found yet. Do NOT fall back to the newest messages:
        // the chat still reports unread messages and the history may not be
        // loaded. Keep loading until the first unread appears.
        if (tg.currentChatUnread > 0) {
            if (!chatPage.unreadJumpRequested && tg.hasMoreHistory) {
                chatPage.unreadJumpRequested = true
                tg.loadOlderMessages()
                retryJumpTimer.restart()
                return
            }
            if (!tg.hasMoreHistory) {
                // Nothing unread could be located (deleted/service messages):
                // fall back instead of leaving the chat stuck forever.
                messageList.positionViewAtBeginning()
                chatPage.unreadJumpPending = false
                chatPage.lastMarkedMessageId = 0
                readArmTimer.restart()
            }
            return
        }
        messageList.positionViewAtBeginning()
        chatPage.unreadJumpPending = false
        chatPage.lastMarkedMessageId = 0
        readArmTimer.restart()
    }

    // Returns the [first,last] model rows whose delegates are on screen,
    // measured in viewport coordinates (works for the BottomToTop list).
    function visibleRowRange() {
        if (!messageList.contentItem || messageList.height <= 0)
            return [-1, -1]
        var lo = -1
        var hi = -1
        var items = messageList.contentItem.children
        for (var i = 0; i < items.length; ++i) {
            var it = items[i]
            if (!it || it.height === undefined || it.height <= 0)
                continue
            if (it.modelIndex === undefined)
                continue
            var p = it.mapToItem(messageList, 0, 0)
            if (p.y + it.height < 0 || p.y > messageList.height)
                continue
            if (lo < 0 || it.modelIndex < lo)
                lo = it.modelIndex
            if (hi < 0 || it.modelIndex > hi)
                hi = it.modelIndex
        }
        return [lo, hi]
    }

    function markVisibleRead() {
        if (!chatPage.readArmed || !messageList.count || chatPage.unreadJumpPending)
            return
        var range = visibleRowRange()
        var lo = range[0]
        var hi = range[1]
        if (lo < 0)
            return
        var ids = []
        var newestId = 0
        for (var i = lo; i <= hi; ++i) {
            var id = tg.messages.messageIdAt(i)
            if (id <= 0)
                continue
            ids.push(id)
            if (id > newestId)
                newestId = id
        }
        // TDLib force-read marks every message up to the newest visible one.
        if (ids.length === 0 || newestId <= chatPage.lastMarkedMessageId)
            return
        chatPage.lastMarkedMessageId = newestId
        tg.markMessagesRead(ids)
    }

    Timer {
        id: retryJumpTimer
        interval: 600
        onTriggered: {
            chatPage.unreadJumpRequested = false
            chatPage.tryJumpToUnread()
        }
    }

    Timer {
        id: actionRetryTimer
        interval: 150
        repeat: true
        onTriggered: {
            if (!pageStack.busy) {
                stop()
                chatPage.runPendingMessageAction()
            }
        }
    }

    Timer {
        id: readArmTimer
        interval: 1500
        onTriggered: {
            chatPage.readArmed = true
            chatPage.markVisibleRead()
        }
    }
    Timer { id: readTimer; interval: 400; onTriggered: chatPage.markVisibleRead() }
    Timer {
        id: readSweep
        interval: 2500
        repeat: true
        running: chatPage.status === PageStatus.Active
        onTriggered: chatPage.markVisibleRead()
    }
    Timer {
        id: unreadFallbackTimer
        interval: 2500
        onTriggered: {
            if (chatPage.unreadJumpPending && !tg.historyFilling) {
                chatPage.unreadJumpPending = false
                messageList.positionViewAtBeginning()
                readArmTimer.restart()
            }
        }
    }

    // ---- in-chat search results overlay ----
    Rectangle {
        anchors.fill: messageList
        visible: chatPage.searchMode && chatSearchField.text !== ""
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.97)
        z: 8

        SilicaListView {
            anchors.fill: parent
            model: tg.searchMessages
            clip: true
            header: SectionHeader { text: "Resultados" }
            delegate: ListItem {
                width: parent.width
                contentHeight: Theme.itemSizeMedium
                property var msgInfo: tg.messageInfo(model.messageId)
                onClicked: {
                    var mid = model.messageId
                    chatPage.searchMode = false
                    tg.searchInChat("")
                    tg.jumpToMessage(mid)
                    jumpTimer.pendingId = mid
                    jumpTimer.restart()
                }
                Column {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    anchors.verticalCenter: parent.verticalCenter
                    Label {
                        width: parent.width
                        text: model.senderName + " · " + tg.formatDate(model.date)
                        color: Theme.highlightColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                    Label {
                        width: parent.width
                        text: model.text !== "" ? model.text : model.mediaCaption
                        truncationMode: TruncationMode.Fade
                        color: highlighted ? Theme.highlightColor : Theme.primaryColor
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }
            }
            ViewPlaceholder {
                enabled: tg.searchMessages.count === 0
                text: "Sin resultados"
            }
            VerticalScrollDecorator {}
        }
    }

    function jumpToMessage(messageId) {
        if (!messageId)
            return
        tg.jumpToMessage(messageId)
        jumpTimer.pendingId = messageId
        jumpTimer.restart()
    }

    Timer {
        id: jumpTimer
        interval: 400
        property real pendingId: 0
        onTriggered: {
            var row = tg.messages.rowOf(pendingId)
            if (row >= 0)
                messageList.positionViewAtIndex(row, ListView.Center)
        }
    }

    // scroll-to-bottom button
    IconButton {
        anchors.right: parent.right
        anchors.bottom: composeArea.top
        anchors.margins: Theme.paddingMedium
        visible: messageList.contentY > Theme.paddingSmall && messageList.count > 0
        icon.source: "image://theme/icon-m-down"
        onClicked: messageList.positionViewAtBeginning()
        z: 10
    }

    // ---- reply / edit banner + composer ----
    Column {
        id: composeArea
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        spacing: 0

        // ---- inline bot results ----
        Rectangle {
            width: parent.width
            height: visible ? Theme.itemSizeLarge + Theme.paddingSmall : 0
            visible: inlineResults.length > 0
            color: Theme.rgba(Theme.highlightBackgroundColor, 0.9)

            SilicaListView {
                anchors.fill: parent
                anchors.margins: Theme.paddingSmall / 2
                orientation: ListView.Horizontal
                model: inlineResults
                spacing: Theme.paddingSmall
                clip: true

                delegate: BackgroundItem {
                    width: Theme.itemSizeLarge
                    height: parent.height
                    onClicked: {
                        tg.sendInlineResult(inlineQueryId, modelData.id)
                        composer.text = ""
                        inlineResults = []
                    }
                    Column {
                        anchors.centerIn: parent
                        width: parent.width
                        spacing: 2
                        Image {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: Theme.itemSizeSmall
                            height: width
                            fillMode: Image.PreserveAspectCrop
                            source: (modelData.thumbPath || "") !== "" ? "file://" + modelData.thumbPath : ""
                            visible: (modelData.thumbPath || "") !== ""
                        }
                        Label {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.title !== "" ? modelData.title : modelData.type.replace("inlineQueryResult", "")
                            truncationMode: TruncationMode.Fade
                            font.pixelSize: Theme.fontSizeExtraSmall
                            color: Theme.primaryColor
                        }
                    }
                }
            }
        }

        // ---- bot reply keyboard ----
        Flow {
            id: botKeyboardFlow
            visible: tg.botKeyboard.length > 0
            width: parent.width - 2 * Theme.horizontalPageMargin
            x: Theme.horizontalPageMargin
            height: visible ? childrenRect.height + Theme.paddingSmall : 0
            spacing: Theme.paddingSmall / 2

            Repeater {
                model: tg.botKeyboard
                delegate: Row {
                    spacing: Theme.paddingSmall / 2
                    Repeater {
                        model: modelData
                        delegate: Button {
                            text: modelData.text
                            height: Theme.itemSizeSmall
                            onClicked: {
                                if (modelData.type === "keyboardButtonTypeRequestPoll") {
                                    pageStack.push(Qt.resolvedUrl("NewPollPage.qml"))
                                } else if (modelData.type === "keyboardButtonTypeWebApp") {
                                    Qt.openUrlExternally(modelData.url)
                                } else {
                                    tg.pressBotButton(modelData.text, modelData.type, modelData.url)
                                }
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            id: modeBanner
            width: parent.width
            height: visible ? bannerRow.height + 2 * Theme.paddingSmall : 0
            visible: tg.currentChatReplyTo !== 0 || chatPage.editingMessageId !== 0
            color: Theme.rgba(Theme.highlightBackgroundColor, 0.6)

            Row {
                id: bannerRow
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium

                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    source: chatPage.editingMessageId !== 0 ? "image://theme/icon-m-edit" : "image://theme/icon-m-message-reply"
                    width: Theme.iconSizeSmall
                    height: width
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.iconSizeSmall - Theme.paddingMedium * 2 - cancelBanner.width
                    Label {
                        width: parent.width
                        text: chatPage.editingMessageId !== 0 ? "Editando mensaje" : (tg.replyPreview(tg.currentChatReplyTo).senderName || "")
                        color: Theme.highlightColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                        truncationMode: TruncationMode.Fade
                    }
                    Label {
                        width: parent.width
                        text: chatPage.editingMessageId !== 0 ? composer.text : (tg.replyPreview(tg.currentChatReplyTo).text || "")
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                        truncationMode: TruncationMode.Fade
                    }
                }

                IconButton {
                    id: cancelBanner
                    anchors.verticalCenter: parent.verticalCenter
                    icon.source: "image://theme/icon-m-close"
                    icon.width: Theme.iconSizeSmall
                    icon.height: Theme.iconSizeSmall
                    onClicked: chatPage.cancelComposeMode()
                }
            }
        }

        Rectangle {
            width: parent.width
            height: composerRow.height + 2 * Theme.paddingSmall
            color: Theme.rgba(Theme.highlightBackgroundColor, 0.4)

            Row {
                id: composerRow
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingSmall

                IconButton {
                    id: attachButton
                    anchors.verticalCenter: parent.verticalCenter
                    icon.source: "image://theme/icon-m-attach"
                    enabled: tg.currentChatCanSend
                    onClicked: chatPage.openAttachMenu()
                }

                IconButton {
                    id: voiceButton
                    anchors.verticalCenter: parent.verticalCenter
                    icon.source: "image://theme/icon-m-mic"
                    enabled: tg.currentChatCanSend
                    onClicked: voiceDialog.open()
                }

                TextArea {
                    id: composer
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - attachButton.width - voiceButton.width
                           - sendButton.width - 3 * Theme.paddingSmall
                    height: Math.min(implicitHeight, Theme.fontSizeMedium * 7)
                    placeholderText: tg.currentChatCanSend ? "Mensaje" : "No puedes enviar mensajes aquí"
                    enabled: tg.currentChatCanSend
                    font.pixelSize: Theme.fontSizeMedium
                    color: Theme.primaryColor
                    background: null
                    textRightMargin: Theme.paddingSmall
                    textLeftMargin: Theme.paddingSmall
                    onTextChanged: {
                        typingTimer.restart()
                        draftTimer.restart()
                        inlineTimer.restart()
                    }
                }

                IconButton {
                    id: sendButton
                    anchors.verticalCenter: parent.verticalCenter
                    icon.source: chatPage.editingMessageId !== 0 ? "image://theme/icon-m-accept" : "image://theme/icon-m-send"
                    enabled: tg.currentChatCanSend && composer.text.trim() !== ""
                    onClicked: chatPage.sendCurrent()
                    onPressAndHold: sendOptionsDialog.open()
                }
            }
        }
    }

    Timer {
        id: typingTimer
        interval: 3000
        onTriggered: tg.setTyping()
    }
    Timer {
        id: inlineTimer
        interval: 600
        onTriggered: {
            var m = composer.text.match(/^@([A-Za-z0-9_]+)\s+([\s\S]*)$/)
            if (m) {
                tg.searchInlineResults(m[1], m[2])
            } else {
                inlineResults = []
            }
        }
    }
    Timer {
        id: draftTimer
        interval: 2000
        onTriggered: {
            if (chatPage.editingMessageId === 0)
                tg.saveDraft(composer.text)
        }
    }

    // ---- attachment menu (a page, so navigation is reliable) ----
    function openAttachMenu() {
        pageStack.push(Qt.resolvedUrl("AttachMenuPage.qml"), {
            handler: function(key) { chatPage.handleAttachment(key) }
        })
    }

    function handleAttachment(key) {
        switch (key) {
        case "photos":
            pageStack.pop()
            albumTimer.restart()
            break
        case "video": pageStack.replace(videoPickerComponent); break
        case "music": pageStack.replace(musicPickerComponent); break
        case "document": pageStack.replace(documentPickerComponent); break
        case "sticker": pageStack.replace(Qt.resolvedUrl("StickersPage.qml"), { pickMode: true }); break
        case "poll": pageStack.replace(Qt.resolvedUrl("NewPollPage.qml")); break
        case "contact": pageStack.replace(Qt.resolvedUrl("ContactsPage.qml"), { shareMode: true }); break
        case "videonote": pageStack.replace(Qt.resolvedUrl("VideoNotePage.qml")); break

        case "location":
            pageStack.pop()
            locationTimer.restart()
            break
        case "live":
            pageStack.pop()
            liveTimer.restart()
            break
        case "voice":
            pageStack.pop()
            voiceTimer.restart()
            break
        }
    }

    Timer {
        id: albumTimer
        interval: 450
        onTriggered: {
            if (pageStack.busy) {
                albumTimer.restart()
                return
            }
            console.log("albumPicker.open()")
            albumPicker.open()
        }
    }
    Timer {
        id: locationTimer
        interval: 350
        onTriggered: {
            chatPage.locationPending = true
            chatPage.locationError = ""
            locationTimeout.restart()
            positionSource.active = true
            positionSource.update()
        }
    }

    Timer {
        id: locationTimeout
        interval: 20000
        onTriggered: {
            if (chatPage.locationPending) {
                chatPage.locationError = "No se pudo obtener la ubicación. Comprueba que el GPS esté activo y que Sailgram tenga permiso de ubicación."
                chatPage.locationPending = false
                positionSource.active = false
            }
        }
    }
    Timer { id: liveTimer; interval: 350; onTriggered: liveLocationDialog.open() }
    Timer { id: voiceTimer; interval: 350; onTriggered: voiceDialog.open() }

    // ---- voice recording ----
    Dialog {
        id: voiceDialog
        allowedOrientations: defaultAllowedOrientations
        property int seconds: 0
        property bool attempted: false
        property string errorText: ""

        SilicaFlickable {
            anchors.fill: parent
            contentHeight: voiceColumn.height + Theme.paddingLarge

            Column {
                id: voiceColumn
                width: parent.width
                spacing: Theme.paddingLarge

                DialogHeader {
                    title: "Mensaje de voz"
                    acceptText: ""
                }

                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: tg.formatDuration(voiceDialog.seconds)
                    font.pixelSize: Theme.fontSizeHuge
                    color: Theme.highlightColor
                }

                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: recorder.state === VoiceRecorder.RecordingState ? "Detener y enviar" : "Grabar"
                    onClicked: {
                        if (recorder.state === VoiceRecorder.RecordingState) {
                            recorder.stop()
                        } else {
                            voiceDialog.seconds = 0
                            voiceDialog.errorText = ""
                            voiceDialog.attempted = true
                            recorder.record()
                        }
                    }
                }

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    visible: voiceDialog.errorText !== ""
                    text: voiceDialog.errorText
                    wrapMode: Text.Wrap
                    color: Theme.errorColor
                    font.pixelSize: Theme.fontSizeSmall
                }

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    text: "El audio se envía como nota de voz al detener la grabación."
                    wrapMode: Text.Wrap
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeSmall
                }
            }
        }

        onOpened: {
            seconds = 0
            attempted = false
            errorText = ""
        }

        VoiceRecorder {
            id: recorder
            outputLocation: "file://" + tg.dataDir() + "/voice-" + Date.now() + ".ogg"
            onStateChanged: {
                if (state !== VoiceRecorder.StoppedState)
                    return
                if (duration > 0) {
                    var path = outputLocation.toString().replace("file://", "")
                    tg.sendVoice(path, Math.round(duration / 1000), "")
                    voiceDialog.accept()
                } else if (voiceDialog.attempted) {
                    voiceDialog.errorText = errorString !== ""
                            ? errorString
                            : "No se pudo grabar audio. Comprueba el micrófono y los permisos de la app."
                }
            }
        }

        Timer {
            interval: 1000
            running: recorder.state === VoiceRecorder.RecordingState
            repeat: true
            onTriggered: voiceDialog.seconds++
        }
    }

    // ---- album picker ----
    MultiImagePickerDialog {
        id: albumPicker
        // PickerDialog fills selectedContent in its own onDone. Read both the
        // public model and the private _selectedModel (depending on handler
        // order) on a short timer, after the dialog has fully closed.
        onOpened: console.log("albumPicker opened")
        onDone: {
            console.log("albumPicker done result=" + result
                        + " selected=" + (selectedContent ? selectedContent.count : -1)
                        + " private=" + (_selectedModel ? _selectedModel.count : -1))
            if (result === DialogResult.Accepted)
                pickedImagesTimer.restart()
        }
    }

    Timer {
        id: pickedImagesTimer
        interval: 450
        onTriggered: chatPage.sendPickedImages()
    }

    function sendPickedImages() {
        var sc = albumPicker.selectedContent
        var model = (sc && sc.count) ? sc : albumPicker._selectedModel
        console.log("sendPickedImages sources: public=" + (sc ? sc.count : -1)
                    + " private=" + (model ? model.count : -1))
        if (!model || model.count === undefined || model.count === 0)
            return
        var paths = []
        for (var i = 0; i < model.count; ++i) {
            var item = model.get(i)
            var p = item.filePath || (item.url ? item.url.toString().replace("file://", "") : "")
            if (p !== "")
                paths.push(p)
        }
        console.log("sendPickedImages:", paths.length)
        if (paths.length === 1)
            tg.sendPhoto(paths[0], "")
        else if (paths.length > 1)
            tg.sendAlbum(paths, "")
    }

    // ---- file pickers (Sailfish.Pickers pop themselves on selection) ----
    Component {
        id: imagePickerComponent
        ImagePickerPage {
            onSelectedContentChanged: {
                var p = selectedContentProperties
                if (p && p.filePath)
                    tg.sendPhoto(p.filePath, "")
            }
        }
    }
    Component {
        id: videoPickerComponent
        VideoPickerPage {
            onSelectedContentChanged: {
                var p = selectedContentProperties
                if (p && p.filePath)
                    tg.sendVideo(p.filePath, "")
            }
        }
    }
    Component {
        id: musicPickerComponent
        MusicPickerPage {
            onSelectedContentChanged: {
                var p = selectedContentProperties
                if (p && p.filePath)
                    tg.sendAudio(p.filePath, "")
            }
        }
    }
    Component {
        id: documentPickerComponent
        DocumentPickerPage {
            onSelectedContentChanged: {
                var p = selectedContentProperties
                if (p && p.filePath)
                    tg.sendDocument(p.filePath, "")
            }
        }
    }

    // ---- live location duration chooser ----
    Dialog {
        id: liveLocationDialog
        allowedOrientations: defaultAllowedOrientations
        SilicaFlickable {
            anchors.fill: parent
            contentHeight: liveColumn.height + Theme.paddingLarge
            Column {
                id: liveColumn
                width: parent.width
                spacing: Theme.paddingSmall
                DialogHeader { title: "Ubicación en vivo"; acceptText: ""; cancelText: "Cancelar" }
                NavRow {
                    text: "Durante 15 minutos"
                    chevron: false
                    onClicked: { liveLocationDialog.accept(); chatPage.startLiveLocation(900) }
                }
                NavRow {
                    text: "Durante 1 hora"
                    chevron: false
                    onClicked: { liveLocationDialog.accept(); chatPage.startLiveLocation(3600) }
                }
                NavRow {
                    text: "Durante 8 horas"
                    chevron: false
                    onClicked: { liveLocationDialog.accept(); chatPage.startLiveLocation(28800) }
                }
            }
        }
    }

    function startLiveLocation(period) {
        livePendingPeriod = period
        locationPending = true
        locationError = ""
        locationTimeout.restart()
        positionSource.updateInterval = 30000
        positionSource.active = true
        positionSource.update()
    }

    // ---- position ----
    PositionSource {
        id: positionSource
        updateInterval: 5000
        active: false
        onSourceErrorChanged: {
            if (sourceError !== 0) {
                chatPage.locationError = "No se pudo obtener la ubicación (código " + sourceError + ")."
                chatPage.locationPending = false
                locationTimeout.stop()
                positionSource.active = false
            }
        }
        onPositionChanged: {
            if (!position.latitudeValid || !position.longitudeValid)
                return
            var lat = position.coordinate.latitude
            var lon = position.coordinate.longitude
            if (chatPage.livePendingPeriod > 0) {
                tg.sendLiveLocation(lat, lon, chatPage.livePendingPeriod)
                chatPage.livePendingPeriod = 0
                chatPage.liveActive = true
                chatPage.locationPending = false
                chatPage.locationError = ""
                locationTimeout.stop()
            } else if (chatPage.liveActive) {
                tg.updateLiveLocation(lat, lon)
            } else {
                tg.sendLocation(lat, lon)
                positionSource.active = false
                chatPage.locationPending = false
                chatPage.locationError = ""
                locationTimeout.stop()
            }
        }
    }

    Connections {
        target: tg
        onMessageSent: {
            if (chatId === chatPage.chatId)
                messageList.positionViewAtBeginning()
        }
        onMessageReactionsReady: {
            if (messageId === chatPage.actionMessageId) {
                chatPage.messageReactions = reactions
                chatPage.reactionUnavailableReason = reason
                chatPage.reactionsLoading = false
            }
        }
        onCallbackAnswerReceived: {
            if (showAlert) {
                callbackAlertDialog.answerText = answerText
                callbackAlertDialog.open()
            }
        }
        onTranslationReady: {
            translationDialog.translatedText = translatedText
            translationDialog.open()
        }
        onBotLocationRequested: {
            chatPage.locationPending = true
            chatPage.locationError = ""
            locationTimeout.restart()
            positionSource.active = true
            positionSource.update()
        }
        onInlineResultsReady: {
            inlineQueryId = queryId
            inlineResults = results
        }
        onFirstUnreadChanged: chatPage.tryJumpToUnread()
        onLoadingHistoryChanged: if (!tg.loadingHistory) chatPage.tryJumpToUnread()
        onOperationOk: {
            if (op === "liveLocationStopped") {
                chatPage.liveActive = false
                chatPage.livePendingPeriod = 0
                positionSource.active = false
            } else if (op === "chatDeleted") {
                pageStack.pop()
            }
        }
    }

    // ---- send options (long-press send) ----
    Dialog {
        id: sendOptionsDialog
        allowedOrientations: defaultAllowedOrientations
        property int pendingAction: 0

        SilicaFlickable {
            anchors.fill: parent
            contentHeight: sendOptionsColumn.height + Theme.paddingLarge

            Column {
                id: sendOptionsColumn
                width: parent.width
                spacing: Theme.paddingSmall

                DialogHeader {
                    title: "Opciones de envío"
                    acceptText: ""
                }

                NavRow {
                    text: "Enviar silenciosamente"
                    chevron: false
                    onClicked: {
                        sendOptionsDialog.pendingAction = 1
                        sendOptionsDialog.accept()
                    }
                }
                NavRow {
                    text: "Programar envío…"
                    chevron: true
                    onClicked: {
                        sendOptionsDialog.pendingAction = 2
                        sendOptionsDialog.accept()
                    }
                }
            }
        }

        onAccepted: sendOptionsTimer.restart()
    }

    Timer {
        id: sendOptionsTimer
        interval: 250
        onTriggered: {
            if (sendOptionsDialog.pendingAction === 1) {
                tg.sendTextAdvanced(composer.text, true, 0)
                composer.text = ""
                tg.saveDraft("")
            } else if (sendOptionsDialog.pendingAction === 2) {
                scheduleDatePicker.open()
            }
            sendOptionsDialog.pendingAction = 0
        }
    }

    DatePickerDialog {
        id: scheduleDatePicker
        onAccepted: {
            scheduleTimePicker.date = date
            scheduleTimePicker.open()
        }
    }

    TimePickerDialog {
        id: scheduleTimePicker
        property var date: new Date()
        onAccepted: {
            var d = new Date(date.getFullYear(), date.getMonth(), date.getDate(), hour, minute, 0)
            tg.sendTextAdvanced(composer.text, false, Math.floor(d.getTime() / 1000))
            composer.text = ""
            tg.saveDraft("")
        }
    }

    Dialog {
        id: callbackAlertDialog
        allowedOrientations: defaultAllowedOrientations
        property string answerText: ""

        SilicaFlickable {
            anchors.fill: parent
            contentHeight: callbackColumn.height + Theme.paddingLarge
            Column {
                id: callbackColumn
                width: parent.width
                spacing: Theme.paddingMedium
                DialogHeader {
                    title: "Respuesta del bot"
                    acceptText: "Aceptar"
                }
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    text: callbackAlertDialog.answerText
                    wrapMode: Text.Wrap
                    color: Theme.primaryColor
                }
            }
        }
    }

    Dialog {
        id: translationDialog
        allowedOrientations: defaultAllowedOrientations
        property string translatedText: ""

        SilicaFlickable {
            anchors.fill: parent
            contentHeight: translationColumn.height + Theme.paddingLarge
            Column {
                id: translationColumn
                width: parent.width
                spacing: Theme.paddingMedium
                DialogHeader {
                    title: "Traducción"
                    acceptText: "Aceptar"
                }
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    text: translationDialog.translatedText
                    wrapMode: Text.Wrap
                    color: Theme.primaryColor
                }
            }
        }
    }

    // ---- single-instance message action dialogs ----
    property real actionMessageId: 0
    property var actionInfo: actionMessageId !== 0 ? tg.messageInfo(actionMessageId) : ({})
    property bool actionIsOut: actionInfo.is_outgoing === true
    property string actionText: {
        var c = actionInfo.content || {}
        if (c["@type"] === "messageText")
            return (c.text || {}).text || ""
        if (c.caption)
            return c.caption.text || ""
        return ""
    }

    property string pendingMessageAction: ""
    property string pendingReactionEmoji: ""
    property real pendingMessageId: 0
    property real pendingReactionMessageId: 0
    property bool confirmingDelete: false
    property var messageReactions: []
    property string reactionUnavailableReason: ""
    property bool reactionsLoading: false

    function availableReactions() {
        var av = tg.chatInfo(chatPage.chatId).available_reactions || ({})
        var type = av["@type"] || ""
        var list = []
        if (type === "chatAvailableReactionsSome") {
            var reactions = av.reactions || []
            for (var i = 0; i < reactions.length; ++i) {
                var r = reactions[i]
                if (r["@type"] === "reactionTypeEmoji")
                    list.push(r.emoji)
            }
        } else {
            list = ["👍", "❤️", "🔥", "🎉", "😁", "😢", "👏", "🙏", "💯", "🤔"]
        }
        return list
    }

    function messageAction(action, emoji) {
        pendingMessageAction = action
        pendingMessageId = actionMessageId
        pendingReactionEmoji = emoji || ""
        actionsDialog.accept()
    }

    function runPendingMessageAction() {
        if (pageStack.busy) {
            actionRetryTimer.restart()
            return
        }
        var action = pendingMessageAction
        var id = pendingMessageId
        var emoji = pendingReactionEmoji
        pendingMessageAction = ""
        pendingReactionEmoji = ""
        if (action === "reply")
            chatPage.replyTo(id)
        else if (action === "edit")
            chatPage.startEdit(id)
        else if (action === "copy")
            tg.copyToClipboard(actionText)
        else if (action === "translate")
            tg.translateMessage(id, "es")
        else if (action === "link")
            tg.copyMessageLink(id)
        else if (action === "forward")
            chatPage.forwardMessage(id)
        else if (action === "react")
            tg.addReaction(id, emoji)
        else if (action === "reactPicker") {
            chatPage.pendingReactionMessageId = id
            reactionDialog.open()
        }
        else if (action === "pin")
            tg.pinMessage(id, !actionInfo.is_pinned)
        else if (action === "stopLive")
            tg.stopLiveLocation()
        else if (action === "delete")
            deleteDialog.open()
    }

    function openMessageActions(messageId) {
        actionMessageId = messageId
        messageReactions = []
        reactionUnavailableReason = ""
        reactionsLoading = true
        tg.loadMessageReactions(chatId, messageId)
        actionsDialog.open()
    }

    Dialog {
        id: actionsDialog
        allowedOrientations: defaultAllowedOrientations
        onDone: {
            chatPage.confirmingDelete = false
            if (result === DialogResult.Accepted && chatPage.pendingMessageAction !== "")
                chatPage.runPendingMessageAction()
            else
                chatPage.pendingMessageAction = ""
        }

        SilicaFlickable {
            anchors.fill: parent
            contentHeight: actionsColumn.height + Theme.paddingLarge
            Column {
                id: actionsColumn
                width: parent.width
                spacing: Theme.paddingSmall

                DialogHeader {
                    title: "Mensaje"
                    acceptText: ""
                }

                NavRow {
                    text: "Responder"
                    chevron: false
                    onClicked: chatPage.messageAction("reply")
                }
                NavRow {
                    visible: actionIsOut && (actionInfo.content || {})["@type"] === "messageText"
                    text: "Editar"
                    chevron: false
                    onClicked: chatPage.messageAction("edit")
                }
                NavRow {
                    visible: actionText !== ""
                    text: "Copiar texto"
                    chevron: false
                    onClicked: chatPage.messageAction("copy")
                }
                NavRow {
                    visible: actionText !== ""
                    text: "Traducir al español"
                    chevron: false
                    onClicked: chatPage.messageAction("translate")
                }
                NavRow {
                    text: "Copiar enlace del mensaje"
                    chevron: false
                    onClicked: chatPage.messageAction("link")
                }
                NavRow {
                    text: "Reenviar"
                    chevron: true
                    onClicked: chatPage.messageAction("forward")
                }
                SectionHeader {
                    visible: chatPage.messageReactions.length > 0
                             || chatPage.reactionUnavailableReason !== ""
                             || chatPage.reactionsLoading
                    text: "Reaccionar"
                }

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    visible: chatPage.reactionsLoading
                    text: "Cargando reacciones…"
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    visible: chatPage.reactionUnavailableReason !== ""
                    text: chatPage.reactionUnavailableReason === "reactionUnavailabilityReasonGuest"
                          ? "Únete al grupo para poder reaccionar."
                          : chatPage.reactionUnavailableReason === "reactionUnavailabilityReasonAnonymousAdministrator"
                            ? "No puedes reaccionar como administrador anónimo."
                            : chatPage.reactionUnavailableReason === "reactionUnavailabilityReasonRestricted"
                              ? "Estás restringido en este chat."
                              : "Este mensaje no admite reacciones."
                    wrapMode: Text.Wrap
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }

                Flow {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    spacing: Theme.paddingSmall
                    visible: chatPage.messageReactions.length > 0

                    Repeater {
                        model: chatPage.messageReactions
                        delegate: Item {
                            width: Theme.itemSizeSmall
                            height: width
                            Label {
                                anchors.centerIn: parent
                                text: modelData
                                font.pixelSize: Theme.fontSizeLarge
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    tg.addReaction(chatPage.actionMessageId, modelData)
                                    actionsDialog.accept()
                                }
                            }
                        }
                    }
                }
                NavRow {
                    text: actionInfo.is_pinned ? "Desfijar" : "Fijar"
                    chevron: false
                    onClicked: chatPage.messageAction("pin")
                }
                NavRow {
                    visible: actionIsOut && (actionInfo.content || {})["@type"] === "messageLiveLocation"
                    text: "Detener ubicación en vivo"
                    chevron: false
                    onClicked: chatPage.messageAction("stopLive")
                }
                NavRow {
                    text: "Eliminar"
                    chevron: false
                    onClicked: chatPage.confirmingDelete = true
                }

                Column {
                    width: parent.width
                    visible: chatPage.confirmingDelete
                    spacing: Theme.paddingSmall

                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        text: "¿Eliminar este mensaje?"
                        wrapMode: Text.Wrap
                        color: Theme.secondaryColor
                    }
                    TextSwitch {
                        id: inlineRevokeSwitch
                        text: "Eliminar para todos"
                        checked: chatPage.actionIsOut
                        visible: chatPage.actionIsOut
                    }
                    Button {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "Eliminar"
                        onClicked: {
                            tg.deleteMessages([chatPage.actionMessageId], inlineRevokeSwitch.checked)
                            chatPage.confirmingDelete = false
                            actionsDialog.accept()
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: deleteDialog
        allowedOrientations: defaultAllowedOrientations
        SilicaFlickable {
            anchors.fill: parent
            contentHeight: deleteColumn.height + Theme.paddingLarge
            Column {
                id: deleteColumn
                width: parent.width
                spacing: Theme.paddingMedium
                DialogHeader {
                    title: "Eliminar mensaje"
                    acceptText: "Eliminar"
                    cancelText: "Cancelar"
                }
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    text: "¿Eliminar este mensaje?"
                    wrapMode: Text.Wrap
                    color: Theme.secondaryColor
                }
                TextSwitch {
                    id: revokeSwitch
                    text: "Eliminar para todos"
                    checked: chatPage.actionIsOut
                    visible: chatPage.actionIsOut
                }
            }
        }
        onAccepted: tg.deleteMessages([actionMessageId], revokeSwitch.checked)
    }

    Dialog {
        id: reactionDialog
        allowedOrientations: defaultAllowedOrientations

        SilicaFlickable {
            anchors.fill: parent
            contentHeight: reactionColumn.height + Theme.paddingLarge

            Column {
                id: reactionColumn
                width: parent.width
                spacing: Theme.paddingMedium

                DialogHeader {
                    title: "Reaccionar"
                    acceptText: ""
                }

                Flow {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    spacing: Theme.paddingSmall

                    Repeater {
                        model: chatPage.availableReactions()
                        delegate: Item {
                            width: Theme.itemSizeSmall
                            height: width
                            Label {
                                anchors.centerIn: parent
                                text: modelData
                                font.pixelSize: Theme.fontSizeLarge
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    reactionDialog.accept()
                                    tg.addReaction(chatPage.pendingReactionMessageId, modelData)
                                }
                            }
                        }
                    }
                }

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    visible: chatPage.availableReactions().length === 0
                    text: "No hay reacciones disponibles en este chat."
                    wrapMode: Text.Wrap
                    color: Theme.secondaryColor
                }
            }
        }
    }

    RemorsePopup { id: deleteRemorse }
}
