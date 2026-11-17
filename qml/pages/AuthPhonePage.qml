import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "AuthPhonePage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader { title: "Sailgram" }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Cliente de Telegram para Sailfish OS.\nIntroduce tu número de teléfono para empezar."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeMedium
            }

            TextField {
                id: phoneField
                width: parent.width
                label: "Número de teléfono"
                placeholderText: "+34 600 000 000"
                inputMethodHints: Qt.ImhDialableCharactersOnly
                text: "+"
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: submit()
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Continuar"
                enabled: phoneField.text.replace(/[^0-9]/g, "").length >= 8
                onClicked: submit()
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Iniciar sesión con código QR"
                onClicked: pageStack.push(Qt.resolvedUrl("AuthQrPage.qml"))
            }

            TextSwitch {
                id: testDcSwitch
                x: Theme.horizontalPageMargin
                text: "Usar servidor de pruebas (test DC)"
                description: "Solo para desarrollo. Requiere reiniciar la app."
                checked: tg.useTestDc
                onCheckedChanged: tg.useTestDc = checked
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: tg.lastError !== ""
                text: tg.lastError.indexOf("API_ID_PUBLISHED_FLOOD") >= 0
                      ? "Telegram ha bloqueado las credenciales API públicas de esta app (API_ID_PUBLISHED_FLOOD). Crea tu propio api_id/api_hash en my.telegram.org y edítalos en «Credenciales API»."
                      : tg.lastError
                wrapMode: Text.Wrap
                color: Theme.errorColor
                font.pixelSize: Theme.fontSizeSmall
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Credenciales API"
                onClicked: pageStack.push(Qt.resolvedUrl("ApiSettingsPage.qml"))
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Si Telegram bloquea el acceso con API_ID_PUBLISHED_FLOOD, regístrate gratis en my.telegram.org → API development tools y usa tus credenciales."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }
        }
    }

    function submit() {
        var phone = phoneField.text.replace(/[\s\-()]/g, "")
        if (phone.length > 0 && phone[0] !== "+")
            phone = "+" + phone
        tg.submitPhone(phone)
    }
}