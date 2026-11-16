import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "AuthQrPage"
    allowedOrientations: defaultAllowedOrientations

    Component.onCompleted: {
        if (tg.authState === "waitPhoneNumber")
            tg.requestQrLogin()
    }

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
                text: "1. Abre Telegram en tu teléfono.\n2. Ve a Ajustes → Dispositivos → Vincular dispositivo.\n3. Escanea este código QR."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
            }

            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width - 2 * Theme.horizontalPageMargin, Theme.itemSizeHuge * 4)
                height: width
                visible: tg.authState === "waitOtherDevice"
                source: visible ? "image://qr/" + encodeURIComponent(tg.authInfo) : ""
                fillMode: Image.PreserveAspectFit
                smooth: false
                cache: false
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: tg.authState !== "waitOtherDevice"
                size: BusyIndicatorSize.Medium
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: tg.authState === "waitOtherDevice"
                text: tg.authInfo
                wrapMode: Text.WrapAnywhere
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeExtraSmall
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

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "La sesión se iniciará automáticamente cuando confirmes la vinculación en tu otro dispositivo. El código QR caduca y se renueva periódicamente."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: tg.lastError !== ""
                text: tg.lastError
                wrapMode: Text.Wrap
                color: Theme.errorColor
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }
}