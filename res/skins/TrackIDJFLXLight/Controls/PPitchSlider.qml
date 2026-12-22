import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Vertical tempo fader bound to [ChannelN],rate. Like on hardware, moving
// the fader down increases the tempo. The fader moves only when dragged, from
// where it is (a click never makes the tempo jump); SHIFT drags five times
// finer, the mouse wheel moves 0.1 % of the range (0.02 % with SHIFT), double
// click resets to 0%.
Item {
    id: root

    required property string group
    readonly property real rate: rateProxy.value

    implicitWidth: 26
    implicitHeight: 120

    Mixxx.ControlProxy {
        id: rateProxy

        group: root.group
        key: "rate"
    }

    // Track
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 4
        radius: 2
        color: Theme.faderTrack
        border.color: Theme.border
    }
    // Center mark
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.height / 2
        width: root.width - 4
        height: 1
        color: Theme.textFaint
    }
    // Handle: rate -1 (top) .. +1 (bottom)
    Rectangle {
        id: handle

        anchors.horizontalCenter: parent.horizontalCenter
        width: root.width
        height: 14
        radius: 2
        color: Theme.faderHandle
        border.color: Math.abs(root.rate) < 0.0005 ? Theme.border : Theme.accent
        y: Math.round((root.rate + 1) / 2 * (root.height - height))

        Rectangle {
            anchors.centerIn: parent
            width: parent.width - 6
            height: 2
            color: Theme.text
        }
    }

    MouseArea {
        property real lastY: 0

        anchors.fill: parent
        cursorShape: Qt.SizeVerCursor

        onPressed: function(mouse) {
            lastY = mouse.y;
        }
        onPositionChanged: function(mouse) {
            if (!pressed) {
                return;
            }
            // Each move adds its own distance: SHIFT can be pressed or
            // released while dragging without a jump
            const travel = Math.max(1, root.height - handle.height);
            const fine = (mouse.modifiers & Qt.ShiftModifier) ? 0.2 : 1.0;
            rateProxy.value = Math.max(-1, Math.min(1,
                    rateProxy.value + (mouse.y - lastY) / travel * 2 * fine));
            lastY = mouse.y;
        }
        onDoubleClicked: rateProxy.value = 0
        onWheel: function(wheel) {
            const step = (wheel.modifiers & Qt.ShiftModifier) ? 0.0002 : 0.001;
            // Wheel down (towards the DJ) raises the tempo, like the fader
            rateProxy.value = Math.max(-1, Math.min(1,
                    rateProxy.value - wheel.angleDelta.y / 120 * step * 2));
        }
    }
}
