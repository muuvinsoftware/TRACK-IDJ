import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Horizontal crossfader bound to [Master],crossfader (-1 .. 1). It moves
// only when dragged, from where it is; SHIFT drags five times finer, double
// click centers it.
Item {
    id: root

    readonly property real value: proxy.value

    implicitWidth: 140
    implicitHeight: 18

    Mixxx.ControlProxy {
        id: proxy

        group: "[Master]"
        key: "crossfader"
    }

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: 4
        radius: 2
        color: Theme.faderTrack
        border.color: Theme.border
    }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        width: 1
        height: parent.height - 6
        color: Theme.textFaint
    }
    Rectangle {
        id: handle

        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(12, root.height * 0.9)
        height: root.height
        radius: 2
        color: Theme.faderHandle
        border.color: Theme.border
        x: Math.round((root.value + 1) / 2 * (root.width - width))

        Rectangle {
            anchors.centerIn: parent
            width: 2
            height: parent.height - 6
            color: Theme.text
        }
    }

    MouseArea {
        property real lastX: 0

        anchors.fill: parent
        cursorShape: Qt.SizeHorCursor

        onPressed: function(mouse) {
            lastX = mouse.x;
        }
        onPositionChanged: function(mouse) {
            if (!pressed) {
                return;
            }
            const travel = Math.max(1, root.width - handle.width);
            const fine = (mouse.modifiers & Qt.ShiftModifier) ? 0.2 : 1.0;
            proxy.value = Math.max(-1, Math.min(1,
                    proxy.value + (mouse.x - lastX) / travel * 2 * fine));
            lastX = mouse.x;
        }
        onDoubleClicked: proxy.value = 0
    }
}
