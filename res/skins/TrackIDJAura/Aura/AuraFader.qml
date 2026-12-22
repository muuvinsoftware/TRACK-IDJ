import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Fader vertical de canal (volume, 0 embaixo e 1 em cima), como na FLX4. So
// anda quando arrastado, a partir de onde esta; SHIFT = cinco vezes mais
// fino; clique duplo = volume cheio.
Item {
    id: root

    required property string group
    property string key: "volume"
    property color accent: Theme.accent

    implicitWidth: 22
    implicitHeight: 90

    Mixxx.ControlProxy {
        id: proxy

        group: root.group
        key: root.key
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        width: 2
        height: parent.height
        color: "#161616"
    }
    // Marcas da escala
    Repeater {
        model: 5

        Rectangle {
            required property int index

            x: 0
            y: handle.height / 2 + index * (root.height - handle.height) / 4
            width: index === 0 ? root.width : root.width * 0.3
            height: 1
            color: "#1e1e1e"
        }
    }
    Rectangle {
        id: handle

        anchors.horizontalCenter: parent.horizontalCenter
        width: root.width
        height: Math.max(8, Math.round(root.width * 0.42))
        radius: 1.5
        color: "#dcdcdc"
        y: Math.round((1 - proxy.parameter) * (root.height - height))

        Rectangle {
            anchors.centerIn: parent
            width: parent.width - 6
            height: 1
            color: root.accent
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
            const travel = Math.max(1, root.height - handle.height);
            const fine = (mouse.modifiers & Qt.ShiftModifier) ? 0.2 : 1.0;
            proxy.parameter = Math.max(0, Math.min(1, proxy.parameter + (lastY - mouse.y) / travel * fine));
            lastY = mouse.y;
        }
        onDoubleClicked: proxy.parameter = 1
        onWheel: function(wheel) {
            proxy.parameter = Math.max(0, Math.min(1, proxy.parameter + wheel.angleDelta.y / 120 * 0.02));
        }
    }
}
