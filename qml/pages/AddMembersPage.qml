import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "AddMembersPage"
    allowedOrientations: defaultAllowedOrientations

    property real chatId: 0
    property var selectedUsers: []

    function toggleUser(userId) {
        var idx = selectedUsers.indexOf(userId)
        if (idx >= 0)
            selectedUsers.splice(idx, 1)
        else
            selectedUsers.push(userId)
        selectedUsers = selectedUsers
    }

    SilicaListView {
        anchors.fill: parent
        model: tg.contacts
        clip: true

        header: Column {
            width: parent.width
            PageHeader { title: "Añadir miembros" }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Añadir (" + selectedUsers.length + ")"
                enabled: selectedUsers.length > 0
                onClicked: {
                    tg.addChatMembers(chatId, selectedUsers)
                    pageStack.pop()
                }
            }
            SectionHeader { text: "Contactos" }
        }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeSmall
            onClicked: toggleUser(model.userId)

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
                    width: parent.width - Theme.itemSizeExtraSmall - Theme.paddingMedium - checkIcon.width
                    text: model.fullName
                    truncationMode: TruncationMode.Fade
                    color: highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Image {
                    id: checkIcon
                    anchors.verticalCenter: parent.verticalCenter
                    visible: selectedUsers.indexOf(model.userId) >= 0
                    source: "image://theme/icon-s-checkmark"
                    width: Theme.iconSizeSmall
                    height: width
                }
            }
        }
        VerticalScrollDecorator {}
    }
}