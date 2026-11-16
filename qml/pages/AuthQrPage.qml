import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "AuthQrPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader { title: "Iniciar sesión con QR" }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "1. Abre Telegram en tu teléfono.\n2. Ve a Ajustes → Dispositivos → Vincular dispositivo.\n3. Escanea el código QR o usa el enlace de abajo."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: tg.authState === "waitOtherDevice" ? tg.authInfo : "Esperando enlace de vinculación…"
                wrapMode: Text.WrapAnywhere
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Copiar enlace"
                enabled: tg.authState === "waitOtherDevice"
                onClicked: {
                    tg.copyToClipboard(tg.authInfo)
                    copiedLabel.visible = true
                }
            }

            Label {
                id: copiedLabel
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Enlace copiado al portapapeles"
                visible: false
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: tg.authState === "waitOtherDevice"
                size: BusyIndicatorSize.Medium
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "La sesión se iniciará automáticamente cuando confirmes la vinculación en tu otro dispositivo."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }
}