import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    objectName: "AccountsPage"
    allowedOrientations: defaultAllowedOrientations

    property var accountList: tg.accounts()

    SilicaListView {
        anchors.fill: parent
        clip: true
        model: accountList
        header: Column {
            width: parent.width
            PageHeader { title: "Cuentas" }
            NavRow {
                text: "Añadir cuenta"
                chevron: true
                onClicked: {
                    var next = accountList.length
                    tg.switchAccount(next)
                    pageStack.pop()
                }
            }
            SectionHeader { text: "Tus cuentas" }
        }

        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeSmall
            onClicked: {
                if (!modelData.current) {
                    tg.switchAccount(modelData.index)
                    pageStack.pop()
                }
            }

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingMedium
                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: modelData.current
                    source: "image://theme/icon-s-checkmark"
                    width: Theme.iconSizeSmall
                    height: width
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.label + (modelData.current ? " (activa)" : "")
                    color: modelData.current ? Theme.highlightColor : Theme.primaryColor
                }
            }
        }

        ViewPlaceholder {
            enabled: accountList.length === 0
            text: "Sin cuentas"
        }
        VerticalScrollDecorator {}
    }
}