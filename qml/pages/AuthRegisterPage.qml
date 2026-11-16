import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "AuthRegisterPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader { title: "Crear cuenta" }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Este número no tiene cuenta de Telegram. Introduce tu nombre para registrarte y aceptar los términos de servicio."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
            }

            TextField {
                id: firstNameField
                width: parent.width
                label: "Nombre"
                placeholderText: "Nombre"
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: lastNameField.forceActiveFocus()
            }

            TextField {
                id: lastNameField
                width: parent.width
                label: "Apellido (opcional)"
                placeholderText: "Apellido"
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: submit()
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Registrarse"
                enabled: firstNameField.text.length > 0
                onClicked: submit()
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

    function submit() {
        tg.registerUser(firstNameField.text, lastNameField.text)
    }
}