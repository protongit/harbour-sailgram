import QtQuick 2.2
import Sailfish.Silica 1.0
import Nemo.Notifications 1.0
import "pages"

ApplicationWindow {
    id: app

    initialPage: Component { LoadingPage { } }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations

    property bool _navigating: false
    property real startupChatId: Number(contextStartupChatId)
    property real startupProfileId: Number(contextStartupProfileId)
    property real startupMediaChatId: Number(contextStartupMediaChatId)
    property real pendingOpenChatId: 0

    function navigate() {
        var st = tg.authState
        var current = pageStack.currentPage ? pageStack.currentPage.objectName : ""
        var target = ""
        if (st === "waitPhoneNumber" || st === "closed" || st === "loggingOut")
            target = "pages/AuthPhonePage.qml"
        else if (st === "waitCode")
            target = "pages/AuthCodePage.qml"
        else if (st === "waitEmailAddress")
            target = "pages/AuthEmailPage.qml"
        else if (st === "waitEmailCode")
            target = "pages/AuthEmailCodePage.qml"
        else if (st === "waitPassword")
            target = "pages/AuthPasswordPage.qml"
        else if (st === "waitRegistration")
            target = "pages/AuthRegisterPage.qml"
        else if (st === "waitOtherDevice")
            target = "pages/AuthQrPage.qml"
        else if (st === "ready")
            target = "pages/ChatListPage.qml"
        else
            target = "pages/LoadingPage.qml"

        var targetName = target.substring(target.lastIndexOf("/") + 1, target.lastIndexOf("."))
        if (current !== targetName) {
            pageStack.replace(Qt.resolvedUrl(target))
        }
    }

    Timer { id: startTimer; interval: 0; onTriggered: tg.start() }
    Timer { id: navTimer; interval: 0; onTriggered: app.navigate() }
    Timer {
        id: linkJumpTimer
        interval: 800
        property real pendingChat: 0
        property real pendingMessage: 0
        onTriggered: {
            tg.jumpToMessage(pendingMessage)
            linkJumpPosition.restart()
        }
    }
    Timer {
        id: linkJumpPosition
        interval: 500
        onTriggered: {
            var page = pageStack.currentPage
            if (page && page.objectName === "ChatPage" && page.messageList) {
                var row = tg.messages.rowOf(linkJumpTimer.pendingMessage)
                if (row >= 0)
                    page.messageList.positionViewAtIndex(row, ListView.Center)
            }
        }
    }

    Component.onCompleted: startTimer.start()

    onApplicationActiveChanged: {
        tg.setUiActive(applicationActive)
        if (applicationActive) {
            messengerNotification.close()
            shareCheckTimer.restart()
            openChatTimer.restart()
        }
    }

    function openStartupChat() {
        if (startupChatId === 0 || tg.authState !== "ready")
            return
        var id = startupChatId
        var current = pageStack.currentPage
        if (current && current.objectName === "ChatPage" && current.chatId === id) {
            startupChatId = 0
            return
        }
        if (pageStack.busy)
            return
        pageStack.push(Qt.resolvedUrl("pages/ChatPage.qml"), { chatId: id })
        startupChatId = 0
    }

    function openStartupExtra() {
        if (tg.authState !== "ready" || pageStack.busy)
            return
        if (startupProfileId !== 0) {
            var uid = startupProfileId
            startupProfileId = 0
            pageStack.push(Qt.resolvedUrl("pages/ProfilePage.qml"), { userId: uid })
            return
        }
        if (startupMediaChatId !== 0) {
            var cid = startupMediaChatId
            startupMediaChatId = 0
            pageStack.push(Qt.resolvedUrl("pages/ChatMediaPage.qml"), {
                chatId: cid,
                filter: "searchMessagesFilterPhotoAndVideo",
                title: "Media",
                showMembers: true
            })
        }
    }

    function checkPendingOpenChat() {
        if (tg.authState !== "ready" || pageStack.busy)
            return
        // Do not consume the pending chat while the initial page is still
        // being replaced by navigate(), or the push would be overwritten.
        var cur = pageStack.currentPage
        if (!cur || cur.objectName === "LoadingPage"
                || (cur.objectName && cur.objectName.indexOf("Auth") === 0))
            return
        var id = tg.takePendingOpenChat()
        if (id !== "" && id !== "0")
            app.pendingOpenChatId = Number(id)
        if (app.pendingOpenChatId !== 0 && !pageStack.busy) {
            var pending = app.pendingOpenChatId
            if (cur.objectName === "ChatPage" && cur.chatId === pending) {
                app.pendingOpenChatId = 0
            } else {
                app.pendingOpenChatId = 0
                pageStack.push(Qt.resolvedUrl("pages/ChatPage.qml"), { chatId: pending })
            }
        }
    }

    function checkPendingShare() {
        if (tg.authState !== "ready")
            return
        var s = tg.takePendingShare()
        if (s && s.resources && s.resources.length > 0) {
            pageStack.push(Qt.resolvedUrl("pages/ForwardPage.qml"), { shareContent: s })
        }
    }

    // Notification actions / shares can arrive at any time while the UI is
    // already running, so poll instead of relying on a single shot.
    Timer {
        id: shareCheckTimer
        interval: 2000
        repeat: true
        running: app.applicationActive && tg.authState === "ready"
        onTriggered: app.checkPendingShare()
    }
    Timer {
        id: openChatTimer
        interval: 2000
        repeat: true
        running: app.applicationActive && tg.authState === "ready"
        onTriggered: app.checkPendingOpenChat()
    }
    // Test hook (see --openchat); no applicationActive requirement so it also
    // works when the UI is launched from an SSH session.
    Timer {
        id: startupExtraTimer
        interval: 1000
        repeat: true
        running: (app.startupProfileId !== 0 || app.startupMediaChatId !== 0) && tg.authState === "ready"
        onTriggered: app.openStartupExtra()
    }
    Timer {
        id: startupChatTimer
        interval: 1000
        repeat: true
        running: app.startupChatId !== 0 && tg.authState === "ready"
        onTriggered: app.openStartupChat()
    }

    Connections {
        target: tg
        onAuthStateChanged: {
            navTimer.restart()
            if (tg.authState === "ready") {
                shareCheckTimer.restart()
                openChatTimer.restart()
            }
        }
        onNotificationRequested: {
            messengerNotification.chatId = chatId
            messengerNotification.summary = title
            messengerNotification.body = text
            messengerNotification.previewSummary = title
            messengerNotification.previewBody = text
            messengerNotification.publish()
        }
        onChatCreated: {
            pageStack.push(Qt.resolvedUrl("pages/ChatPage.qml"), { chatId: chatId })
        }
        onChatJoined: {
            pageStack.push(Qt.resolvedUrl("pages/ChatPage.qml"), { chatId: chatId })
        }
        onIncomingCall: {
            pageStack.push(Qt.resolvedUrl("pages/CallPage.qml"))
        }
        onChatOpenedFromLink: {
            pageStack.push(Qt.resolvedUrl("pages/ChatPage.qml"), { chatId: chatId })
            if (messageId !== 0) {
                linkJumpTimer.pendingChat = chatId
                linkJumpTimer.pendingMessage = messageId
                linkJumpTimer.restart()
            }
        }
        onOperationFailed: {
            errorBanner.show(op + ": " + error)
        }
    }

    Notification {
        id: messengerNotification
        category: "x-nemo.messaging.im"
        appIcon: "/usr/share/icons/hicolor/86x86/apps/harbour-sailgram.png"
        appName: "Sailgram"
        urgency: Notification.Normal
        property real chatId: 0
        onClicked: {
            app.requestActivate()
            if (chatId > 0) {
                app.pendingOpenChatId = chatId
                openChatTimer.restart()
                app.checkPendingOpenChat()
            }
        }
    }

    // Simple error banner
    Rectangle {
        id: errorBanner
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width - 2 * Theme.horizontalPageMargin
        height: bannerLabel.height + 2 * Theme.paddingMedium
        radius: Theme.paddingSmall
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.95)
        visible: false
        z: 100
        property string message: ""
        function show(msg) {
            message = msg
            visible = true
            bannerTimer.restart()
        }
        Label {
            id: bannerLabel
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.paddingMedium
            text: errorBanner.message
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            color: Theme.primaryColor
            font.pixelSize: Theme.fontSizeSmall
        }
        Timer { id: bannerTimer; interval: 4000; onTriggered: errorBanner.visible = false }
        MouseArea {
            anchors.fill: parent
            onClicked: errorBanner.visible = false
        }
    }
}