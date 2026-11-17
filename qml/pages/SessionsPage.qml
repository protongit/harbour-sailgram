import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "SessionsPage"
    allowedOrientations: defaultAllowedOrientations

    property var sessions: []

    Connections {
        target: tg
        onSessionsReady: sessions = sessionsData.sessions || []
    }

    Component.onCompleted: tg.activeSessions()

    SilicaListView {
        anchors.fill: parent
        clip: true
        header: Column {
            width: parent.width
            PageHeader { title: "Dispositivos activos" }
            NavRow {
                text: "Terminar todas las demás sesiones"
                chevron: false
                onClicked: terminateRemorse.execute("Terminando sesiones", function() {
                    tg.terminateOtherSessions()
                })
            }
            RemorsePopup { id: terminateRemorse }
            SectionHeader { text: "Este dispositivo y otros" }
        }
        model: sessions

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeLarge

            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                Label {
                    width: parent.width
                    text: (modelData.is_current ? "★ " : "") + (modelData.application_name || "Telegram") + " " + (modelData.application_version || "")
                    color: modelData.is_current ? Theme.highlightColor : Theme.primaryColor
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    text: (modelData.device_model || "") + " · " + (modelData.platform || "")
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    text: (modelData.ip_address || "") + " · " + (modelData.location || "")
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                    truncationMode: TruncationMode.Fade
                }
            }

            menu: ContextMenu {
                MenuItem {
                    text: "Terminar sesión"
                    enabled: !modelData.is_current
                    onClicked: tg.terminateSession(modelData.id)
                }
            }
        }

        ViewPlaceholder {
            enabled: sessions.length === 0
            text: "Cargando sesiones…"
        }
        VerticalScrollDecorator {}
    }
}