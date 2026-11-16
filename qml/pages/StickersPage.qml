import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "StickersPage"
    allowedOrientations: defaultAllowedOrientations

    property bool pickMode: false
    property var stickerList: []
    property string setTitle: ""

    Connections {
        target: tg
        onStickersReady: {
            stickerList = sets
        }
    }

    Component.onCompleted: {
        if (pickMode)
            tg.recentStickers()
        else
            tg.stickerSets()
    }

    SilicaListView {
        anchors.fill: parent
        clip: true
        header: PageHeader { title: pickMode ? "Stickers" : "Sets de stickers" }
        model: stickerList

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            onClicked: {
                if (pickMode) {
                    if (modelData.remoteId)
                        tg.sendSticker("remote:" + modelData.remoteId)
                    pageStack.pop()
                } else {
                    tg.stickerSet(String(modelData.id))
                    setTitle = modelData.title
                    pickMode = true
                }
            }

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium

                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.itemSizeSmall
                    height: width
                    fillMode: Image.PreserveAspectFit
                    source: (modelData.thumbnail || modelData.path) ? "file://" + (modelData.thumbnail || modelData.path) : ""
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.itemSizeSmall - Theme.paddingMedium
                    text: pickMode ? (modelData.emoji || "Sticker") : (modelData.title + " (" + (modelData.size || 0) + ")")
                    truncationMode: TruncationMode.Fade
                    color: highlighted ? Theme.highlightColor : Theme.primaryColor
                }
            }
        }

        ViewPlaceholder {
            enabled: stickerList.length === 0
            text: "Sin stickers"
            hintText: "Envía o recibe stickers en Telegram para verlos aquí"
        }
        VerticalScrollDecorator {}
    }
}