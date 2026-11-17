import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "DeleteAccountPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: delColumn.height + Theme.paddingLarge

        Column {
            id: delColumn
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: "Eliminar cuenta"
                acceptText: "Eliminar"
                cancelText: "Cancelar"
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Esta acción es irreversible: se borrarán todos tus mensajes, contactos y chats. Si tienes 2FA, introduce tu contraseña."
                wrapMode: Text.Wrap
                color: Theme.errorColor
                font.pixelSize: Theme.fontSizeSmall
            }

            TextField {
                id: reasonField
                width: parent.width
                label: "Motivo (opcional)"
                placeholderText: "¿Por qué te vas?"
            }
            TextField {
                id: passwordField
                width: parent.width
                label: "Contraseña 2FA (si aplica)"
                echoMode: TextInput.Password
            }
        }
    }

    onAccepted: tg.deleteAccount(reasonField.text, passwordField.text)
}