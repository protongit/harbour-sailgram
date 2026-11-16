import QtQuick 2.2
import Sailfish.Silica 1.0

CoverBackground {
    Column {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.paddingMedium
        spacing: Theme.paddingSmall

        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            source: "image://theme/icon-l-message"
            width: Theme.iconSizeLarge
            height: width
            opacity: 0.8
        }

        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "Sailgram"
            color: Theme.primaryColor
            font.pixelSize: Theme.fontSizeMedium
        }

        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: tg.totalUnread > 0
            text: tg.totalUnread + (tg.totalUnread === 1 ? " mensaje" : " mensajes")
            color: Theme.highlightColor
            font.pixelSize: Theme.fontSizeSmall
        }
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: tg.totalUnread === 0
            text: "Sin mensajes nuevos"
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeExtraSmall
        }
    }

    CoverActionList {
        CoverAction {
            iconSource: "image://theme/icon-cover-message"
            onTriggered: {
                app.activate()
                tg.createSavedMessagesChat()
            }
        }
    }
}