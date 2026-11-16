import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "LoadingPage"
    allowedOrientations: defaultAllowedOrientations

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: true
    }
    Label {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.paddingLarge * 2
        text: tg.connectionState === "ready" ? "Conectado" : "Conectando con Telegram…"
        color: Theme.secondaryColor
        font.pixelSize: Theme.fontSizeSmall
    }
}