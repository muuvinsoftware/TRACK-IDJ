import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Round black knob with a white line, bound to the parameter (0..1) of a
// Mixxx control, its label below it. Drag up / down or use the wheel,
// double click resets. The knob is as wide as the item; the label needs
// labelHeight below it.
Item {
    id: root

    required property string group
    required property string key
    property string label: ""
    property real resetParameter: 0.5
    property real fontSize: 10
    readonly property real labelHeight: root.label !== "" ? Math.round(root.fontSize * 1.4) : 0
    readonly property real parameter: proxy.parameter
    readonly property real dial: Math.max(8, Math.min(width, height - root.labelHeight))

    Mixxx.ControlProxy {
        id: proxy

        group: root.group
        key: root.key
    }

    Rectangle {
        id: body

        anchors.horizontalCenter: parent.horizontalCenter
        width: root.dial
        height: root.dial
        radius: width / 2
        color: Theme.knobBody
        border.width: 1
        border.color: "#34373c"

        Rectangle {
            anchors.centerIn: parent
            width: parent.width * 0.36
            height: width
            radius: width / 2
            color: "#55585d"
        }
        // Line from the rim towards the center, -135° .. +135°
        Item {
            anchors.centerIn: parent
            width: 0
            height: 0
            rotation: -135 + 270 * root.parameter

            Rectangle {
                x: -width / 2
                y: -root.dial / 2 + 2
                width: Math.max(2, root.dial / 18)
                height: root.dial * 0.3
                color: "#f2f2f2"
                antialiasing: true
            }
        }
        MouseArea {
            property real lastY: 0

            anchors.fill: parent
            cursorShape: Qt.SizeVerCursor
            onPressed: mouse => lastY = mouse.y
            onPositionChanged: function(mouse) {
                const fine = (mouse.modifiers & Qt.ShiftModifier) ? 0.2 : 1.0;
                proxy.parameter = Math.max(0, Math.min(1, proxy.parameter + (lastY - mouse.y) / 160 * fine));
                lastY = mouse.y;
            }
            onDoubleClicked: proxy.parameter = root.resetParameter
            onWheel: wheel => {
                proxy.parameter = Math.max(0, Math.min(1, proxy.parameter + wheel.angleDelta.y / 120 * 0.02));
            }
        }
    }
    Text {
        renderType: Text.NativeRendering
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: body.bottom
        anchors.topMargin: 1
        visible: root.label !== ""
        text: root.label
        horizontalAlignment: Text.AlignHCenter
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Math.round(root.fontSize)
    }
}
