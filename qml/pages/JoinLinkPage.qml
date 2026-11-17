import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "JoinLinkPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: linkColumn.height + Theme.paddingLarge

        Column {
            id: linkColumn
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: "Unirse con enlace"
                acceptText: "Abrir"
                cancelText: "Cancelar"
            }

            TextField {
                id: linkField
                width: parent.width
                label: "Enlace de Telegram"
                placeholderText: "https://t.me/+…"
                text: tg.clipboardText().indexOf("t.me") >= 0 ? tg.clipboardText() : ""
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Acepta invitaciones (t.me/+…), chats públicos (t.me/nombre) y enlaces a mensajes concretos (t.me/nombre/123)."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }

    canAccept: linkField.text.indexOf("t.me") >= 0
    onAccepted: {
        var link = linkField.text.trim()
        // Bot deep links: t.me/bot?start=payload
        var botMatch = link.match(/t\.me\/([A-Za-z0-9_]+)\?start=([A-Za-z0-9_\-]+)/)
        if (botMatch) {
            tg.openBotStart(botMatch[1], botMatch[2])
            return
        }
        // Message links (t.me/user/123, t.me/c/123/456) vs invite links.
        var m = link.match(/t\.me\/(?:c\/\d+\/\d+|[A-Za-z0-9_]+\/\d+)/)
        if (m)
            tg.openMessageLink(link)
        else
            tg.joinChatByLink(link)
    }
}