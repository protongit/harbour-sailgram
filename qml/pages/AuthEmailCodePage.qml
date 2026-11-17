import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "AuthEmailCodePage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader { title: "Código de correo" }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Introduce el código enviado a " + (tg.authInfo !== "" ? tg.authInfo : "tu correo electrónico") + "."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
            }

            TextField {
                id: codeField
                width: parent.width
                label: "Código"
                inputMethodHints: Qt.ImhDigitsOnly
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: tg.submitEmailCode(text)
                Component.onCompleted: forceActiveFocus()
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Verificar"
                enabled: codeField.text.length >= 4
                onClicked: tg.submitEmailCode(codeField.text)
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