import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "ArchivePage"
    allowedOrientations: defaultAllowedOrientations

    Component.onCompleted: tg.loadArchive()

    SilicaListView {
        anchors.fill: parent
        clip: true
        header: PageHeader { title: "Chats archivados" }
        model: tg.archiveList

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            onClicked: pageStack.push(Qt.resolvedUrl("ChatPage.qml"), { chatId: model.chatId })
            menu: ContextMenu {
                MenuItem {
                    text: "Desarchivar chat"
                    onClicked: tg.archiveChat(model.chatId, false)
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

        ViewPlaceholder {
            enabled: tg.archiveList.count === 0
            text: "Sin chats archivados"
        }
        VerticalScrollDecorator {}
    }
}