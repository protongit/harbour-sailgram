import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "ScheduledMessagesPage"
    allowedOrientations: defaultAllowedOrientations

    Component.onCompleted: tg.loadScheduledMessages()

    SilicaListView {
        anchors.fill: parent
        clip: true
        model: tg.scheduledMessages
        header: PageHeader { title: "Mensajes programados" }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            property var info: tg.messageInfo(model.messageId)
            property real sendDate: (info.scheduling_state || {}).send_date || 0

            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    text: "🕓 " + new Date(sendDate * 1000).toLocaleString(Qt.locale(), "d MMM yyyy HH:mm")
                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
                Label {
                    width: parent.width
                    text: model.text !== "" ? model.text : model.mediaCaption
                    truncationMode: TruncationMode.Fade
                    color: highlighted ? Theme.highlightColor : Theme.primaryColor
                }
            }

            menu: ContextMenu {
                MenuItem {
                    text: "Enviar ahora"
                    onClicked: tg.sendScheduledNow(model.messageId)
                }
                MenuItem {
                    text: "Eliminar"
                    onClicked: tg.deleteMessages([model.messageId], true)
                }
            }
        }

        ViewPlaceholder {
            enabled: tg.scheduledMessages.count === 0
            text: "Sin mensajes programados"
            hintText: "Mantén pulsado el botón enviar en un chat para programar"
        }
        VerticalScrollDecorator {}
    }
}