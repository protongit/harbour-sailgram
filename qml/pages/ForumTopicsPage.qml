import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: topicsPage
    objectName: "ForumTopicsPage"
    allowedOrientations: defaultAllowedOrientations

    property real chatId: 0
    property var topics: []
    property var iconPaths: ({})

    Connections {
        target: tg
        onForumTopicsReady: topics = topicsList
        onTopicIconReady: {
            var paths = topicsPage.iconPaths
            paths[emojiId] = path
            topicsPage.iconPaths = paths
        }
        onForumTopicCreated: tg.loadForumTopics(topicsPage.chatId)
        onOperationOk: {
            if (op === "topicDeleted" || op === "topicRenamed")
                tg.loadForumTopics(topicsPage.chatId)
        }
    }

    Component.onCompleted: tg.loadForumTopics(chatId)

    SilicaListView {
        anchors.fill: parent
        clip: true
        model: topics
        header: Column {
            width: parent.width
            PageHeader { title: "Temas del foro" }
            NavRow {
                text: "Crear tema"
                chevron: true
                onClicked: createTopicDialog.open()
            }
            SectionHeader { text: "Temas" }
        }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            menu: contextMenu
            onClicked: {
                tg.openTopic(modelData.id)
                pageStack.pop()
            }

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium

                Rectangle {
                    id: topicAvatar
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.itemSizeSmall
                    height: width
                    radius: width / 2
                    color: Qt.rgba(((modelData.iconColor >> 16) & 255) / 255,
                                   ((modelData.iconColor >> 8) & 255) / 255,
                                   (modelData.iconColor & 255) / 255, 1.0)

                    Label {
                        anchors.centerIn: parent
                        visible: topicsPage.iconPaths[modelData.iconEmojiId] === undefined
                        text: {
                            if (modelData.name.length === 0)
                                return "#"
                            var first = modelData.name.charAt(0)
                            // Keep a full surrogate pair so emoji names render.
                            if (modelData.name.length > 1
                                    && modelData.name.charCodeAt(0) >= 0xD800
                                    && modelData.name.charCodeAt(0) <= 0xDBFF)
                                first = modelData.name.substring(0, 2)
                            return first.toUpperCase()
                        }
                        color: "white"
                        font.pixelSize: Theme.fontSizeMedium
                    }

                    Image {
                        anchors.centerIn: parent
                        width: parent.width * 0.72
                        height: width
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        visible: topicsPage.iconPaths[modelData.iconEmojiId] !== undefined
                        source: visible ? "file://" + topicsPage.iconPaths[modelData.iconEmojiId] : ""
                    }

                    Component.onCompleted: {
                        if (modelData.iconEmojiId && modelData.iconEmojiId !== "0")
                            tg.loadTopicIcon(modelData.iconEmojiId)
                    }
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.itemSizeSmall - Theme.paddingMedium
                           - (unreadBadge.visible ? unreadBadge.width + Theme.paddingMedium : 0)
                    Label {
                        width: parent.width
                        text: modelData.name + (modelData.isClosed ? " (cerrado)" : "")
                        truncationMode: TruncationMode.Fade
                        color: highlighted ? Theme.highlightColor : Theme.primaryColor
                    }
                    Label {
                        width: parent.width
                        text: modelData.lastMessageText
                        truncationMode: TruncationMode.Fade
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                }

                Rectangle {
                    id: unreadBadge
                    anchors.verticalCenter: parent.verticalCenter
                    visible: modelData.unreadCount > 0
                    width: Math.max(Theme.fontSizeSmall, badgeLabel.implicitWidth + Theme.paddingMedium)
                    height: Theme.fontSizeSmall + Theme.paddingSmall / 2
                    radius: height / 2
                    color: Theme.highlightColor
                    Label {
                        id: badgeLabel
                        anchors.centerIn: parent
                        text: modelData.unreadCount
                        color: Theme.highlightBackgroundColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                }
            }

            ContextMenu {
                id: contextMenu
                MenuItem {
                    text: modelData.isPinned ? "Desfijar" : "Fijar"
                    onClicked: tg.pinForumTopic(topicsPage.chatId, modelData.id, !modelData.isPinned)
                }
                MenuItem {
                    text: "Renombrar"
                    onClicked: {
                        renameDialog.topicId = modelData.id
                        renameField.text = modelData.name
                        renameDialog.open()
                    }
                }
                MenuItem {
                    text: "Eliminar tema"
                    visible: !modelData.isGeneral
                    onClicked: remorseAction("Eliminando tema", function() {
                        tg.deleteForumTopic(topicsPage.chatId, modelData.id)
                    })
                }
            }
        }

        ViewPlaceholder {
            enabled: topics.length === 0
            text: "Sin temas"
            hintText: "Crea el primer tema del foro"
        }
        VerticalScrollDecorator {}
    }

    Dialog {
        id: createTopicDialog
        allowedOrientations: defaultAllowedOrientations
        SilicaFlickable {
            anchors.fill: parent
            contentHeight: createColumn.height + Theme.paddingLarge
            Column {
                id: createColumn
                width: parent.width
                spacing: Theme.paddingMedium
                DialogHeader { title: "Nuevo tema"; acceptText: "Crear"; cancelText: "Cancelar" }
                TextField {
                    id: createField
                    width: parent.width
                    label: "Nombre del tema"
                    placeholderText: "Nombre"
                }
            }
        }
        canAccept: createField.text.length > 0
        onAccepted: tg.createForumTopic(topicsPage.chatId, createField.text)
    }

    Dialog {
        id: renameDialog
        allowedOrientations: defaultAllowedOrientations
        property int topicId: 0
        SilicaFlickable {
            anchors.fill: parent
            contentHeight: renameColumn.height + Theme.paddingLarge
            Column {
                id: renameColumn
                width: parent.width
                spacing: Theme.paddingMedium
                DialogHeader { title: "Renombrar tema"; acceptText: "Guardar"; cancelText: "Cancelar" }
                TextField {
                    id: renameField
                    width: parent.width
                    label: "Nombre del tema"
                }
            }
        }
        canAccept: renameField.text.length > 0
        onAccepted: tg.renameForumTopic(topicsPage.chatId, topicId, renameField.text)
    }
}