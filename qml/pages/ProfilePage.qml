import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: profilePage
    objectName: "ProfilePage"
    allowedOrientations: defaultAllowedOrientations

    property real userId: 0
    property var info: ({})
    property var contentTabs: [
        { "key": "media", "label": "Media", "icon": "image://theme/icon-m-image", "filter": "searchMessagesFilterPhotoAndVideo" },
        { "key": "files", "label": "Archivos", "icon": "image://theme/icon-m-document", "filter": "searchMessagesFilterDocument" },
        { "key": "links", "label": "Enlaces", "icon": "image://theme/icon-m-link", "filter": "searchMessagesFilterUrl" },
        { "key": "audio", "label": "Audio", "icon": "image://theme/icon-m-music", "filter": "searchMessagesFilterAudio" },
        { "key": "voice", "label": "Voz", "icon": "image://theme/icon-m-voicemail", "filter": "searchMessagesFilterVoiceNote" }
    ]

    function refresh() {
        info = tg.userInfo(userId)
        tg.openUserProfile(userId)
    }

    Component.onCompleted: refresh()

    Connections {
        target: tg
        onFullInfoReady: {
            if (chatId === userId)
                info = tg.userInfo(userId)
        }
        onMeChanged: info = tg.userInfo(userId)
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: "Perfil" }

            Avatar {
                anchors.horizontalCenter: parent.horizontalCenter
                size: Theme.itemSizeHuge * 1.5
                photoPath: { var r = tg.avatarRevision; return tg.userPhotoPath(userId) }
                initials: tg.chatInitials(info.fullName || "")
                colorIndex: tg.avatarColor(info.fullName || "")
                online: info.status && info.status["@type"] === "userStatusOnline"
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.paddingSmall
                Label {
                    text: info.fullName || ""
                    font.pixelSize: Theme.fontSizeLarge
                    color: Theme.primaryColor
                }
                Label {
                    visible: info.isPremium === true
                    text: "⭐"
                    font.pixelSize: Theme.fontSizeMedium
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: info.statusText || ""
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader { text: "Información" }

            DetailItem {
                label: "Teléfono"
                value: info.phone_number ? "+" + info.phone_number : "Oculto"
                visible: true
            }
            DetailItem {
                label: "Nombre de usuario"
                value: info.username !== "" ? "@" + info.username : "—"
            }
            DetailItem {
                label: "Biografía"
                value: info.bio !== "" ? info.bio : "—"
            }

            SectionHeader { text: "Contenido" }

            Flickable {
                width: parent.width
                height: tabRow.height
                contentWidth: tabRow.width
                clip: true
                Row {
                    id: tabRow
                    Repeater {
                        model: profilePage.contentTabs
                        delegate: Column {
                            width: Theme.itemSizeMedium
                            IconButton {
                                anchors.horizontalCenter: parent.horizontalCenter
                                icon.source: modelData.icon
                                onClicked: pageStack.push(Qt.resolvedUrl("ChatMediaPage.qml"), {
                                    chatId: profilePage.userId,
                                    filter: modelData.filter,
                                    title: modelData.label,
                                    showMembers: false
                                })
                            }
                            Label {
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                text: modelData.label
                                color: Theme.secondaryColor
                                font.pixelSize: Theme.fontSizeExtraSmall
                                truncationMode: TruncationMode.Fade
                            }
                        }
                    }
                }
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Enviar mensaje"
                onClicked: tg.createPrivateChat(userId)
            }

            NavRow {
                // Bots and yourself can't have secret chats.
                visible: userId !== tg.myId && info.isBot !== true
                text: "Chat secreto"
                chevron: true
                onClicked: secretRemorse.execute("Iniciando chat secreto", function() {
                    tg.createSecretChat(userId)
                })
            }

            NavRow {
                text: "Llamada de voz"
                chevron: true
                onClicked: {
                    tg.startCall(userId, false)
                    pageStack.push(Qt.resolvedUrl("CallPage.qml"))
                }
            }
            NavRow {
                text: "Videollamada"
                chevron: true
                onClicked: {
                    tg.startCall(userId, true)
                    pageStack.push(Qt.resolvedUrl("CallPage.qml"))
                }
            }

            NavRow {
                text: "Compartir contacto"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("ForwardPage.qml"), { shareUserId: userId })
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Bloquear usuario"
                onClicked: blockRemorse.execute("Bloqueando usuario", function() {
                    tg.blockUser(userId, true)
                })
            }
            RemorsePopup { id: blockRemorse }
            RemorsePopup { id: secretRemorse }
        }
    }
}