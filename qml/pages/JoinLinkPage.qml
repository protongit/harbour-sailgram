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
    onAccepted: tg.joinChatByLink(linkField.text.trim())
}