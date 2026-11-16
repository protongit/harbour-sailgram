import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "AuthPasswordPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader { title: "Verificación en dos pasos" }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: tg.authInfo !== "" ? "Tu cuenta está protegida con una contraseña adicional. Pista: " + tg.authInfo
                                         : "Tu cuenta está protegida con una contraseña adicional."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
            }

            TextField {
                id: passwordField
                width: parent.width
                label: "Contraseña"
                placeholderText: "Contraseña"
                echoMode: TextInput.Password
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: submit()
                Component.onCompleted: forceActiveFocus()
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Continuar"
                enabled: passwordField.text.length > 0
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
        tg.submitPassword(passwordField.text)
    }
}