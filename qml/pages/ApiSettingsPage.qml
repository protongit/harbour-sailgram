import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "ApiSettingsPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: apiColumn.height + Theme.paddingLarge

        Column {
            id: apiColumn
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: "Credenciales API"
                acceptText: "Guardar"
                cancelText: "Cancelar"
            }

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
                placeholderText: "2040"
                inputMethodHints: Qt.ImhDigitsOnly
                text: tg.localApiId()
            }
            TextField {
                id: apiHashField
                width: parent.width
                label: "api_hash"
                placeholderText: "b18441a1ff607e10a989891a5462e627"
                text: tg.localApiHash()
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Restaurar valores por defecto"
                onClicked: {
                    apiIdField.text = "2040"
                    apiHashField.text = "b18441a1ff607e10a989891a5462e627"
                }
            }
        }
    }

    onAccepted: {
        tg.setLocalApiCredentials(apiIdField.text, apiHashField.text)
        tg.reloadCredentials()
    }
}