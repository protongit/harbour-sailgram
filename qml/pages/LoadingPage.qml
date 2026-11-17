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

    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.paddingLarge * 5
        width: parent.width - 2 * Theme.horizontalPageMargin
        spacing: Theme.paddingMedium
        visible: slowTimer.triggered && tg.authState !== "ready"

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "No se puede conectar. Comprueba tu conexión a Internet."
            wrapMode: Text.Wrap
            color: Theme.errorColor
            font.pixelSize: Theme.fontSizeSmall
        }
        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "Reintentar"
            onClicked: {
                slowTimer.restart()
                tg.start()
            }
        }
    }

    Timer {
        id: slowTimer
        interval: 20000
        running: true
        property bool triggered: false
        onTriggered: triggered = true
    }
}