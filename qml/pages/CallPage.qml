import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: callPage
    objectName: "CallPage"
    allowedOrientations: defaultAllowedOrientations

    readonly property bool incoming: tg.callState === "incoming"
    readonly property bool finished: tg.callState === "discarded" || tg.callState === "error"

    function stateText() {
        switch (tg.callState) {
        case "incoming": return "Llamada entrante"
        case "pending": return tg.callIsOutgoing ? "Llamando…" : "Conectando…"
        case "exchangingKeys": return "Estableciendo cifrado seguro…"
        case "ready": return "Llamada preparada"
        case "hangingUp": return "Finalizando…"
        case "discarded": return "Llamada finalizada"
        case "error": return "Error en la llamada"
        default: return "Preparando llamada…"
        }
    }

    Connections {
        target: tg
        onCallFinished: {
            // Keep the page to show the final state; the user closes it.
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader { title: tg.callIsVideo ? "Videollamada" : "Llamada" }

            Avatar {
                anchors.horizontalCenter: parent.horizontalCenter
                size: Theme.itemSizeHuge * 1.6
                photoPath: tg.callUserPhotoPath()
                initials: tg.chatInitials(tg.callUserName)
                colorIndex: tg.avatarColor(tg.callUserName)
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: tg.callUserName
                color: Theme.primaryColor
                font.pixelSize: Theme.fontSizeLarge
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: callPage.stateText()
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeMedium
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2 * Theme.horizontalPageMargin
                horizontalAlignment: Text.AlignHCenter
                visible: tg.callEmojis !== ""
                text: "Emojis de cifrado: " + tg.callEmojis
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2 * Theme.horizontalPageMargin
                horizontalAlignment: Text.AlignHCenter
                visible: tg.callError !== ""
                text: tg.callError
                wrapMode: Text.Wrap
                color: Theme.errorColor
                font.pixelSize: Theme.fontSizeSmall
            }

            Rectangle {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: noticeLabel.height + 2 * Theme.paddingMedium
                radius: Theme.paddingSmall
                color: Theme.rgba(Theme.highlightColor, 0.15)
                visible: tg.callState === "ready" || tg.callState === "error"
                Label {
                    id: noticeLabel
                    x: Theme.paddingMedium
                    y: Theme.paddingMedium
                    width: parent.width - 2 * Theme.paddingMedium
                    text: "El audio y el vídeo de las llamadas requieren la biblioteca tgcalls (WebRTC), que no está incluida en esta compilación de Sailgram. La señalización y el estado de la llamada sí funcionan."
                    wrapMode: Text.Wrap
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeSmall
                }
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.paddingLarge

                Button {
                    visible: callPage.incoming
                    text: "Aceptar"
                    onClicked: tg.acceptCall()
                }
                Button {
                    visible: callPage.incoming
                    text: "Rechazar"
                    onClicked: tg.discardCall()
                }
                Button {
                    visible: !callPage.incoming && !callPage.finished
                    text: "Colgar"
                    onClicked: tg.discardCall()
                }
                Button {
                    visible: callPage.finished
                    text: "Cerrar"
                    onClicked: {
                        pageStack.pop()
                        tg.clearCall()
                    }
                }
            }
        }
    }

    // Closing the page also clears the call UI state.
    onStatusChanged: {
        if (status === PageStatus.Deactivating && !finished)
            tg.discardCall()
    }
}