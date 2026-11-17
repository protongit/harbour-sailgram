import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "NewChannelPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: channelColumn.height + Theme.paddingLarge

        Column {
            id: channelColumn
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: "Nuevo canal"
                acceptText: "Crear"
                cancelText: "Cancelar"
            }

            TextField {
                id: titleField
                width: parent.width
                label: "Nombre del canal"
                placeholderText: "Nombre del canal"
            }
            TextArea {
                id: descField
                width: parent.width
                label: "Descripción"
                placeholderText: "Descripción (opcional)"
                height: Theme.itemSizeLarge
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Los canales difunden mensajes a audiencias ilimitadas. Puedes crear un grupo de discusión vinculado después."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }

    canAccept: titleField.text.length > 0
    onAccepted: tg.createChannel(titleField.text, descField.text, true)
}