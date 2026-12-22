import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Vertical channel fader of the FLX4 mixer, with scale marks. Drag the cap
// (SHIFT for fine moves) or use the wheel, double click to set it to the top.
Item {
    id: root

    required property string group
    property string key: "volume"
    property real s: 1
    readonly property real parameter: proxy.parameter
    readonly property real capHeight: Math.round(16 * root.s)

    implicitWidth: Math.round(28 * root.s)
    implicitHeight: Math.round(110 * root.s)

    Mixxx.ControlProxy {
        id: proxy

        group: root.group
        key: root.key
    }

    // Scale marks on both sides
    Repeater {
        model: 11

        Item {
            required property int index

            y: root.capHeight / 2 + index * (root.height - root.capHeight) / 10
            width: root.width
            height: 1

            Rectangle {
                x: 0
                width: root.width * 0.22
                height: 1
                color: "#484c53"
            }
            Rectangle {
                x: root.width - width
                width: root.width * 0.22
                height: 1
                color: "#484c53"
            }
        }
    }
    Rectangle {
        id: track

        anchors.horizontalCenter: parent.horizontalCenter
        y: root.capHeight / 2
        width: Math.max(4, Math.round(5 * root.s))
        height: root.height - root.capHeight
        radius: width / 2
        color: "#060607"
        border.color: "#2a2b30"
    }
    Rectangle {
        id: cap

        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.round((1 - root.parameter) * (root.height - root.capHeight))
        width: root.width * 0.86
        height: root.capHeight
        radius: 3
        border.color: "#4a4c52"
        gradient: Gradient {
            GradientStop {
                position: 0
                color: "#f2f3f6"
            }
            GradientStop {
                position: 0.5
                color: "#c3c5cc"
            }
            GradientStop {
                position: 1
                color: "#7e8088"
            }
        }

        Rectangle {
            anchors.centerIn: parent
            width: parent.width - 6
            height: 2
            color: "#202125"
        }
    }
    MouseArea {
        property real lastY: 0

        anchors.fill: parent
        cursorShape: Qt.SizeVerCursor

        // The cap moves only when dragged, from where it is (a click never
        // makes the volume jump); SHIFT drags five times finer
        onPressed: function(mouse) {
            lastY = mouse.y;
        }
        onPositionChanged: function(mouse) {
            if (!pressed) {
                return;
            }
            // Each move adds its own distance: SHIFT can change mid-drag
            // without a jump
            const travel = Math.max(1, root.height - root.capHeight);
            const fine = (mouse.modifiers & Qt.ShiftModifier) ? 0.2 : 1.0;
            proxy.parameter = Math.max(0, Math.min(1,
                    proxy.parameter - (mouse.y - lastY) / travel * fine));
            lastY = mouse.y;
        }
        // The wheel moves 1 % of the travel (0.2 % with SHIFT)
        onWheel: function(wheel) {
            const step = (wheel.modifiers & Qt.ShiftModifier) ? 0.002 : 0.01;
            proxy.parameter = Math.max(0, Math.min(1,
                    proxy.parameter + wheel.angleDelta.y / 120 * step));
        }
        onDoubleClicked: proxy.parameter = 1
    }
}
