import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "ForwardPage"
    allowedOrientations: defaultAllowedOrientations

    property real fromChatId: 0
    property var messageIds: []
    property var shareContent: null
    property real shareUserId: 0

    readonly property bool sharing: (shareContent !== null && shareContent.resources !== undefined && shareContent.resources.length > 0) || shareUserId !== 0

    Connections {
        target: tg
        onOperationOk: {
            if (op === "shared" || op === "forward")
                pageStack.pop()
        }
    }

    SilicaListView {
        anchors.fill: parent
        model: tg.chatList
        header: PageHeader { title: sharing ? "Compartir a…" : "Reenviar a…" }
        clip: true

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            onClicked: {
                if (shareUserId !== 0) {
                    tg.shareUserContact(shareUserId, model.chatId)
                } else if (sharing) {
                    tg.sendSharedTo(model.chatId, shareContent.resources)
                } else {
                    tg.forwardMessages(fromChatId, messageIds, model.chatId)
                    pageStack.pop()
                }
            }

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium

                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - unreadLabel.width - Theme.paddingMedium
                    text: model.title
                    truncationMode: TruncationMode.Fade
                    color: highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Label {
                    id: unreadLabel
                    anchors.verticalCenter: parent.verticalCenter
                    visible: model.unreadCount > 0
                    text: model.unreadCount
                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeSmall
                }
            }
        }
        VerticalScrollDecorator {}
    }
}