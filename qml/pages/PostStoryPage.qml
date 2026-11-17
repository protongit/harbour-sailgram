import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "PostStoryPage"
    allowedOrientations: defaultAllowedOrientations

    property string photoPath: ""

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: storyColumn.height + Theme.paddingLarge

        Column {
            id: storyColumn
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: "Nueva historia"
                acceptText: "Publicar"
                cancelText: "Cancelar"
            }

            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: width * 0.6
                fillMode: Image.PreserveAspectCrop
                source: photoPath !== "" ? "file://" + photoPath : ""
                smooth: true
            }

            TextArea {
                id: captionField
                width: parent.width
                label: "Pie de foto (opcional)"
                placeholderText: "Añade una descripción…"
                height: Theme.itemSizeMedium
            }

            ComboBox {
                id: privacyBox
                width: parent.width
                label: "Quién puede verla"
                menu: ContextMenu {
                    MenuItem { text: "Todos" }
                    MenuItem { text: "Mis contactos" }
                    MenuItem { text: "Mejores amigos" }
                }
            }

            ComboBox {
                id: periodBox
                width: parent.width
                label: "Duración"
                menu: ContextMenu {
                    MenuItem { text: "24 horas" }
                    MenuItem { text: "48 horas" }
                    MenuItem { text: "7 días" }
                }
            }
        }
    }

    onAccepted: {
        var periods = [86400, 172800, 604800]
        tg.postStory(photoPath, captionField.text, privacyBox.currentIndex, periods[periodBox.currentIndex])
    }
}