import QtQuick 2.2
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0

Page {
    objectName: "EditProfilePage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: "Editar perfil" }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Cambiar foto de perfil"
                onClicked: pageStack.push(photoPickerComponent)
            }

            TextField {
                id: firstNameField
                width: parent.width
                label: "Nombre"
                text: tg.myName.split(" ")[0] || ""
            }
            TextField {
                id: lastNameField
                width: parent.width
                label: "Apellido"
                text: tg.myName.split(" ").slice(1).join(" ")
            }
            TextArea {
                id: bioField
                width: parent.width
                label: "Biografía"
                placeholderText: "Unas palabras sobre ti"
                text: tg.myBio
                height: Theme.itemSizeMedium
            }
            TextField {
                id: usernameField
                width: parent.width
                label: "Nombre de usuario"
                placeholderText: "usuario"
                text: tg.myUsername
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Guardar"
                onClicked: {
                    tg.setName(firstNameField.text, lastNameField.text)
                    tg.setBio(bioField.text)
                    if (usernameField.text !== tg.myUsername)
                        tg.setUsername(usernameField.text)
                    pageStack.pop()
                }
            }
        }
    }

    Component {
        id: photoPickerComponent
        ImagePickerPage {
            onSelectedContentChanged: {
                var p = selectedContentProperties
                if (p && p.filePath)
                    tg.setProfilePhoto(p.filePath)
            }
        }
    }
}