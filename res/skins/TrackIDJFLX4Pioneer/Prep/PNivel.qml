import Mixxx 1.0 as Mixxx
import QtQuick

// Uma fileira de 24 luzes do LEVEL: as apagadas ficam paradas e as acesas
// aparecem por uma janela que sobe e desce. So uma medida muda por vez
Item {
    id: root

    property real u: 1
    property string group: "[Channel1]"
    property string key: ""
    readonly property int luzes: 24
    readonly property real passo: height / luzes
    readonly property int nivel: vu.value < 0.02 ? 0 : Math.max(1, Math.min(luzes, Math.round(vu.value * luzes)))
    property int pico: 0

    function cor(i) {
        return i > 21 ? "#ff3b2e" : i > 17 ? "#f0912f" : "#c3e01c";
    }

    onNivelChanged: {
        if (nivel >= pico) {
            pico = nivel;
            cai.restart();
        }
    }

    Mixxx.ControlProxy {
        id: vu

        group: root.group
        key: root.key
    }
    // A luz do pico desce sozinha, so enquanto existe
    Timer {
        id: cai

        interval: 900
        onTriggered: {
            if (root.pico > root.nivel) {
                root.pico -= 1;
                interval = 60;
                restart();
            } else {
                interval = 900;
            }
        }
    }
    component Fileira: Column {
        id: fileira

        property bool acesa: false

        height: root.height
        width: root.width

        Repeater {
            model: root.luzes

            Item {
                id: casa

                required property int index
                readonly property color luz: root.cor(root.luzes - 1 - index)

                height: root.passo
                width: root.width

                Rectangle {
                    color: fileira.acesa ? casa.luz : Qt.darker(casa.luz, 6)
                    height: parent.height - Math.max(1.5, 2.4 * root.u)
                    radius: 1.5 * root.u
                    width: parent.width

                    Rectangle {
                        color: "#66ffffff"
                        height: Math.max(1, root.u)
                        radius: parent.radius
                        visible: fileira.acesa
                        width: parent.width
                    }
                }
            }
        }
    }
    Fileira {}
    Item {
        anchors.bottom: parent.bottom
        clip: true
        height: root.nivel * root.passo
        width: root.width

        Fileira {
            acesa: true
            anchors.bottom: parent.bottom
        }
    }
    Rectangle {
        color: root.cor(root.pico - 1)
        height: root.passo - Math.max(1.5, 2.4 * root.u)
        radius: 1.5 * root.u
        visible: root.pico > root.nivel
        width: root.width
        y: root.height - root.pico * root.passo
    }
}
