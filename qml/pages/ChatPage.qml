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
    readonly property bool isForum: tg.chatInfo(chatPage.chatId).isForum === true
    property alias messageList: messageList

    onStatusChanged: {
        if (status === PageStatus.Active && chatId !== 0) {
            chatPage.unreadJumpPending = true
            unreadFallbackTimer.restart()
            tg.openChat(chatId)
            if (composer.text === "" && tg.currentChatDraft !== "")
                composer.text = tg.currentChatDraft
        }
    }

    Component.onDestruction: {
        if (chatId !== 0) {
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
            return
        }
        if (text === "")
            return
        tg.sendText(text)
        composer.text = ""
        tg.saveDraft("")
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

    // ---- header ----
    Column {
        id: topArea
        width: parent.width

        PageHeader {
            id: header
            width: parent.width
            title: tg.currentChatTitle
            description: tg.currentChatStatus
            rightMargin: Theme.horizontalPageMargin
                         + (1 + (tg.currentChatType === "private" ? 1 : 0)
                            + (chatPage.isForum ? 1 : 0)) * (Theme.iconSizeMedium + Theme.paddingSmall)
            Avatar {
                parent: header.extraContent
                anchors.verticalCenter: parent.verticalCenter
                size: Math.min(Theme.itemSizeSmall, 54)
                photoPath: tg.currentChatPhoto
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

    Row {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: Theme.paddingMedium
        anchors.rightMargin: Theme.horizontalPageMargin
        spacing: Theme.paddingSmall
        z: 5

        IconButton {
            icon.source: chatPage.searchMode ? "image://theme/icon-m-close" : "image://theme/icon-m-search"
            onClicked: {
                chatPage.searchMode = !chatPage.searchMode
                if (chatPage.searchMode)
                    chatSearchField.forceActiveFocus()
                else
                    tg.searchInChat("")
            }
        }
        IconButton {
            visible: tg.currentChatType === "private"
            icon.source: "image://theme/icon-m-phone"
            onClicked: {
                var info = tg.chatInfo(chatPage.chatId)
                if (info.userId) {
                    tg.startCall(info.userId, false)
                    pageStack.push(Qt.resolvedUrl("CallPage.qml"))
                }
            }
        }
        IconButton {
            visible: chatPage.isForum
            icon.source: "image://theme/icon-m-chat"
            onClicked: pageStack.push(Qt.resolvedUrl("ForumTopicsPage.qml"), { chatId: chatPage.chatId })
        }
    }

    // ---- topic banner (forums) ----
    Rectangle {
        id: topicBanner
        anchors.top: topArea.bottom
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

        delegate: MessageDelegate {
            hostPage: chatPage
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

    function tryJumpToUnread() {
        if (!chatPage.unreadJumpPending || tg.loadingHistory || messageList.count === 0)
            return
        if (tg.firstUnreadMessageId !== 0) {
            var row = tg.messages.rowOf(tg.firstUnreadMessageId)
            if (row >= 0) {
                messageList.positionViewAtIndex(row, ListView.Center)
                chatPage.unreadJumpPending = false
                readTimer.restart()
                return
            }
            return // wait until the unread message is loaded
        }
        messageList.positionViewAtBeginning()
        chatPage.unreadJumpPending = false
        readTimer.restart()
    }

    function markVisibleRead() {
        if (!messageList.count)
            return
        var top = messageList.indexAt(messageList.width / 2, 1)
        var bottom = messageList.indexAt(messageList.width / 2, messageList.height - 2)
        if (top < 0 && bottom < 0)
            return
        if (top < 0) top = bottom
        if (bottom < 0) bottom = top
        var lo = Math.min(top, bottom)
        var hi = Math.max(top, bottom)
        var ids = []
        for (var i = lo; i <= hi; ++i) {
            var id = tg.messages.messageIdAt(i)
            var info = tg.messageInfo(id)
            if (info && info.is_outgoing !== true)
                ids.push(id)
        }
        if (ids.length > 0)
            tg.markMessagesRead(ids)
    }

    Timer { id: readTimer; interval: 500; onTriggered: chatPage.markVisibleRead() }
    Timer {
        id: readSweep
        interval: 4000
        repeat: true
        running: chatPage.status === PageStatus.Active
        onTriggered: if (messageList.atYBeginning) chatPage.markVisibleRead()
    }
    Timer {
        id: unreadFallbackTimer
        interval: 2500
        onTriggered: {
            if (chatPage.unreadJumpPending) {
                chatPage.unreadJumpPending = false
                messageList.positionViewAtBeginning()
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
                    onClicked: attachMenu.open()
                }

                TextArea {
                    id: composer
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - attachButton.width - sendButton.width - 2 * Theme.paddingSmall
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

    // ---- attachment menu ----
    Dialog {
        id: attachMenu
        allowedOrientations: defaultAllowedOrientations
        property int pendingAction: 0

        SilicaFlickable {
            anchors.fill: parent
            contentHeight: attachColumn.height + Theme.paddingLarge

            Column {
                id: attachColumn
                width: parent.width
                spacing: Theme.paddingSmall

                DialogHeader {
                    title: "Adjuntar"
                    acceptText: ""
                }

                NavRow { text: "Foto"; chevron: true; onClicked: { attachMenu.pendingAction = 1; attachMenu.accept() } }
                NavRow { text: "Álbum (varias fotos)"; chevron: true; onClicked: { attachMenu.pendingAction = 2; attachMenu.accept() } }
                NavRow { text: "Vídeo"; chevron: true; onClicked: { attachMenu.pendingAction = 3; attachMenu.accept() } }
                NavRow { text: "Música / audio"; chevron: true; onClicked: { attachMenu.pendingAction = 4; attachMenu.accept() } }
                NavRow { text: "Archivo"; chevron: true; onClicked: { attachMenu.pendingAction = 5; attachMenu.accept() } }
                NavRow { text: "Sticker"; chevron: true; onClicked: { attachMenu.pendingAction = 6; attachMenu.accept() } }
                NavRow { text: "Ubicación"; chevron: false; onClicked: { attachMenu.pendingAction = 7; attachMenu.accept() } }
                NavRow { text: "Ubicación en vivo"; chevron: false; onClicked: { attachMenu.pendingAction = 12; attachMenu.accept() } }
                NavRow { text: "Encuesta"; chevron: true; onClicked: { attachMenu.pendingAction = 8; attachMenu.accept() } }
                NavRow { text: "Contacto"; chevron: true; onClicked: { attachMenu.pendingAction = 9; attachMenu.accept() } }
                NavRow { text: "Mensaje de voz"; chevron: false; onClicked: { attachMenu.pendingAction = 10; attachMenu.accept() } }
                NavRow { text: "Vídeomensaje"; chevron: true; onClicked: { attachMenu.pendingAction = 11; attachMenu.accept() } }
            }
        }

        onAccepted: attachTimer.restart()
    }

    Timer {
        id: attachTimer
        interval: 250
        onTriggered: {
            switch (attachMenu.pendingAction) {
            case 1: pageStack.push(imagePickerComponent); break
            case 2: albumPicker.open(); break
            case 3: pageStack.push(videoPickerComponent); break
            case 4: pageStack.push(musicPickerComponent); break
            case 5: pageStack.push(documentPickerComponent); break
            case 6: pageStack.push(Qt.resolvedUrl("StickersPage.qml"), { pickMode: true }); break
            case 7: positionSource.update(); break
            case 8: pageStack.push(Qt.resolvedUrl("NewPollPage.qml")); break
            case 9: pageStack.push(Qt.resolvedUrl("ContactsPage.qml"), { shareMode: true }); break
            case 10: voiceTimer.restart(); break
            case 11: pageStack.push(Qt.resolvedUrl("VideoNotePage.qml")); break
            case 12: liveLocationDialog.open(); break
            }
            attachMenu.pendingAction = 0
        }
    }
    Timer {
        id: voiceTimer
        interval: 250
        onTriggered: voiceDialog.open()
    }

    // ---- voice recording ----
    Dialog {
        id: voiceDialog
        allowedOrientations: defaultAllowedOrientations
        property int seconds: 0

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
                        if (recorder.state === VoiceRecorder.RecordingState)
                            recorder.stop()
                        else {
                            voiceDialog.seconds = 0
                            recorder.record()
                        }
                    }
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

        onOpened: seconds = 0

        VoiceRecorder {
            id: recorder
            outputLocation: "file://" + tg.dataDir() + "/voice-" + Date.now() + ".ogg"
            onStateChanged: {
                if (state === VoiceRecorder.StoppedState && duration > 0) {
                    var path = outputLocation.toString().replace("file://", "")
                    tg.sendVoice(path, Math.round(duration / 1000), "")
                    voiceDialog.accept()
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
        onAccepted: {
            var paths = []
            for (var i = 0; i < selectedContent.count; ++i) {
                var item = selectedContent.get(i)
                var p = item.filePath || (item.url ? item.url.toString().replace("file://", "") : "")
                if (p !== "")
                    paths.push(p)
            }
            if (paths.length > 0)
                tg.sendAlbum(paths, "")
        }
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
        positionSource.updateInterval = 30000
        positionSource.active = true
        positionSource.update()
    }

    // ---- position ----
    PositionSource {
        id: positionSource
        updateInterval: 5000
        active: false
        onPositionChanged: {
            if (!position.latitudeValid || !position.longitudeValid)
                return
            var lat = position.coordinate.latitude
            var lon = position.coordinate.longitude
            if (chatPage.livePendingPeriod > 0) {
                tg.sendLiveLocation(lat, lon, chatPage.livePendingPeriod)
                chatPage.livePendingPeriod = 0
                chatPage.liveActive = true
            } else if (chatPage.liveActive) {
                tg.updateLiveLocation(lat, lon)
            } else {
                tg.sendLocation(lat, lon)
                positionSource.active = false
            }
        }
    }

    Connections {
        target: tg
        onMessageSent: {
            if (chatId === chatPage.chatId)
                messageList.positionViewAtBeginning()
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
        onBotLocationRequested: positionSource.update()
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

    function openMessageActions(messageId) {
        actionMessageId = messageId
        actionsDialog.open()
    }

    Dialog {
        id: actionsDialog
        allowedOrientations: defaultAllowedOrientations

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
                    onClicked: {
                        actionsDialog.accept()
                        chatPage.replyTo(actionMessageId)
                    }
                }
                NavRow {
                    visible: actionIsOut && (actionInfo.content || {})["@type"] === "messageText"
                    text: "Editar"
                    chevron: false
                    onClicked: {
                        actionsDialog.accept()
                        chatPage.startEdit(actionMessageId)
                    }
                }
                NavRow {
                    visible: actionText !== ""
                    text: "Copiar texto"
                    chevron: false
                    onClicked: {
                        actionsDialog.accept()
                        tg.copyToClipboard(actionText)
                    }
                }
                NavRow {
                    visible: actionText !== ""
                    text: "Traducir al español"
                    chevron: false
                    onClicked: {
                        actionsDialog.accept()
                        tg.translateMessage(actionMessageId, "es")
                    }
                }
                NavRow {
                    text: "Copiar enlace del mensaje"
                    chevron: false
                    onClicked: {
                        actionsDialog.accept()
                        tg.copyMessageLink(actionMessageId)
                    }
                }
                NavRow {
                    text: "Reenviar"
                    chevron: true
                    onClicked: {
                        actionsDialog.accept()
                        chatPage.forwardMessage(actionMessageId)
                    }
                }
                NavRow {
                    text: "Reaccionar 👍"
                    chevron: false
                    onClicked: {
                        actionsDialog.accept()
                        tg.addReaction(actionMessageId, "👍")
                    }
                }
                NavRow {
                    text: "Reaccionar ❤️"
                    chevron: false
                    onClicked: {
                        actionsDialog.accept()
                        tg.addReaction(actionMessageId, "❤️")
                    }
                }
                NavRow {
                    text: actionInfo.is_pinned ? "Desfijar" : "Fijar"
                    chevron: false
                    onClicked: {
                        actionsDialog.accept()
                        tg.pinMessage(actionMessageId, !actionInfo.is_pinned)
                    }
                }
                NavRow {
                    visible: actionIsOut && (actionInfo.content || {})["@type"] === "messageLiveLocation"
                    text: "Detener ubicación en vivo"
                    chevron: false
                    onClicked: {
                        actionsDialog.accept()
                        tg.stopLiveLocation()
                    }
                }
                NavRow {
                    text: "Eliminar"
                    chevron: false
                    onClicked: {
                        actionsDialog.accept()
                        deleteTimer.restart()
                    }
                }
            }
        }
    }

    Timer {
        id: deleteTimer
        interval: 250
        onTriggered: deleteDialog.open()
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
                    checked: actionIsOut
                    visible: actionIsOut
                }
            }
        }
        onAccepted: tg.deleteMessages([actionMessageId], revokeSwitch.checked)
    }
}
