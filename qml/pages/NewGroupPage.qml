import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "NewGroupPage"
    allowedOrientations: defaultAllowedOrientations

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
            PageHeader { title: "Nuevo grupo" }
            TextField {
                id: titleField
                width: parent.width
                label: "Nombre del grupo"
                placeholderText: "Nombre del grupo"
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Crear grupo (" + selectedUsers.length + " miembros)"
                enabled: titleField.text.length > 0 && selectedUsers.length > 0
                onClicked: tg.createGroup(titleField.text, selectedUsers)
            }
            SectionHeader { text: "Selecciona miembros" }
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