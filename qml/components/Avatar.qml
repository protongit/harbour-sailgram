import QtQuick 2.2
import Sailfish.Silica 1.0
import QtGraphicalEffects 1.0

Item {
    id: avatar

    property string photoPath: ""
    property string initials: "?"
    property int colorIndex: 0
    property real size: Theme.itemSizeMedium
    property bool online: false

    width: size
    height: size

    readonly property var palette: ["#e17076", "#eda86c", "#a695e7", "#7bc862", "#6ec9cb", "#65aadd", "#ee7aae"]

    Rectangle {
        id: fallback
        anchors.fill: parent
        radius: width / 2
        color: avatar.palette[avatar.colorIndex % avatar.palette.length]
        visible: avatarImage.status !== Image.Ready

        Label {
            anchors.centerIn: parent
            text: avatar.initials
            color: "white"
            font.pixelSize: avatar.size * 0.4
            font.bold: true
        }
    }

    Image {
        id: avatarImage
        anchors.fill: parent
        source: avatar.photoPath !== "" ? "file://" + avatar.photoPath : ""
        fillMode: Image.PreserveAspectCrop
        smooth: true
        visible: false
    }

    Rectangle {
        id: circleMask
        anchors.fill: parent
        radius: width / 2
        visible: false
    }

    OpacityMask {
        anchors.fill: parent
        source: avatarImage
        maskSource: circleMask
        visible: avatarImage.status === Image.Ready
    }

    Rectangle {
        id: onlineDot
        visible: avatar.online
        width: avatar.size * 0.28
        height: width
        radius: width / 2
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        color: "#4caf50"
        border.width: Math.max(1, avatar.size * 0.04)
        border.color: Theme.rgba(Theme.highlightBackgroundColor, 1.0)
    }
}