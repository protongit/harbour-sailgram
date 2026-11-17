import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "AddContactPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: contactColumn.height + Theme.paddingLarge

        Column {
            id: contactColumn
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: "Añadir contacto"
                acceptText: "Guardar"
                cancelText: "Cancelar"
            }

            TextField {
                id: phoneField
                width: parent.width
                label: "Número de teléfono"
                placeholderText: "+34 600 000 000"
                inputMethodHints: Qt.ImhDialableCharactersOnly
            }
            TextField {
                id: firstNameField
                width: parent.width
                label: "Nombre"
                placeholderText: "Nombre"
            }
            TextField {
                id: lastNameField
                width: parent.width
                label: "Apellido"
                placeholderText: "Apellido (opcional)"
            }
        }
    }

    canAccept: phoneField.text.length > 5 && firstNameField.text.length > 0

    onAccepted: {
        var phone = phoneField.text.replace(/[\s\-()]/g, "")
        if (phone.length > 0 && phone[0] !== "+")
            phone = "+" + phone
        tg.addContact(phone, firstNameField.text, lastNameField.text)
    }
}