import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "JoinLinkPage"
    allowedOrientations: defaultAllowedOrientations

    DialogHeader {
        title: "Unirse con enlace"
        acceptText: "Unirse"
    }

    Column {
        width: parent.width
        spacing: Theme.paddingMedium

        TextField {
            id: linkField
            width: parent.width
            label: "Enlace de invitación"
            placeholderText: "https://t.me/+…"
            text: tg.clipboardText().indexOf("t.me") >= 0 ? tg.clipboardText() : ""
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            text: "Pega un enlace de invitación de Telegram (t.me/+… o t.me/joinchat/…)."
            wrapMode: Text.Wrap
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeSmall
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