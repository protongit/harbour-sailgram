import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "AuthCodePage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader { title: "Código de verificación" }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: codeDescription()
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
            }

            TextField {
                id: codeField
                width: parent.width
                label: "Código"
                placeholderText: "Código de " + tg.authCodeLength + " dígitos"
                inputMethodHints: Qt.ImhDigitsOnly
                maximumLength: 10
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: submit()
                Component.onCompleted: forceActiveFocus()
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Verificar"
                enabled: codeField.text.length >= 5
                onClicked: submit()
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Reenviar código"
                onClicked: tg.resendCode()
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

    function codeDescription() {
        var t = tg.authInfo
        if (t === "authenticationCodeTypeSms")
            return "Hemos enviado un código por SMS a tu teléfono."
        if (t === "authenticationCodeTypeTelegramMessage")
            return "Hemos enviado un código a tu aplicación de Telegram en otro dispositivo."
        if (t === "authenticationCodeTypeCall")
            return "Te llamaremos para dictarte el código."
        if (t === "authenticationCodeTypeFlashCall")
            return "El código son los últimos dígitos del número que te llamará."
        return "Introduce el código que has recibido."
    }

    function submit() {
        tg.submitCode(codeField.text)
    }
}