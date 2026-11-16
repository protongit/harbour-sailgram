import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "PrivacyPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: "Privacidad y seguridad" }

            SectionHeader { text: "Verificación en dos pasos" }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Cambiar contraseña 2FA"
                onClicked: pageStack.push(Qt.resolvedUrl("TwoFactorPage.qml"))
            }

            SectionHeader { text: "Sesiones" }
            MenuItem {
                text: "Dispositivos activos"
                onClicked: pageStack.push(Qt.resolvedUrl("SessionsPage.qml"))
            }

            SectionHeader { text: "Chats secretos" }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Los chats secretos están activados en esta cuenta (cifrados de extremo a extremo). Se crean desde el perfil de un contacto en clientes compatibles."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader { text: "Bloqueados" }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Puedes bloquear usuarios desde su perfil. Los usuarios bloqueados no pueden enviarte mensajes ni llamarte."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }
}