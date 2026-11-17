// Sailgram share UI: loaded by the Sailfish sharing dialog (out-of-process).
// Forwards the shared content to sailgramd (or the running Sailgram UI)
// over D-Bus, which opens the chat picker to send it.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Nemo.DBus 2.0

Item {
    property var shareAction

    Component.onCompleted: {
        sailgram.call("Share", [shareAction.toConfiguration()])
        shareAction.done()
    }

    DBusInterface {
        id: sailgram
        service: "org.hensip.sailgram"
        path: "/org/hensip/sailgram"
        iface: "org.hensip.sailgram.Td"
    }
}