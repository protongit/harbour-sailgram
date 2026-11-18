import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: membersPage
    objectName: "MembersPage"
    allowedOrientations: defaultAllowedOrientations

    property real chatId: 0
    property string title: ""
    property var members: []

    Connections {
        target: tg
        onMembersReady: membersPage.members = membersList
    }

    Component.onCompleted: tg.loadChatMembers(chatId, "")

    SilicaListView {
        anchors.fill: parent
        clip: true
        model: membersPage.members

        header: PageHeader {
            title: membersPage.title !== "" ? "Miembros de " + membersPage.title : "Miembros"
            description: membersPage.members.length + " miembros"
        }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            onClicked: pageStack.push(Qt.resolvedUrl("ProfilePage.qml"), { userId: modelData.userId })

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium

                Avatar {
                    anchors.verticalCenter: parent.verticalCenter
                    size: Theme.itemSizeSmall
                    photoPath: tg.userPhotoPath(modelData.userId)
                    initials: tg.chatInitials(tg.userInfo(modelData.userId).fullName || "")
                    colorIndex: tg.avatarColor(tg.userInfo(modelData.userId).fullName || "")
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.itemSizeSmall - Theme.paddingMedium
                    Label {
                        width: parent.width
                        text: tg.userInfo(modelData.userId).fullName || ""
                        truncationMode: TruncationMode.Fade
                        color: highlighted ? Theme.highlightColor : Theme.primaryColor
                    }
                    Label {
                        width: parent.width
                        text: tg.userInfo(modelData.userId).statusText || ""
                        truncationMode: TruncationMode.Fade
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                }
            }
        }

        ViewPlaceholder {
            enabled: membersPage.members.length === 0
            text: "Sin miembros visibles"
            hintText: "La lista de miembros puede estar oculta por la privacidad del grupo"
        }
        VerticalScrollDecorator {}
    }
}
