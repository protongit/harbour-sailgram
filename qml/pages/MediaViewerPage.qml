import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    id: viewer
    objectName: "MediaViewerPage"
    allowedOrientations: Orientation.All

    property string photoPath: ""
    property string fallbackPath: ""
    property int fileId: 0
    property string caption: ""

    property real zoom: 1.0
    property real panX: 0
    property real panY: 0
    readonly property real maxZoom: 4.0

    function clampPan() {
        var maxX = Math.max(0, (viewer.width * viewer.zoom - viewer.width) / 2)
        var maxY = Math.max(0, (viewer.height * viewer.zoom - viewer.height) / 2)
        viewer.panX = Math.max(-maxX, Math.min(maxX, viewer.panX))
        viewer.panY = Math.max(-maxY, Math.min(maxY, viewer.panY))
        if (viewer.zoom <= 1.0) {
            viewer.panX = 0
            viewer.panY = 0
        }
    }

    Component.onCompleted: {
        console.log("MediaViewerPage: opening fileId=" + fileId + " path=" + photoPath + " thumb=" + fallbackPath)
        if (fileId > 0 && photoPath === "")
            tg.downloadFile(fileId)
    }

    Connections {
        target: tg
        onFileReady: {
            if (fileId === viewer.fileId) {
                viewer.photoPath = path
                viewer.fallbackPath = ""
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "black"
    }

    Image {
        id: image
        anchors.centerIn: parent
        width: viewer.width
        height: viewer.height
        source: viewer.photoPath !== "" ? "file://" + viewer.photoPath
                : (viewer.fallbackPath !== "" ? "file://" + viewer.fallbackPath : "")
        fillMode: Image.PreserveAspectFit
        smooth: true
        asynchronous: true
        scale: viewer.zoom
        transform: Translate { x: viewer.panX; y: viewer.panY }
        Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutQuad } }
    }

    PinchArea {
        id: pinchArea
        anchors.fill: parent
        property real startZoom: 1.0
        property real startPanX: 0
        property real startPanY: 0

        onPinchStarted: {
            startZoom = viewer.zoom
            startPanX = viewer.panX
            startPanY = viewer.panY
        }
        onPinchUpdated: {
            if (pinch.scale > 0)
                viewer.zoom = Math.max(1.0, Math.min(viewer.maxZoom, startZoom * pinch.scale))
            if (viewer.zoom <= 1.0) {
                viewer.panX = 0
                viewer.panY = 0
            }
        }
        onPinchFinished: viewer.clampPan()

        MouseArea {
            anchors.fill: parent
            property real startX: 0
            property real startY: 0
            property real pressX: 0
            property real pressY: 0

            onPressed: {
                startX = viewer.panX
                startY = viewer.panY
                pressX = mouse.x
                pressY = mouse.y
            }
            onPositionChanged: {
                if (pressed && viewer.zoom > 1.0) {
                    viewer.panX = startX + (mouse.x - pressX)
                    viewer.panY = startY + (mouse.y - pressY)
                    viewer.clampPan()
                }
            }
            onDoubleClicked: {
                if (viewer.zoom > 1.0) {
                    viewer.zoom = 1.0
                    viewer.panX = 0
                    viewer.panY = 0
                } else {
                    viewer.zoom = 2.5
                }
            }
        }
    }

    BusyIndicator {
        anchors.centerIn: parent
        running: (viewer.photoPath === "" && viewer.fallbackPath === "") || image.status === Image.Loading
        size: BusyIndicatorSize.Large
    }

    IconButton {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: Theme.paddingMedium
        icon.source: "image://theme/icon-m-close"
        onClicked: pageStack.pop()
        z: 10
    }

    Label {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.paddingLarge
        x: Theme.horizontalPageMargin
        width: parent.width - 2 * x
        visible: viewer.caption !== ""
        text: viewer.caption
        wrapMode: Text.Wrap
        maximumLineCount: 4
        truncationMode: TruncationMode.Fade
        color: "white"
        style: Text.Outline
        styleColor: Theme.rgba("black", 0.7)
    }

    Label {
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.margins: Theme.paddingLarge
        visible: viewer.zoom > 1.0
        text: Math.round(viewer.zoom * 100) + "% · doble toque para restablecer"
        color: Theme.rgba("white", 0.7)
        font.pixelSize: Theme.fontSizeExtraSmall
    }
}