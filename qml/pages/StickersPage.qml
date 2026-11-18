import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "StickersPage"
    allowedOrientations: defaultAllowedOrientations

    property bool pickMode: false
    property bool showingStickers: false
    property string setTitle: ""
    property string pending: ""
    property var setList: []
    property var stickerList: []

    Connections {
        target: tg
        onStickersReady: {
            if (pending === "recent") {
                stickerList = sets
                setTitle = "Recientes"
                showingStickers = true
            } else if (pending === "stickers") {
                stickerList = sets
                showingStickers = true
            } else {
                setList = sets
                showingStickers = false
            }
            pending = ""
        }
    }

    Component.onCompleted: {
        pending = "sets"
        tg.stickerSets()
    }

    function openSet(setId, title) {
        setTitle = title
        pending = "stickers"
        tg.stickerSet(String(setId))
    }

    function openSets() {
        showingStickers = false
        setTitle = ""
        pending = "sets"
        tg.stickerSets()
    }

    function send(sticker) {
        if (!pickMode)
            return
        if (sticker.remoteId)
            tg.sendSticker("remote:" + sticker.remoteId)
        else if (sticker.path)
            tg.sendSticker(sticker.path)
        pageStack.pop()
    }

    // ---- installed sets ----
    SilicaListView {
        id: setsView
        anchors.fill: parent
        visible: !showingStickers
        clip: true
        model: setList

        header: Column {
            width: parent.width
            PageHeader { title: pickMode ? "Stickers" : "Sets de stickers" }
            NavRow {
                text: "Recientes"
                chevron: true
                onClicked: {
                    pending = "recent"
                    tg.recentStickers()
                }
            }
            SectionHeader { text: "Sets instalados" }
        }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            onClicked: openSet(modelData.id, modelData.title)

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
                    asynchronous: true
                    source: {
                        var r = tg.avatarRevision
                        var p = modelData.thumbId ? tg.downloadPath(modelData.thumbId)
                                                  : (modelData.thumbnail || modelData.path)
                        return p ? "file://" + p : ""
                    }
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.itemSizeSmall - Theme.paddingMedium
                    text: modelData.title + (modelData.size ? " (" + modelData.size + ")" : "")
                    truncationMode: TruncationMode.Fade
                    color: highlighted ? Theme.highlightColor : Theme.primaryColor
                }
            }
        }

        ViewPlaceholder {
            enabled: setList.length === 0
            text: "Sin sets de stickers"
            hintText: "Suscríbete a sets desde Telegram para verlos aquí"
        }
        VerticalScrollDecorator {}
    }

    // ---- stickers of the selected set ----
    SilicaGridView {
        id: stickersView
        anchors.fill: parent
        visible: showingStickers
        clip: true
        cellWidth: width / 4
        cellHeight: cellWidth
        model: stickerList

        header: Column {
            width: stickersView.width
            PageHeader { title: setTitle !== "" ? setTitle : "Stickers" }
            NavRow {
                text: "Sets de stickers"
                chevron: true
                onClicked: openSets()
            }
            SectionHeader { text: pickMode ? "Toca para enviar" : "Stickers" }
        }

        delegate: Item {
            width: stickersView.cellWidth
            height: stickersView.cellHeight

            Image {
                anchors.fill: parent
                anchors.margins: Theme.paddingSmall
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                source: {
                    var r = tg.avatarRevision
                    var p = modelData.thumbId ? tg.downloadPath(modelData.thumbId)
                                              : (modelData.thumbnail || modelData.path)
                    return p ? "file://" + p : ""
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: send(modelData)
            }
        }

        VerticalScrollDecorator {}

        Label {
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.horizontalPageMargin
            horizontalAlignment: Text.AlignHCenter
            visible: stickerList.length === 0
            text: "Sin stickers"
            color: Theme.secondaryColor
            z: 2
        }
    }
}
