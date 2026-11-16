import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "SearchPage"
    allowedOrientations: defaultAllowedOrientations

    property string query: ""

    onStatusChanged: {
        if (status === PageStatus.Active && query !== "") {
            searchField.text = query
            tg.search(query)
        }
    }

    SilicaListView {
        id: searchView
        anchors.fill: parent
        clip: true
        model: tg.searchChats

        header: Column {
            width: parent.width
            PageHeader { title: "Buscar" }
            SearchField {
                id: searchField
                width: parent.width
                placeholderText: "Chats, contactos, usuarios…"
                EnterKey.iconSource: "image://theme/icon-m-search"
                EnterKey.onClicked: {
                    tg.search(text)
                    tg.searchPublicChat(text)
                }
            }
            SectionHeader {
                visible: tg.searchUsers.count > 0
                text: "Contactos y usuarios"
            }
            Repeater {
                model: tg.searchUsers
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
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            Label {
                                text: model.fullName
                                color: highlighted ? Theme.highlightColor : Theme.primaryColor
                            }
                            Label {
                                visible: model.username !== ""
                                text: "@" + model.username
                                color: Theme.secondaryColor
                                font.pixelSize: Theme.fontSizeExtraSmall
                            }
                        }
                    }
                }
            }
            SectionHeader {
                visible: searchView.count > 0
                text: "Chats"
            }
        }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            onClicked: pageStack.push(Qt.resolvedUrl("ChatPage.qml"), { chatId: model.chatId })

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium
                Avatar {
                    anchors.verticalCenter: parent.verticalCenter
                    size: Theme.itemSizeSmall
                    photoPath: model.photoPath
                    initials: model.initials
                    colorIndex: model.avatarColor
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.itemSizeSmall - Theme.paddingMedium
                    Label {
                        width: parent.width
                        text: model.title
                        truncationMode: TruncationMode.Fade
                        color: highlighted ? Theme.highlightColor : Theme.primaryColor
                    }
                    Label {
                        width: parent.width
                        text: model.lastMessageText
                        truncationMode: TruncationMode.Fade
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                }
            }
        }

        footer: Column {
            width: parent.width
            visible: tg.searchMessages.count > 0
            SectionHeader { text: "Mensajes" }
            Repeater {
                model: tg.searchMessages
                delegate: ListItem {
                    width: parent.width
                    contentHeight: Theme.itemSizeMedium
                    property var msgInfo: tg.messageInfo(model.messageId)
                    onClicked: {
                        pageStack.push(Qt.resolvedUrl("ChatPage.qml"), { chatId: msgInfo.chat_id })
                    }
                    Column {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        anchors.verticalCenter: parent.verticalCenter
                        Label {
                            width: parent.width
                            text: tg.chatInfo(msgInfo.chat_id).title || ""
                            color: Theme.highlightColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                            truncationMode: TruncationMode.Fade
                        }
                        Label {
                            width: parent.width
                            text: model.text
                            truncationMode: TruncationMode.Fade
                            color: highlighted ? Theme.highlightColor : Theme.primaryColor
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }
            }
        }

        ViewPlaceholder {
            enabled: searchView.count === 0 && tg.searchUsers.count === 0 && tg.searchMessages.count === 0 && searchField.text !== ""
            text: "Sin resultados"
        }
        VerticalScrollDecorator {}
    }
}