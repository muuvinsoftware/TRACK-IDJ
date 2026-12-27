import Mixxx 1.0 as Mixxx
import QtQuick

// Knob do desenho: o corpo esta no fundo e aqui gira o risco branco, com o
// parametro (0..1) do controle. Arraste para cima ou para baixo, ou use a
// roda (SHIFT: fino); dois cliques voltam ao padrao.
Item {
    id: root

    required property string group
    required property string key
    property real k: 1
    property real cx: 0
    property real cy: 0
    property real r: 19.4
    property real resetParameter: 0.5
    // O knob da controladora, em [Flx4]: o risco gira junto com ele
    property string mirrorKey: ""

    x: (cx - r - 3) * k
    y: (cy - r - 3) * k
    width: (2 * r + 6) * k
    height: width

    Mixxx.ControlProxy {
        id: proxy

        group: root.group
        key: root.key
    }
    Fisico {
        id: fisico

        key: root.mirrorKey
        value: proxy.parameter
    }
    Item {
        anchors.centerIn: parent
        width: 0
        height: 0
        rotation: -148 + 296 * Math.max(0, Math.min(1, fisico.shown))

        Rectangle {
            // Do centro ate perto da borda, como na controladora
            x: -width / 2
            y: -root.r * 0.86 * root.k
            width: 2 * root.k
            height: root.r * 0.86 * root.k
            radius: width / 2
            color: "#ececec"
            antialiasing: true
        }
    }
    MouseArea {
        property real lastY: 0

        anchors.fill: parent
        cursorShape: Qt.SizeVerCursor
        onPressed: mouse => {
            lastY = mouse.y;
            fisico.release();
        }
        onPositionChanged: mouse => {
            const fine = (mouse.modifiers & Qt.ShiftModifier) ? 0.2 : 1;
            proxy.parameter = Math.max(0, Math.min(1, proxy.parameter + (lastY - mouse.y) / 170 * fine));
            lastY = mouse.y;
        }
        onDoubleClicked: {
            fisico.release();
            proxy.parameter = root.resetParameter;
        }
        onWheel: wheel => {
            fisico.release();
            const fine = (wheel.modifiers & Qt.ShiftModifier) ? 0.2 : 1;
            proxy.parameter = Math.max(0, Math.min(1, proxy.parameter + wheel.angleDelta.y / 120 * 0.02 * fine));
        }
    }
}
