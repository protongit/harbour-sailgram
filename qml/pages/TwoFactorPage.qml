import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "TwoFactorPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: tfColumn.height + Theme.paddingLarge

        Column {
            id: tfColumn
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: "Verificación en dos pasos"
                acceptText: "Guardar"
                cancelText: "Cancelar"
            }

            TextField {
                id: oldPassword
                width: parent.width
                label: "Contraseña actual"
                placeholderText: "Deja vacío si no tienes"
                echoMode: TextInput.Password
            }
            TextField {
                id: newPassword
                width: parent.width
                label: "Nueva contraseña"
                echoMode: TextInput.Password
            }
            TextField {
                id: confirmPassword
                width: parent.width
                label: "Confirmar contraseña"
                echoMode: TextInput.Password
            }
            TextField {
                id: hintField
                width: parent.width
                label: "Pista (opcional)"
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "La contraseña adicional se pedirá al iniciar sesión en un nuevo dispositivo."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }

    canAccept: newPassword.text.length > 0 && newPassword.text === confirmPassword.text
    onAccepted: tg.setPassword(oldPassword.text, newPassword.text, hintField.text)
}