import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "ForwardPage"
    allowedOrientations: defaultAllowedOrientations

    property real fromChatId: 0
    property var messageIds: []

    SilicaListView {
        anchors.fill: parent
        model: tg.chatList
        header: PageHeader { title: "Reenviar a…" }
        clip: true

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            onClicked: {
                tg.forwardMessages(fromChatId, messageIds, model.chatId)
                pageStack.pop()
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