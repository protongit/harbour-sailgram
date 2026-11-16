import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "MediaViewerPage"
    allowedOrientations: Orientation.All

    property string photoPath: ""
    property string caption: ""

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: parent.height

        Image {
            id: image
            anchors.fill: parent
            source: photoPath !== "" ? "file://" + photoPath : ""
            fillMode: Image.PreserveAspectFit
            smooth: true
            asynchronous: true
        }

        Label {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.paddingLarge
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            visible: caption !== ""
            text: caption
            wrapMode: Text.Wrap
            color: Theme.primaryColor
            style: Text.Outline
            styleColor: Theme.rgba("black", 0.6)
        }

        MouseArea {
            anchors.fill: parent
            onClicked: pageStack.pop()
        }
    }
}