import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "PrivacyPage"
    allowedOrientations: defaultAllowedOrientations

    property var levels: ({})

    Connections {
        target: tg
        onPrivacySettingReady: {
            var l = levels
            l[setting] = level
            levels = l
        }
    }

    Component.onCompleted: {
        var settings = ["userPrivacySettingShowStatus", "userPrivacySettingShowProfilePhoto",
                        "userPrivacySettingShowPhoneNumber", "userPrivacySettingAllowCalls",
                        "userPrivacySettingShowLinkInForwardedMessages", "userPrivacySettingShowBio",
                        "userPrivacySettingAllowChatInvites", "userPrivacySettingAllowFindingByPhoneNumber"]
        for (var i = 0; i < settings.length; ++i)
            tg.getPrivacySetting(settings[i])
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: "Privacidad y seguridad" }

            SectionHeader { text: "Quién puede…" }

            Repeater {
                model: [
                    { setting: "userPrivacySettingShowStatus", label: "Ver mi última conexión" },
                    { setting: "userPrivacySettingShowProfilePhoto", label: "Ver mi foto de perfil" },
                    { setting: "userPrivacySettingShowPhoneNumber", label: "Ver mi número" },
                    { setting: "userPrivacySettingAllowCalls", label: "Llamarme" },
                    { setting: "userPrivacySettingShowLinkInForwardedMessages", label: "Enlazar mi cuenta al reenviar" },
                    { setting: "userPrivacySettingShowBio", label: "Ver mi biografía" },
                    { setting: "userPrivacySettingAllowChatInvites", label: "Invitarme a grupos" },
                    { setting: "userPrivacySettingAllowFindingByPhoneNumber", label: "Encontrarme por número" }
                ]
                delegate: ComboBox {
                    width: parent.width
                    label: modelData.label
                    currentIndex: levels[modelData.setting] !== undefined ? levels[modelData.setting] : 0
                    menu: ContextMenu {
                        MenuItem { text: "Todos" }
                        MenuItem { text: "Mis contactos" }
                        MenuItem { text: "Nadie" }
                    }
                    onCurrentIndexChanged: {
                        if (levels[modelData.setting] !== undefined && levels[modelData.setting] !== currentIndex)
                            tg.setPrivacySetting(modelData.setting, currentIndex)
                    }
                }
            }

            SectionHeader { text: "Verificación en dos pasos" }
            NavRow {
                text: "Cambiar contraseña 2FA"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("TwoFactorPage.qml"))
            }

            SectionHeader { text: "Sesiones" }
            NavRow {
                text: "Dispositivos activos"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("SessionsPage.qml"))
            }

            SectionHeader { text: "Chats secretos" }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Los chats secretos están activados (cifrados de extremo a extremo). Se inician desde un dispositivo oficial; Sailgram los recibe y usa automáticamente."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader { text: "Zona de peligro" }
            NavRow {
                text: "Eliminar mi cuenta"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("DeleteAccountPage.qml"))
            }
        }
    }
}