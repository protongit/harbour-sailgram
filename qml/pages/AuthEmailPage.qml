import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "AuthEmailPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader { title: "Correo electrónico" }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Telegram requiere una dirección de correo electrónico para iniciar sesión en este dispositivo."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
            }

            TextField {
                id: emailField
                width: parent.width
                label: "Correo electrónico"
                placeholderText: "tu@correo.com"
                inputMethodHints: Qt.ImhEmailCharactersOnly
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: tg.submitEmail(text)
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Continuar"
                enabled: emailField.text.indexOf("@") > 0
                onClicked: tg.submitEmail(emailField.text)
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