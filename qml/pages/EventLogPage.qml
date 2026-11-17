import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "EventLogPage"
    allowedOrientations: defaultAllowedOrientations

    property real chatId: 0
    property var events: []

    Connections {
        target: tg
        onEventsReady: events = eventsList
    }

    Component.onCompleted: tg.loadChatEventLog(chatId)

    SilicaListView {
        anchors.fill: parent
        clip: true
        model: events
        header: PageHeader { title: "Acciones recientes" }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeSmall
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                Label {
                    width: parent.width
                    text: (modelData.actor !== "" ? modelData.actor + " " : "") + modelData.description
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    truncationMode: TruncationMode.Fade
                    color: highlighted ? Theme.highlightColor : Theme.primaryColor
                    font.pixelSize: Theme.fontSizeSmall
                }
                Label {
                    text: tg.formatDate(modelData.date) + " " + tg.formatTime(modelData.date)
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
            }
        }

        ViewPlaceholder {
            enabled: events.length === 0
            text: "Sin acciones recientes"
            hintText: "Solo los administradores ven este registro"
        }
        VerticalScrollDecorator {}
    }
}