import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "ChatInfoPage"
    allowedOrientations: defaultAllowedOrientations

    property real chatId: 0
    property var info: ({})
    property var contentTabs: [
        { "key": "members", "label": "Miembros", "icon": "image://theme/icon-m-people", "filter": "" },
        { "key": "media", "label": "Media", "icon": "image://theme/icon-m-image", "filter": "searchMessagesFilterPhotoAndVideo" },
        { "key": "files", "label": "Archivos", "icon": "image://theme/icon-m-document", "filter": "searchMessagesFilterDocument" },
        { "key": "audio", "label": "Audio", "icon": "image://theme/icon-m-music", "filter": "searchMessagesFilterAudio" },
        { "key": "links", "label": "Enlaces", "icon": "image://theme/icon-m-link", "filter": "searchMessagesFilterUrl" },
        { "key": "voice", "label": "Voz", "icon": "image://theme/icon-m-voicemail", "filter": "searchMessagesFilterVoiceNote" },
        { "key": "gif", "label": "GIF", "icon": "image://theme/icon-m-video", "filter": "searchMessagesFilterAnimation" }
    ]

    function refresh() {
        info = tg.chatInfo(chatId)
        tg.chatFullInfo(chatId)
    }

    Component.onCompleted: refresh()

    Connections {
        target: tg
        onFullInfoReady: {
            if (chatId === chatInfoPage.chatId)
                info = tg.chatInfo(chatId)
        }
        onLinkCreated: {
            tg.copyToClipboard(link)
            linkLabel.text = "Enlace copiado: " + link
        }
    }

    id: chatInfoPage

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: info.title || "Información" }

            Avatar {
                anchors.horizontalCenter: parent.horizontalCenter
                size: Theme.itemSizeHuge * 1.5
                photoPath: { var r = tg.avatarRevision; return tg.chatPhotoPath(chatInfoPage.chatId) }
                initials: tg.chatInitials(info.title || "")
                colorIndex: tg.avatarColor(info.title || "")
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: info.title || ""
                font.pixelSize: Theme.fontSizeLarge
                color: Theme.primaryColor
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: info.statusText || ""
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader {
                visible: info.description !== undefined && info.description !== ""
                text: "Descripción"
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: info.description !== undefined && info.description !== ""
                text: info.description || ""
                wrapMode: Text.Wrap
                color: Theme.primaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            DetailItem {
                visible: info.username !== undefined && info.username !== ""
                label: "Enlace público"
                value: "t.me/" + (info.username || "")
            }

            MenuItem {
                text: "Crear enlace de invitación"
                onClicked: tg.createInviteLink(chatId)
            }
            Label {
                id: linkLabel
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: text !== ""
                wrapMode: Text.WrapAnywhere
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeExtraSmall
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
                        model: chatInfoPage.contentTabs
                        delegate: Column {
                            width: Theme.itemSizeMedium
                            IconButton {
                                anchors.horizontalCenter: parent.horizontalCenter
                                icon.source: modelData.icon
                                onClicked: {
                                    if (modelData.key === "members") {
                                        pageStack.push(Qt.resolvedUrl("MembersPage.qml"), {
                                            chatId: chatInfoPage.chatId,
                                            title: chatInfoPage.info.title
                                        })
                                    } else {
                                        pageStack.push(Qt.resolvedUrl("ChatMediaPage.qml"), {
                                            chatId: chatInfoPage.chatId,
                                            filter: modelData.filter,
                                            title: modelData.label,
                                            showMembers: true
                                        })
                                    }
                                }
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

            SectionHeader {
                visible: info.videoChatActive === true
                text: "Llamada grupal"
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: info.videoChatActive === true
                text: "Hay una videollamada grupal activa. Unirse requiere tgcalls/WebRTC, no incluido en esta compilación (ver docs/CALLS.md)."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader { text: "Acciones" }
            NavRow {
                text: "Temas del foro"
                visible: info.isForum === true
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("ForumTopicsPage.qml"), { chatId: chatInfoPage.chatId })
            }
            NavRow {
                text: "Administración avanzada"
                visible: tg.currentChatType !== "private"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("GroupAdminPage.qml"), { chatId: chatInfoPage.chatId })
            }
            NavRow {
                text: "Añadir miembros"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("AddMembersPage.qml"), { chatId: chatInfoPage.chatId })
            }
            NavRow {
                text: "Mensajes programados"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("ScheduledMessagesPage.qml"))
            }
            NavRow {
                text: "Silenciar / activar notificaciones"
                chevron: true
                onClicked: tg.toggleMuteChat(chatId)
            }
            NavRow {
                text: "Vaciar historial"
                chevron: false
                onClicked: clearRemorse.execute("Vaciando historial", function() {
                    tg.deleteChatHistory(chatId, false)
                })
            }
            NavRow {
                text: "Abandonar " + (info.isChannel ? "canal" : "grupo")
                chevron: false
                onClicked: leaveRemorse.execute("Abandonando", function() {
                    tg.leaveChat(chatId)
                    pageStack.pop()
                })
            }
            RemorsePopup { id: clearRemorse }
            RemorsePopup { id: leaveRemorse }
        }
    }
}