import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: attachPage
    objectName: "AttachMenuPage"
    allowedOrientations: defaultAllowedOrientations

    // Set by ChatPage: function(key) that performs the action.
    property var handler: null

    SilicaListView {
        anchors.fill: parent
        clip: true
        model: [
            { "key": "photo", "label": "Foto" },
            { "key": "album", "label": "Álbum (varias fotos)" },
            { "key": "video", "label": "Vídeo" },
            { "key": "music", "label": "Música / audio" },
            { "key": "document", "label": "Archivo" },
            { "key": "sticker", "label": "Sticker" },
            { "key": "location", "label": "Ubicación" },
            { "key": "live", "label": "Ubicación en vivo" },
            { "key": "poll", "label": "Encuesta" },
            { "key": "contact", "label": "Contacto" },
            { "key": "voice", "label": "Mensaje de voz" },
            { "key": "videonote", "label": "Vídeomensaje" }
        ]

        header: PageHeader { title: "Adjuntar" }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeSmall
            onClicked: {
                if (attachPage.handler)
                    attachPage.handler(modelData.key)
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.label
                color: highlighted ? Theme.highlightColor : Theme.primaryColor
                truncationMode: TruncationMode.Fade
            }
        }

        VerticalScrollDecorator {}
    }
}