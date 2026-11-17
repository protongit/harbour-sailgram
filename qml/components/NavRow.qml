import QtQuick 2.2
import Sailfish.Silica 1.0

/*
 * Interactive settings/navigation row. MenuItem is only a Label and is not
 * clickable outside a menu, so standalone navigation rows use a ListItem.
 */
ListItem {
    id: navRow
    property alias text: rowLabel.text
    property string valueText: ""
    property bool chevron: false

    width: parent ? parent.width : Screen.width
    contentHeight: Theme.itemSizeSmall

    Label {
        id: rowLabel
        x: Theme.horizontalPageMargin
        width: parent.width - 2 * x - (navRow.valueText !== "" ? valueLabel.width + Theme.paddingMedium : 0)
               - (navRow.chevron ? chevronIcon.width + Theme.paddingSmall : 0)
        anchors.verticalCenter: parent.verticalCenter
        color: navRow.highlighted ? Theme.highlightColor : Theme.primaryColor
        truncationMode: TruncationMode.Fade
        font.pixelSize: Theme.fontSizeMedium
    }

    Label {
        id: valueLabel
        anchors.right: parent.right
        anchors.rightMargin: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        text: navRow.valueText
        visible: text !== ""
        color: Theme.secondaryColor
        font.pixelSize: Theme.fontSizeSmall
        truncationMode: TruncationMode.Fade
    }

    Image {
        id: chevronIcon
        anchors.right: parent.right
        anchors.rightMargin: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        visible: navRow.chevron
        source: "image://theme/icon-m-right"
        width: Theme.iconSizeSmall
        height: width
        opacity: 0.5
    }
}