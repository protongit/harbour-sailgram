import QtQuick 2.2
import Sailfish.Silica 1.0
import QtMultimedia 5.6

Page {
    id: viewerPage
    objectName: "StoryViewerPage"
    allowedOrientations: Orientation.All

    property real chatId: 0
    property string chatTitle: ""
    property var stories: []
    property int currentIndex: 0
    property bool loading: true
    property string myReaction: ""

    readonly property var current: stories.length > 0 && currentIndex < stories.length ? stories[currentIndex] : ({})

    Connections {
        target: tg
        onStoriesReady: {
            if (chatId === viewerPage.chatId) {
                stories = storyList
                loading = false
                currentIndex = 0
            }
        }
    }

    Component.onCompleted: tg.loadStories(chatId)

    function next() {
        if (currentIndex < stories.length - 1)
            currentIndex++
        else
            pageStack.pop()
    }
    function prev() {
        if (currentIndex > 0)
            currentIndex--
    }

    Rectangle {
        anchors.fill: parent
        color: "black"

        // content
        Image {
            anchors.fill: parent
            visible: current.contentType === "photo" && (current.filePath || "") !== ""
            source: visible ? "file://" + current.filePath : ""
            fillMode: Image.PreserveAspectFit
            smooth: true
            asynchronous: true
        }

        Video {
            anchors.fill: parent
            visible: current.contentType === "video" && (current.filePath || "") !== ""
            source: visible ? "file://" + current.filePath : ""
            autoPlay: true
            fillMode: VideoOutput.PreserveAspectFit
            onStopped: viewerPage.next()
        }

        BusyIndicator {
            anchors.centerIn: parent
            running: loading || ((current.filePath || "") === "" && stories.length > 0)
            size: BusyIndicatorSize.Large
        }

        // tap zones (below buttons so they stay clickable)
        MouseArea {
            anchors.fill: parent
            onClicked: {
                if (mouse.x < width / 3)
                    viewerPage.prev()
                else
                    viewerPage.next()
            }
        }

        // progress segments
        Row {
            anchors.top: parent.top
            anchors.topMargin: Theme.paddingSmall
            x: Theme.paddingSmall
            width: parent.width - 2 * Theme.paddingSmall
            spacing: 4
            Repeater {
                model: stories.length
                delegate: Rectangle {
                    width: (parent.width - (stories.length - 1) * 4) / stories.length
                    height: 3
                    radius: 1.5
                    color: index <= viewerPage.currentIndex ? "white" : Theme.rgba("white", 0.35)
                }
            }
        }

        // header
        Row {
            anchors.top: parent.top
            anchors.topMargin: Theme.paddingLarge
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            spacing: Theme.paddingMedium
            Label {
                text: viewerPage.chatTitle
                color: "white"
                font.pixelSize: Theme.fontSizeMedium
                font.bold: true
                style: Text.Outline
                styleColor: Theme.rgba("black", 0.5)
            }
            Label {
                text: tg.formatDate(current.date || 0)
                color: Theme.rgba("white", 0.7)
                font.pixelSize: Theme.fontSizeSmall
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        // reactions
        Row {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.paddingLarge * 3
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.paddingLarge
            Repeater {
                model: ["👍", "❤️", "🔥", "😂"]
                delegate: BackgroundItem {
                    width: Theme.itemSizeSmall
                    height: Theme.itemSizeSmall
                    property bool chosen: viewerPage.myReaction === modelData
                                            || (viewerPage.current.chosenReaction || "") === modelData
                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width - Theme.paddingSmall
                        height: width
                        radius: width / 2
                        color: chosen ? Theme.rgba(Theme.highlightColor, 0.35) : Theme.rgba("black", 0.25)
                    }
                    Label {
                        anchors.centerIn: parent
                        text: modelData
                        font.pixelSize: Theme.fontSizeLarge
                    }
                    onClicked: {
                        viewerPage.myReaction = modelData
                        tg.reactToStory(viewerPage.chatId, viewerPage.current.id, modelData)
                    }
                }
            }
        }

        Label {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.paddingLarge * 2
            anchors.right: parent.right
            anchors.rightMargin: Theme.horizontalPageMargin
            visible: (viewerPage.current.reactionCount || 0) > 0
            text: "❤ " + (viewerPage.current.reactionCount || 0)
            color: "white"
            style: Text.Outline
            styleColor: Theme.rgba("black", 0.6)
            font.pixelSize: Theme.fontSizeSmall
        }

        // caption
        Label {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.paddingLarge * 2
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            visible: (current.caption || "") !== ""
            text: current.caption || ""
            wrapMode: Text.Wrap
            color: "white"
            style: Text.Outline
            styleColor: Theme.rgba("black", 0.6)
        }

        // delete own story
        IconButton {
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.margins: Theme.paddingMedium
            visible: current.canBeDeleted === true
            icon.source: "image://theme/icon-m-delete"
            onClicked: deleteRemorse.execute("Eliminando historia", function() {
                tg.deleteStory(viewerPage.chatId, current.id)
                if (stories.length <= 1)
                    pageStack.pop()
                else {
                    stories.splice(currentIndex, 1)
                    stories = stories
                    if (currentIndex >= stories.length)
                        currentIndex = stories.length - 1
                }
            })
        }
        RemorsePopup { id: deleteRemorse }
    }

    // auto-advance photos after 6s
    Timer {
        interval: 6000
        running: !loading && current.contentType === "photo" && stories.length > 0
        onTriggered: viewerPage.next()
    }
}