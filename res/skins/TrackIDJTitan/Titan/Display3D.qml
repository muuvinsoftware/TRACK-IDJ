import QtQuick
import "../Theme"

// Read-out (BPM, key, loop size): a flat dark field, no outline.
Rectangle {
    id: root

    property string text: ""
    // Small word in the top left corner (JUMP, LOOP)
    property string caption: ""
    property color textColor: Theme.text
    property int fontSize: 13

    radius: 4
    color: "#0a0a0c"

    Text {
        renderType: Text.NativeRendering
        visible: root.caption !== ""
        x: 5
        y: 2
        text: root.caption
        color: Theme.textFaint
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(7, Math.round(root.height * 0.22))
        font.letterSpacing: 0.5
    }
    Text {
        renderType: Text.NativeRendering
        anchors.centerIn: parent
        anchors.verticalCenterOffset: root.caption !== "" ? Math.round(root.height * 0.08) : 0
        text: root.text
        color: root.textColor
        font.family: Theme.fontFamily
        font.pixelSize: root.fontSize
        font.weight: Font.DemiBold
    }
}
