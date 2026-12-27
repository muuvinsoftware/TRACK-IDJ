import QtQuick

// Fader do desenho: a tampa (peca) anda de from a to, no eixo do trilho.
// fraction 0..1; o pai liga o valor e recebe moved(novo).
Item {
    id: root

    property real k: 1
    property real rx: 0
    property real ry: 0
    property real rw: 0
    property real rh: 0
    property bool horizontal: false
    property string peca: ""
    // Onde a peca foi recortada, e o centro da tampa nesse recorte
    property real pecaX: 0
    property real pecaY: 0
    property real pecaW: 0
    property real pecaH: 0
    property real pecaCenter: 0
    property real from: 0
    property real to: 0
    property real fraction: 0
    // O fader da controladora, em [Flx4]
    property string mirrorKey: ""

    signal moved(real value)
    signal reset
    signal wheeled(real steps, bool fine)

    readonly property real shift: (from + (to - from) * Math.max(0, Math.min(1, fisico.shown)) - pecaCenter)

    Fisico {
        id: fisico

        key: root.mirrorKey
        value: root.fraction
    }

    Peca {
        k: root.k
        peca: root.peca
        rx: root.pecaX + (root.horizontal ? root.shift : 0)
        ry: root.pecaY + (root.horizontal ? 0 : root.shift)
        rw: root.pecaW
        rh: root.pecaH
    }
    MouseArea {
        property real last: 0

        x: root.rx * root.k
        y: root.ry * root.k
        width: root.rw * root.k
        height: root.rh * root.k
        cursorShape: root.horizontal ? Qt.SizeHorCursor : Qt.SizeVerCursor
        onPressed: mouse => {
            last = root.horizontal ? mouse.x : mouse.y;
            fisico.release();
        }
        onPositionChanged: mouse => {
            const now = root.horizontal ? mouse.x : mouse.y;
            const fine = (mouse.modifiers & Qt.ShiftModifier) ? 0.2 : 1;
            const step = (now - last) / ((root.to - root.from) * root.k) * fine;
            last = now;
            root.moved(Math.max(0, Math.min(1, root.fraction + step)));
        }
        onDoubleClicked: root.reset()
        onWheel: wheel => {
            fisico.release();
            root.wheeled(wheel.angleDelta.y / 120, (wheel.modifiers & Qt.ShiftModifier) !== 0);
        }
    }
}
