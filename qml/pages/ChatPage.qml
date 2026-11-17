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
    property alias messageList: messageList

    onStatusChanged: {
        if (status === PageStatus.Active && chatId !== 0) {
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
            title: tg.currentChatTitle
            description: tg.currentChatStatus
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

    IconButton {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: Theme.paddingMedium
        anchors.rightMargin: Theme.horizontalPageMargin
        icon.source: chatPage.searchMode ? "image://theme/icon-m-close" : "image://theme/icon-m-search"
        onClicked: {
            chatPage.searchMode = !chatPage.searchMode
            if (chatPage.searchMode)
                chatSearchField.forceActiveFocus()
            else
                tg.searchInChat("")
        }
        z: 5
    }

    // forum topics button
    IconButton {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: Theme.paddingMedium
        anchors.rightMargin: Theme.horizontalPageMargin + Theme.iconSizeMedium + Theme.paddingSmall
        visible: tg.chatInfo(chatPage.chatId).isForum === true
        icon.source: "image://theme/icon-m-chat"
        onClicked: pageStack.push(Qt.resolvedUrl("ForumTopicsPage.qml"), { chatId: chatPage.chatId })
        z: 5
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
            truncationMode: TruncationMode.Fade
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

        property real chatPageRef: chatPage

        onAtYEndChanged: {
            if (atYEnd && tg.hasMoreHistory && !tg.loadingHistory && count > 0)
                tg.loadOlderMessages()
        }

        delegate: MessageDelegate {
            chatPage: chatPage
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
        visible: !messageList.atYBeginning && messageList.count > 0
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
        DialogHeader { title: "Adjuntar" }

        Column {
            width: parent.width
            spacing: Theme.paddingSmall

            MenuItem {
                text: "Foto"
                onClicked: {
                    attachMenu.accept()
                    pageStack.push(imagePickerComponent)
                }
            }
            MenuItem {
                text: "Álbum (varias fotos)"
                onClicked: {
                    attachMenu.accept()
                    albumPicker.open()
                }
            }
            MenuItem {
                text: "Vídeo"
                onClicked: {
                    attachMenu.accept()
                    pageStack.push(videoPickerComponent)
                }
            }
            MenuItem {
                text: "Música / audio"
                onClicked: {
                    attachMenu.accept()
                    pageStack.push(musicPickerComponent)
                }
            }
            MenuItem {
                text: "Archivo"
                onClicked: {
                    attachMenu.accept()
                    pageStack.push(documentPickerComponent)
                }
            }
            MenuItem {
                text: "Sticker"
                onClicked: {
                    attachMenu.accept()
                    pageStack.push(Qt.resolvedUrl("StickersPage.qml"), { pickMode: true })
                }
            }
            MenuItem {
                text: "Ubicación"
                onClicked: {
                    attachMenu.accept()
                    positionSource.update()
                }
            }
            MenuItem {
                text: "Encuesta"
                onClicked: {
                    attachMenu.accept()
                    pageStack.push(Qt.resolvedUrl("NewPollPage.qml"))
                }
            }
            MenuItem {
                text: "Contacto"
                onClicked: {
                    attachMenu.accept()
                    pageStack.push(Qt.resolvedUrl("ContactsPage.qml"), { shareMode: true })
                }
            }
            MenuItem {
                text: "Mensaje de voz"
                onClicked: {
                    attachMenu.accept()
                    voiceDialog.open()
                }
            }
            MenuItem {
                text: "Vídeomensaje"
                onClicked: {
                    attachMenu.accept()
                    pageStack.push(Qt.resolvedUrl("VideoNotePage.qml"))
                }
            }
        }
    }

    // ---- voice recording ----
    Dialog {
        id: voiceDialog
        allowedOrientations: defaultAllowedOrientations
        DialogHeader { title: "Mensaje de voz" }

        property int seconds: 0

        Column {
            width: parent.width
            spacing: Theme.paddingLarge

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
                        recorder.record()
                    }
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

    // ---- position ----
    PositionSource {
        id: positionSource
        updateInterval: 5000
        active: false
        onPositionChanged: {
            if (position.latitudeValid && position.longitudeValid) {
                tg.sendLocation(position.coordinate.latitude, position.coordinate.longitude)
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
    }

    // ---- send options (long-press send) ----
    Dialog {
        id: sendOptionsDialog
        allowedOrientations: defaultAllowedOrientations
        DialogHeader { title: "Opciones de envío" }
        Column {
            width: parent.width
            MenuItem {
                text: "Enviar silenciosamente"
                onClicked: {
                    sendOptionsDialog.accept()
                    tg.sendTextAdvanced(composer.text, true, 0)
                    composer.text = ""
                    tg.saveDraft("")
                }
            }
            MenuItem {
                text: "Programar envío…"
                onClicked: {
                    sendOptionsDialog.accept()
                    scheduleDatePicker.open()
                }
            }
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
        DialogHeader { title: "Respuesta del bot" }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            text: callbackAlertDialog.answerText
            wrapMode: Text.Wrap
            color: Theme.primaryColor
        }
    }

    Dialog {
        id: translationDialog
        allowedOrientations: defaultAllowedOrientations
        property string translatedText: ""
        DialogHeader { title: "Traducción" }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            text: translationDialog.translatedText
            wrapMode: Text.Wrap
            color: Theme.primaryColor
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
        DialogHeader { title: "Mensaje" }

        Column {
            width: parent.width

            MenuItem {
                text: "Responder"
                onClicked: {
                    actionsDialog.accept()
                    chatPage.replyTo(actionMessageId)
                }
            }
            MenuItem {
                visible: actionIsOut && (actionInfo.content || {})["@type"] === "messageText"
                text: "Editar"
                onClicked: {
                    actionsDialog.accept()
                    chatPage.startEdit(actionMessageId)
                }
            }
            MenuItem {
                visible: actionText !== ""
                text: "Copiar texto"
                onClicked: {
                    actionsDialog.accept()
                    tg.copyToClipboard(actionText)
                }
            }
            MenuItem {
                visible: actionText !== ""
                text: "Traducir al español"
                onClicked: {
                    actionsDialog.accept()
                    tg.translateMessage(actionMessageId, "es")
                }
            }
            MenuItem {
                text: "Copiar enlace del mensaje"
                onClicked: {
                    actionsDialog.accept()
                    tg.copyMessageLink(actionMessageId)
                }
            }
            MenuItem {
                text: "Reenviar"
                onClicked: {
                    actionsDialog.accept()
                    chatPage.forwardMessage(actionMessageId)
                }
            }
            MenuItem {
                text: "Reaccionar 👍"
                onClicked: {
                    actionsDialog.accept()
                    tg.addReaction(actionMessageId, "👍")
                }
            }
            MenuItem {
                text: "Reaccionar ❤️"
                onClicked: {
                    actionsDialog.accept()
                    tg.addReaction(actionMessageId, "❤️")
                }
            }
            MenuItem {
                text: actionInfo.is_pinned ? "Desfijar" : "Fijar"
                onClicked: {
                    actionsDialog.accept()
                    tg.pinMessage(actionMessageId, !actionInfo.is_pinned)
                }
            }
            MenuItem {
                text: "Eliminar"
                onClicked: {
                    actionsDialog.accept()
                    deleteDialog.open()
                }
            }
        }
    }

    Dialog {
        id: deleteDialog
        allowedOrientations: defaultAllowedOrientations
        DialogHeader {
            title: "Eliminar mensaje"
            acceptText: "Eliminar"
        }
        Column {
            width: parent.width
            spacing: Theme.paddingMedium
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
        onAccepted: tg.deleteMessages([actionMessageId], revokeSwitch.checked)
    }
}