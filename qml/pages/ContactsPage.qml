import QtQuick 2.2
import Sailfish.Silica 1.0
import QtContacts 5.0
import "../components"

Page {
    objectName: "ContactsPage"
    allowedOrientations: defaultAllowedOrientations

    property bool shareMode: false
    property string syncStatus: ""

    ContactModel {
        id: phoneBook
    }

    Connections {
        target: tg
        onContactsImported: syncStatus = count + " contactos de Telegram añadidos desde la agenda"
    }

    function syncPhoneBook() {
        var list = []
        var seen = {}
        var contacts = phoneBook.contacts
        for (var i = 0; i < contacts.length; ++i) {
            var c = contacts[i]
            var phones = c.phoneNumbers || []
            for (var j = 0; j < phones.length; ++j) {
                var num = (phones[j].number || "").replace(/[\s\-()]/g, "")
                if (num.length < 6 || seen[num])
                    continue
                seen[num] = true
                var name = c.name || {}
                list.push({
                    phone: num,
                    firstName: name.firstName || c.displayLabel || num,
                    lastName: name.lastName || ""
                })
            }
        }
        if (list.length === 0) {
            syncStatus = "No hay números en la agenda del teléfono"
            return
        }
        syncStatus = "Importando " + list.length + " números…"
        tg.importPhoneContacts(list)
    }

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
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: syncStatus !== ""
                text: syncStatus
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }
        }

        PullDownMenu {
            MenuItem {
                text: "Sincronizar agenda del teléfono"
                onClicked: syncPhoneBook()
            }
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