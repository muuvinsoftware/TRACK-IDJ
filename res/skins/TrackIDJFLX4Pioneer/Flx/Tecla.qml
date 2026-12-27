import Mixxx 1.0 as Mixxx
import QtQuick

// Area de uma tecla do desenho. O desenho dela esta no fundo; aqui ficam o
// clique, a sombra de tecla apertada e o controle.
//  - com group/key: 1 enquanto apertada, ou inverte a cada clique (toggle)
//  - trigger: manda 1 e 0 num clique
//  - sem controle: so os sinais
Item {
    id: root

    property real k: 1
    property real rx: 0
    property real ry: 0
    property real rw: 0
    property real rh: 0
    property real radius: 1.5
    property bool round: false
    property string group: ""
    property string key: ""
    property bool toggle: false
    property bool trigger: false
    // Tempo segurando para o sinal held (0: nao tem)
    property int holdMs: 0
    // A tecla da controladora, em [Flx4]: apertada nela, afunda aqui tambem
    property string press: ""
    readonly property bool hasControl: group !== "" && key !== ""
    readonly property bool pressed: area.pressed

    signal clicked
    signal rightClicked
    signal held
    signal wheeled(int steps)

    x: rx * k
    y: ry * k
    width: rw * k
    height: rh * k

    Mixxx.ControlProxy {
        id: proxy

        group: root.hasControl ? root.group : "[App]"
        key: root.hasControl ? root.key : "num_decks"
    }
    Mixxx.ControlProxy {
        id: physical

        group: root.press !== "" ? "[Flx4]" : "[App]"
        key: root.press !== "" ? root.press : "num_decks"
        // Um toque rapido ainda aparece
        onValueChanged: if (root.press !== "" && value > 0) flash.restart()
    }
    Timer {
        id: flash

        interval: 120
    }
    Rectangle {
        anchors.fill: parent
        antialiasing: true
        radius: root.round ? width / 2 : root.radius * root.k
        color: area.pressed || flash.running || (root.press !== "" && physical.value > 0) ? "#59000000" : (area.containsMouse ? "#12ffffff" : "transparent")
    }
    MouseArea {
        id: area

        property bool wasHeld: false
        // O controle apertado: solta o mesmo, ainda que o SHIFT mude a tecla
        property bool holding: false

        function letGo() {
            if (holding) {
                holding = false;
                proxy.value = 0;
            }
        }

        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: Qt.PointingHandCursor
        pressAndHoldInterval: root.holdMs > 0 ? root.holdMs : 800
        onPressed: mouse => {
            wasHeld = false;
            if (mouse.button !== Qt.LeftButton || !root.hasControl || root.toggle || root.trigger)
                return;
            holding = true;
            proxy.value = 1;
        }
        onReleased: letGo()
        onCanceled: letGo()
        onPressAndHold: mouse => {
            if (root.holdMs > 0 && mouse.button === Qt.LeftButton) {
                wasHeld = true;
                root.held();
            }
        }
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton) {
                root.rightClicked();
                return;
            }
            if (wasHeld)
                return;
            if (root.hasControl && root.toggle) {
                proxy.value = proxy.value > 0 ? 0 : 1;
            } else if (root.hasControl && root.trigger) {
                proxy.value = 1;
                proxy.value = 0;
            }
            root.clicked();
        }
        onWheel: wheel => root.wheeled(wheel.angleDelta.y > 0 ? 1 : -1)
    }
}
