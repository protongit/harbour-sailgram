import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "ContactsPage"
    allowedOrientations: defaultAllowedOrientations

    property bool shareMode: false

    SilicaListView {
        id: contactsView
        anchors.fill: parent
        model: tg.contacts
        clip: true

        header: Column {
            width: parent.width
            PageHeader { title: shareMode ? "Compartir contacto" : "Contactos" }
            SearchField {
                id: searchField
                width: parent.width
                placeholderText: "Buscar contactos"
                EnterKey.iconSource: "image://theme/icon-m-search"
                EnterKey.onClicked: tg.search(text)
            }
        }

        PullDownMenu {
            MenuItem {
                text: "Añadir contacto"
                onClicked: pageStack.push(Qt.resolvedUrl("AddContactPage.qml"))
            }
        }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            menu: contextMenu

            onClicked: {
                if (shareMode) {
                    tg.sendContact(model.phoneNumber, model.firstName, model.lastName)
                    pageStack.pop()
                } else {
                    tg.createPrivateChat(model.userId)
                }
            }

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium

                Avatar {
                    anchors.verticalCenter: parent.verticalCenter
                    size: Theme.itemSizeSmall
                    photoPath: model.photoPath
                    initials: model.initials
                    colorIndex: model.avatarColor
                    online: model.isOnline
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - Theme.itemSizeSmall - Theme.paddingMedium
                    Label {
                        width: parent.width
                        text: model.fullName
                        truncationMode: TruncationMode.Fade
                        color: highlighted ? Theme.highlightColor : Theme.primaryColor
                    }
                    Label {
                        width: parent.width
                        text: model.statusText
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                        truncationMode: TruncationMode.Fade
                    }
                }
            }

            ContextMenu {
                id: contextMenu
                MenuItem {
                    text: "Ver perfil"
                    onClicked: pageStack.push(Qt.resolvedUrl("ProfilePage.qml"), { userId: model.userId })
                }
                MenuItem {
                    text: "Eliminar contacto"
                    onClicked: remorseAction("Eliminando contacto", function() {
                        tg.removeContact(model.userId)
                    })
                }
            }
        }

        ViewPlaceholder {
            enabled: contactsView.count === 0
            text: "Sin contactos"
            hintText: "Desliza hacia abajo para añadir un contacto"
        }
        VerticalScrollDecorator {}
    }
}