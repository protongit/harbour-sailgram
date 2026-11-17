import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "ChatListPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaListView {
        id: chatListView
        anchors.fill: parent
        model: tg.chatList
        clip: true

        header: Column {
            width: parent.width
            PageHeader {
                title: "Sailgram"
                description: tg.connectionState === "ready" ? "" : "Conectando…"
            }
            SearchField {
                id: searchField
                width: parent.width
                placeholderText: "Buscar chats y contactos"
                EnterKey.iconSource: "image://theme/icon-m-search"
                EnterKey.onClicked: {
                    pageStack.push(Qt.resolvedUrl("SearchPage.qml"), { query: text })
                }
                onTextChanged: {
                    if (text.length === 0)
                        tg.clearSearch()
                }
            }
            Flow {
                id: folderTabs
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: Theme.paddingSmall
                visible: tg.chatFolders.length > 0
                height: visible ? childrenRect.height + Theme.paddingSmall : 0
                property int currentFolder: 0

                Button {
                    text: "Todos"
                    height: Theme.itemSizeExtraSmall
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: {
                        folderTabs.currentFolder = 0
                        tg.setChatFolderFilter(0)
                    }
                    opacity: folderTabs.currentFolder === 0 ? 1.0 : 0.6
                }
                Repeater {
                    model: tg.chatFolders
                    delegate: Button {
                        text: modelData.title
                        height: Theme.itemSizeExtraSmall
                        preferredWidth: Theme.buttonWidthSmall
                        onClicked: {
                            folderTabs.currentFolder = modelData.id
                            tg.setChatFolderFilter(modelData.id)
                        }
                        opacity: folderTabs.currentFolder === modelData.id ? 1.0 : 0.6
                    }
                }
            }
            // stories tray
            SilicaListView {
                id: storyTray
                width: parent.width
                height: tg.storyChats.length > 0 ? Theme.itemSizeLarge + Theme.paddingMedium : 0
                visible: tg.storyChats.length > 0
                orientation: ListView.Horizontal
                model: tg.storyChats
                clip: true
                spacing: Theme.paddingSmall
                leftMargin: Theme.horizontalPageMargin
                rightMargin: Theme.horizontalPageMargin

                delegate: Item {
                    width: Theme.itemSizeMedium
                    height: storyTray.height

                    Column {
                        anchors.centerIn: parent
                        spacing: 2
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: Theme.itemSizeSmall + 6
                            height: width
                            radius: width / 2
                            color: "transparent"
                            border.width: 3
                            border.color: modelData.hasUnread ? Theme.highlightColor : Theme.secondaryColor
                            Avatar {
                                anchors.centerIn: parent
                                size: Theme.itemSizeSmall - 4
                                photoPath: modelData.photoPath
                                initials: modelData.initials
                                colorIndex: modelData.avatarColor
                            }
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: Theme.itemSizeMedium
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.isOwn ? "Tú" : modelData.title
                            truncationMode: TruncationMode.Fade
                            font.pixelSize: Theme.fontSizeExtraSmall
                            color: Theme.secondaryColor
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: pageStack.push(Qt.resolvedUrl("StoryViewerPage.qml"), {
                            chatId: modelData.chatId,
                            chatTitle: modelData.title
                        })
                    }
                }
            }
        }

        PullDownMenu {
            // Items are laid out bottom-up: declare in reverse visual order.
            MenuItem {
                text: "Ajustes"
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
            MenuItem {
                text: "Contactos"
                onClicked: pageStack.push(Qt.resolvedUrl("ContactsPage.qml"))
            }
            MenuItem {
                text: "Historias"
                onClicked: pageStack.push(Qt.resolvedUrl("StoriesPage.qml"))
            }
            MenuItem {
                text: "Nuevo mensaje / grupo"
                onClicked: pageStack.push(Qt.resolvedUrl("NewChatPage.qml"))
            }
            MenuItem {
                text: "Mensajes guardados"
                onClicked: tg.createSavedMessagesChat()
            }
        }

        delegate: ListItem {
            id: chatItem
            width: parent.width
            contentHeight: Theme.itemSizeLarge
            menu: contextMenu

            property bool pinned: model.isPinned
            property int unread: model.unreadCount

            function openChat() {
                pageStack.push(Qt.resolvedUrl("ChatPage.qml"), { chatId: model.chatId })
            }

            onClicked: openChat()

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                height: parent.contentHeight
                spacing: Theme.paddingMedium

                Avatar {
                    anchors.verticalCenter: parent.verticalCenter
                    size: Theme.itemSizeMedium
                    photoPath: model.photoPath
                    initials: model.initials
                    colorIndex: model.avatarColor
                    online: model.isOnline
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.itemSizeMedium - Theme.paddingMedium - metaColumn.width - Theme.paddingMedium
                    spacing: Theme.paddingSmall / 2

                    Row {
                        width: parent.width
                        spacing: Theme.paddingSmall
                        Label {
                            width: Math.min(implicitWidth, parent.width - (verifiedIcon.visible ? verifiedIcon.width + parent.spacing : 0) - (muteIcon.visible ? muteIcon.width + parent.spacing : 0))
                            text: model.title
                            truncationMode: TruncationMode.Fade
                            color: chatItem.highlighted ? Theme.highlightColor : Theme.primaryColor
                            font.pixelSize: Theme.fontSizeMedium
                            font.bold: model.unreadCount > 0
                        }
                        Image {
                            id: verifiedIcon
                            visible: model.isVerified
                            source: "image://theme/icon-s-checkmark"
                            width: Theme.iconSizeSmall
                            height: width
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Image {
                            id: muteIcon
                            visible: model.isMuted
                            source: "image://theme/icon-m-speaker-mute"
                            width: Theme.iconSizeSmall
                            height: width
                            anchors.verticalCenter: parent.verticalCenter
                            opacity: 0.6
                        }
                    }

                    Label {
                        width: parent.width
                        text: model.draftText !== "" ? "Borrador: " + model.draftText : model.lastMessageText
                        truncationMode: TruncationMode.Fade
                        color: model.draftText !== "" ? Theme.errorColor
                             : (chatItem.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor)
                        font.pixelSize: Theme.fontSizeSmall
                        textFormat: Text.PlainText
                    }
                }

                Column {
                    id: metaColumn
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(unreadBadge.width, timeLabel.implicitWidth)
                    spacing: Theme.paddingSmall

                    Label {
                        id: timeLabel
                        anchors.right: parent.right
                        text: tg.formatDate(model.lastMessageDate)
                        color: chatItem.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }

                    Row {
                        anchors.right: parent.right
                        spacing: Theme.paddingSmall

                        Image {
                            visible: model.isPinned && model.unreadCount === 0
                            source: "image://theme/icon-m-pin"
                            width: Theme.iconSizeSmall
                            height: width
                            opacity: 0.6
                        }

                        Rectangle {
                            id: unreadBadge
                            visible: model.unreadCount > 0
                            width: Math.max(Theme.fontSizeSmall, badgeLabel.implicitWidth + Theme.paddingMedium)
                            height: Theme.fontSizeSmall + Theme.paddingSmall / 2
                            radius: height / 2
                            color: model.isMuted ? Theme.secondaryColor : Theme.highlightColor

                            Label {
                                id: badgeLabel
                                anchors.centerIn: parent
                                text: model.unreadCount > 999 ? "999+" : model.unreadCount
                                color: Theme.highlightBackgroundColor
                                font.pixelSize: Theme.fontSizeExtraSmall
                                font.bold: true
                            }
                        }
                    }
                }
            }

            ContextMenu {
                id: contextMenu
                MenuItem {
                    text: model.isPinned ? "Desfijar" : "Fijar"
                    onClicked: tg.togglePinChat(model.chatId)
                }
                MenuItem {
                    text: model.isMuted ? "Activar notificaciones" : "Silenciar"
                    onClicked: tg.toggleMuteChat(model.chatId)
                }
                MenuItem {
                    text: "Marcar como leído"
                    onClicked: {
                        tg.openChat(model.chatId)
                        tg.markAsRead()
                        tg.closeChat()
                    }
                }
                MenuItem {
                    text: "Marcar como no leído"
                    onClicked: tg.toggleMarkedAsUnread(model.chatId)
                }
                MenuItem {
                    text: "Archivar chat"
                    onClicked: tg.archiveChat(model.chatId, true)
                }
            }
        }

        ViewPlaceholder {
            enabled: chatListView.count === 0 && tg.connectionState === "ready"
            text: "Sin chats"
            hintText: "Desliza hacia abajo para crear un nuevo mensaje o grupo"
        }

        VerticalScrollDecorator {}
    }

    BusyIndicator {
        anchors.centerIn: parent
        running: tg.connectionState !== "ready" && chatListView.count === 0
        size: BusyIndicatorSize.Large
    }
}