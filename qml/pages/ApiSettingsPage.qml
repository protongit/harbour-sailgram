import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "ApiSettingsPage"
    allowedOrientations: defaultAllowedOrientations

    DialogHeader {
        title: "Credenciales API"
        acceptText: "Guardar"
    }

    Column {
        width: parent.width
        spacing: Theme.paddingMedium

        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            text: "Usa tus propias credenciales de my.telegram.org (API development tools). El api_id público de los clientes oficiales es bloqueado por Telegram para apps de terceros (API_ID_PUBLISHED_FLOOD). Guardar reinicia la conexión y borra la sesión local no iniciada."
            wrapMode: Text.Wrap
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeSmall
        }

        TextField {
            id: apiIdField
            width: parent.width
            label: "api_id"
            placeholderText: "4"
            inputMethodHints: Qt.ImhDigitsOnly
            text: tg.localApiId()
        }
        TextField {
            id: apiHashField
            width: parent.width
            label: "api_hash"
            placeholderText: "014b35b6184100b085b0d0572f9b5103"
            text: tg.localApiHash()
        }
    }

    onAccepted: {
        tg.setLocalApiCredentials(apiIdField.text, apiHashField.text)
        tg.reloadCredentials()
    }
}