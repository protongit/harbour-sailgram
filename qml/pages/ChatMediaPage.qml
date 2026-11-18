import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: chatMediaPage
    objectName: "ChatMediaPage"
    allowedOrientations: defaultAllowedOrientations

    property real chatId: 0
    property string filter: "searchMessagesFilterPhotoAndVideo"
    property string title: "Media"
    property bool showMembers: false
    property var items: []
    property bool loading: false
    property int pendingFileId: 0
    property string currentTitle: title

    readonly property bool isGrid: filter === "searchMessagesFilterPhotoAndVideo"
                                 || filter === "searchMessagesFilterAnimation"

    property var tabs: {
        var list = []
        if (showMembers)
            list.push({ "key": "members", "label": "Miembros", "icon": "image://theme/icon-m-people", "filter": "" })
        list.push({ "key": "media", "label": "Media", "icon": "image://theme/icon-m-image", "filter": "searchMessagesFilterPhotoAndVideo" })
        list.push({ "key": "files", "label": "Archivos", "icon": "image://theme/icon-m-document", "filter": "searchMessagesFilterDocument" })
        list.push({ "key": "links", "label": "Enlaces", "icon": "image://theme/icon-m-link", "filter": "searchMessagesFilterUrl" })
        list.push({ "key": "audio", "label": "Audio", "icon": "image://theme/icon-m-music", "filter": "searchMessagesFilterAudio" })
        list.push({ "key": "voice", "label": "Voz", "icon": "image://theme/icon-m-voicemail", "filter": "searchMessagesFilterVoiceNote" })
        list.push({ "key": "gif", "label": "GIF", "icon": "image://theme/icon-m-video", "filter": "searchMessagesFilterAnimation" })
        return list
    }

    function load(f, label) {
        filter = f
        currentTitle = label
        items = []
        loading = true
        tg.searchChatMedia(chatId, f)
    }

    Component.onCompleted: load(filter, title)

    Connections {
        target: tg
        onChatMediaReady: {
            if (chatId === chatMediaPage.chatId && filter === chatMediaPage.filter) {
                chatMediaPage.items = items
                chatMediaPage.loading = false
            }
        }
        onFileReady: {
            if (fileId === chatMediaPage.pendingFileId) {
                chatMediaPage.pendingFileId = 0
                Qt.openUrlExternally("file://" + path)
            }
        }
    }

    function thumbSource(item) {
        var r = tg.avatarRevision
        var p = tg.downloadPath(item.thumbId)
        return p ? "file://" + p : ""
    }

    function openItem(item) {
        if (item.kind === "photo") {
            pageStack.push(Qt.resolvedUrl("MediaViewerPage.qml"), {
                fileId: item.fileId,
                photoPath: tg.downloadPath(item.fileId),
                caption: item.title
            })
        } else if (item.kind === "video") {
            pageStack.push(Qt.resolvedUrl("VideoPlayerPage.qml"), {
                fileId: item.fileId,
                videoPath: tg.downloadPath(item.fileId)
            })
        } else if (item.kind === "link") {
            Qt.openUrlExternally(item.url)
        } else if (item.fileId > 0) {
            chatMediaPage.pendingFileId = item.fileId
            tg.downloadFile(item.fileId)
        }
    }

    Column {
        id: topColumn
        width: parent.width
        PageHeader { title: chatMediaPage.currentTitle }
        Flickable {
            width: parent.width
            height: tabRow.height
            contentWidth: tabRow.width
            clip: true
            Row {
                id: tabRow
                Repeater {
                    model: chatMediaPage.tabs
                    delegate: Column {
                        width: Theme.itemSizeMedium
                        IconButton {
                            anchors.horizontalCenter: parent.horizontalCenter
                            highlighted: modelData.filter !== "" && modelData.filter === chatMediaPage.filter
                            icon.source: modelData.icon
                            onClicked: {
                                if (modelData.key === "members") {
                                    pageStack.push(Qt.resolvedUrl("MembersPage.qml"), {
                                        chatId: chatMediaPage.chatId,
                                        title: chatMediaPage.title
                                    })
                                } else {
                                    chatMediaPage.load(modelData.filter, modelData.label)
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
    }

    GridView {
        id: grid
        anchors.top: topColumn.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: chatMediaPage.isGrid
        clip: true
        cellWidth: width / 3
        cellHeight: cellWidth
        model: chatMediaPage.items

        delegate: Item {
            width: grid.cellWidth
            height: grid.cellHeight
            Image {
                anchors.fill: parent
                anchors.margins: 2
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                source: chatMediaPage.thumbSource(modelData)
            }
            Rectangle {
                anchors.fill: parent
                anchors.margins: 2
                visible: !modelData.thumbId
                color: Theme.rgba(Theme.secondaryColor, 0.18)
            }
            MouseArea {
                anchors.fill: parent
                onClicked: chatMediaPage.openItem(modelData)
            }
        }
    }

    SilicaListView {
        id: fileList
        anchors.top: topColumn.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: !chatMediaPage.isGrid
        clip: true
        model: chatMediaPage.items

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            onClicked: chatMediaPage.openItem(modelData)

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium

                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.itemSizeSmall
                    height: width
                    fillMode: Image.PreserveAspectCrop
                    visible: modelData.thumbId
                    source: chatMediaPage.thumbSource(modelData)
                }
                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.itemSizeSmall
                    height: width
                    visible: !modelData.thumbId
                    source: modelData.kind === "link" ? "image://theme/icon-m-link"
                            : modelData.kind === "audio" ? "image://theme/icon-m-music"
                            : modelData.kind === "voice" ? "image://theme/icon-m-voicemail"
                            : "image://theme/icon-m-document"
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.itemSizeSmall - Theme.paddingMedium
                    Label {
                        width: parent.width
                        text: modelData.title
                        truncationMode: TruncationMode.Fade
                        color: highlighted ? Theme.highlightColor : Theme.primaryColor
                    }
                    Label {
                        width: parent.width
                        text: modelData.subtitle
                        truncationMode: TruncationMode.Fade
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                }
            }
        }
    }

    BusyIndicator {
        anchors.centerIn: parent
        running: chatMediaPage.loading
        size: BusyIndicatorSize.Large
    }

    Label {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.horizontalPageMargin
        horizontalAlignment: Text.AlignHCenter
        visible: !chatMediaPage.loading && chatMediaPage.items.length === 0
        text: "Sin contenido"
        color: Theme.secondaryColor
    }
}
