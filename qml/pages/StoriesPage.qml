import QtQuick 2.2
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

Page {
    objectName: "StoriesPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaListView {
        anchors.fill: parent
        clip: true
        model: tg.storyChats

        header: Column {
            width: parent.width
            PageHeader { title: "Historias" }
            NavRow {
                text: "Publicar una historia"
                chevron: true
                onClicked: pageStack.push(storyPickerComponent)
            }
            SectionHeader {
                visible: tg.storyChats.length > 0
                text: "Historias activas"
            }
        }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            onClicked: pageStack.push(Qt.resolvedUrl("StoryViewerPage.qml"), {
                chatId: modelData.chatId,
                chatTitle: modelData.title
            })

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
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

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.itemSizeSmall - 2 * Theme.paddingMedium
                    Label {
                        width: parent.width
                        text: modelData.title + (modelData.isOwn ? " (tú)" : "")
                        truncationMode: TruncationMode.Fade
                        color: highlighted ? Theme.highlightColor : Theme.primaryColor
                    }
                    Label {
                        text: modelData.storyCount + (modelData.storyCount === 1 ? " historia" : " historias")
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                }
            }
        }

        ViewPlaceholder {
            enabled: tg.storyChats.length === 0
            text: "Sin historias"
            hintText: "Las historias de tus contactos aparecerán aquí"
        }
        VerticalScrollDecorator {}
    }

    Component {
        id: storyPickerComponent
        ImagePickerPage {
            onSelectedContentChanged: {
                var p = selectedContentProperties
                if (p && p.filePath) {
                    pageStack.push(Qt.resolvedUrl("PostStoryPage.qml"), { photoPath: p.filePath })
                }
            }
        }
    }
}