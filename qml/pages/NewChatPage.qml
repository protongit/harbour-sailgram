import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "NewChatPage"
    allowedOrientations: defaultAllowedOrientations

    property var selectedUsers: []

    SilicaListView {
        id: newChatView
        anchors.fill: parent
        model: tg.contacts
        clip: true

        header: Column {
            width: parent.width
            PageHeader { title: "Nuevo mensaje" }

            NavRow {
                text: "Nuevo grupo"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("NewGroupPage.qml"))
            }
            NavRow {
                text: "Nuevo canal"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("NewChannelPage.qml"))
            }
            NavRow {
                text: "Unirse con enlace de invitación"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("JoinLinkPage.qml"))
            }
            SectionHeader { text: "Contactos" }
        }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeSmall
            onClicked: tg.createPrivateChat(model.userId)

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium
                Avatar {
                    anchors.verticalCenter: parent.verticalCenter
                    size: Theme.itemSizeExtraSmall
                    photoPath: model.photoPath
                    initials: model.initials
                    colorIndex: model.avatarColor
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: model.fullName
                    color: highlighted ? Theme.highlightColor : Theme.primaryColor
                }
            }
        }
        VerticalScrollDecorator {}
    }
}