import QtQuick
import QtQuick.Controls
import "../Theme"

// Menu entry in the skin colors: check mark for checkable entries and an
// arrow for sub menus.
MenuItem {
    id: root

    implicitWidth: 220
    implicitHeight: 28

    contentItem: Text {
        leftPadding: 24
        rightPadding: 16
        text: root.text
        color: root.enabled ? Theme.text : Theme.textFaint
        font.family: Theme.fontFamily
        font.pixelSize: 12
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Text {
        x: 8
        anchors.verticalCenter: parent.verticalCenter
        visible: root.checkable && root.checked
        text: "✓"
        color: Theme.accent
        font.pixelSize: 12
        font.bold: true
    }
    arrow: Text {
        x: root.width - width - 8
        anchors.verticalCenter: parent.verticalCenter
        visible: root.subMenu !== null
        text: "›"
        color: Theme.textDim
        font.pixelSize: 14
    }
    background: Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 4
        anchors.rightMargin: 4
        radius: 3
        color: root.highlighted ? Theme.menuHighlight : "transparent"
    }
}
