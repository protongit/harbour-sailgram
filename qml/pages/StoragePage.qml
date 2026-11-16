import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    objectName: "StoragePage"
    allowedOrientations: defaultAllowedOrientations

    property var stats: ({})

    Connections {
        target: tg
        onStorageReady: stats = statsData
    }

    Component.onCompleted: tg.storageStatistics()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: "Datos y almacenamiento" }

            DetailItem {
                label: "Espacio usado"
                value: tg.fileSizeString(stats.size || 0)
            }
            DetailItem {
                label: "Archivos en caché"
                value: String(stats.count || 0)
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Optimizar almacenamiento"
                onClicked: optimizeRemorse.execute("Optimizando", function() {
                    tg.optimizeStorage()
                })
            }
            RemorsePopup { id: optimizeRemorse }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "La optimización elimina archivos multimedia de la caché local que pueden volver a descargarse. No se eliminan mensajes ni chats."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader {
                visible: (stats.by_chat || []).length > 0
                text: "Por chat"
            }
            Repeater {
                model: stats.by_chat || []
                delegate: DetailItem {
                    label: tg.chatInfo(modelData.chat_id).title || ("Chat " + modelData.chat_id)
                    value: tg.fileSizeString(modelData.size || 0)
                }
            }
        }
    }
}