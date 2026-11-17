import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "ChangePhonePage"
    allowedOrientations: defaultAllowedOrientations

    property bool codeSent: false

    Connections {
        target: tg
        onOperationOk: {
            if (op === "phoneNumberCodeSent")
                codeSent = true
            else if (op === "setPhoneNumber")
                pageStack.pop()
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: "Cambiar número" }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: codeSent ? "Introduce el código que has recibido en el nuevo número."
                               : "Número actual: " + tg.myPhone + ". Introduce el nuevo número en formato internacional."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            TextField {
                id: phoneField
                width: parent.width
                visible: !codeSent
                label: "Nuevo número"
                placeholderText: "+34 600 000 000"
                inputMethodHints: Qt.ImhDialableCharactersOnly
            }
            TextField {
                id: codeField
                width: parent.width
                visible: codeSent
                label: "Código"
                inputMethodHints: Qt.ImhDigitsOnly
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: codeSent ? "Confirmar" : "Enviar código"
                enabled: codeSent ? codeField.text.length >= 4 : phoneField.text.length > 5
                onClicked: {
                    if (!codeSent) {
                        var phone = phoneField.text.replace(/[\s\-()]/g, "")
                        if (phone.length > 0 && phone[0] !== "+")
                            phone = "+" + phone
                        tg.setPhoneNumber(phone)
                    } else {
                        tg.checkPhoneChangeCode(codeField.text)
                    }
                }
            }
        }
    }
}