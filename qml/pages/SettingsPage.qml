import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "SettingsPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingSmall

            PageHeader { title: "Ajustes" }

            // profile card
            ListItem {
                width: parent.width
                contentHeight: Theme.itemSizeLarge
                onClicked: pageStack.push(Qt.resolvedUrl("EditProfilePage.qml"))

                Row {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.paddingMedium

                    Avatar {
                        anchors.verticalCenter: parent.verticalCenter
                        size: Theme.itemSizeMedium
                        photoPath: tg.myPhotoPath
                        initials: tg.chatInitials(tg.myName)
                        colorIndex: tg.avatarColor(tg.myName)
                    }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - Theme.itemSizeMedium - Theme.paddingMedium
                        Label {
                            width: parent.width
                            text: tg.myName
                            truncationMode: TruncationMode.Fade
                            color: Theme.primaryColor
                            font.pixelSize: Theme.fontSizeLarge
                        }
                        Label {
                            width: parent.width
                            text: tg.myPhone + (tg.myUsername !== "" ? " · @" + tg.myUsername : "")
                            truncationMode: TruncationMode.Fade
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }
            }

            SectionHeader { text: "Cuenta" }
            NavRow {
                text: "Cuentas (multi-cuenta)"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("AccountsPage.qml"))
            }
            NavRow {
                text: "Cambiar número de teléfono"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("ChangePhonePage.qml"))
            }
            NavRow {
                text: "Privacidad y seguridad"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("PrivacyPage.qml"))
            }
            NavRow {
                text: "Dispositivos activos"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("SessionsPage.qml"))
            }
            NavRow {
                text: "Datos y almacenamiento"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("StoragePage.qml"))
            }
            NavRow {
                text: "Credenciales API"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("ApiSettingsPage.qml"))
            }

            SectionHeader { text: "Notificaciones" }
            NavRow {
                text: "Probar notificación"
                chevron: false
                onClicked: tg.testNotification()
            }
            TextSwitch {
                id: privateNotif
                text: "Chats privados"
                checked: true
                onCheckedChanged: tg.setScopeNotifications("private", checked, 60 * 60 * 24 * 365)
            }
            TextSwitch {
                id: groupNotif
                text: "Grupos"
                checked: true
                onCheckedChanged: tg.setScopeNotifications("group", checked, 60 * 60 * 24 * 365)
            }
            TextSwitch {
                id: channelNotif
                text: "Canales"
                checked: true
                onCheckedChanged: tg.setScopeNotifications("channel", checked, 60 * 60 * 24 * 365)
            }

            SectionHeader { text: "Aplicación" }
            ComboBox {
                id: languageBox
                width: parent.width
                label: "Idioma de Telegram"
                Component.onCompleted: {
                    var cur = tg.optionString("language_pack_id")
                    var codes = ["es", "en", "de", "fr", "it", "pt", "ru"]
                    var idx = codes.indexOf(cur)
                    currentIndex = idx >= 0 ? idx : 0
                }
                menu: ContextMenu {
                    MenuItem { text: "Español" }
                    MenuItem { text: "English" }
                    MenuItem { text: "Deutsch" }
                    MenuItem { text: "Français" }
                    MenuItem { text: "Italiano" }
                    MenuItem { text: "Português" }
                    MenuItem { text: "Русский" }
                }
                onCurrentIndexChanged: {
                    var codes = ["es", "en", "de", "fr", "it", "pt", "ru"]
                    if (currentIndex >= 0 && currentIndex < codes.length)
                        tg.setLanguage(codes[currentIndex])
                }
            }
            NavRow {
                text: "Stickers"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("StickersPage.qml"))
            }
            NavRow {
                text: "Chats archivados"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("ArchivePage.qml"))
            }
            DetailItem {
                label: "Versión"
                value: tg.version
            }
            DetailItem {
                label: "Biblioteca TDLib"
                value: tg.tdlibVersion()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Sailgram " + tg.version + " · TDLib " + tg.tdlibVersion()
                      + "\nCliente no oficial basado en la biblioteca oficial de Telegram."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }

            SectionHeader { text: "Sesión" }
            NavRow {
                text: "Cerrar sesión"
                chevron: false
                onClicked: logoutRemorse.execute("Cerrando sesión", function() { tg.logout() })
            }
            RemorsePopup { id: logoutRemorse }
        }
    }
}