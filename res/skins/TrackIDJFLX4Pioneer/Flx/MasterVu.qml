import Mixxx 1.0 as Mixxx
import QtQuick

// O nivel da master na barra de cima: duas fileiras de luzes (esquerda e
// direita) dentro de um rebaixo preto, como as luzes da controladora: verde,
// laranja e vermelho. As luzes nunca saem do lugar, so acendem e apagam.
Rectangle {
    id: root

    property real s: 1
    property int leds: 16
    // Em pixels inteiros: todas as luzes do mesmo tamanho, nitidas
    readonly property int ledW: Math.max(4, Math.round(7 * s))
    readonly property int ledH: Math.max(3, Math.round(6 * s))
    readonly property int gap: Math.max(1, Math.round(2.1 * s))
    readonly property int pad: Math.max(2, Math.round(3.2 * s))

    width: leds * ledW + (leds - 1) * gap + 2 * pad
    height: 2 * ledH + gap + 2 * pad
    radius: Math.round(2.5 * s)
    // O rebaixo: borda escura em cima, luz fina embaixo
    border.width: 1
    border.color: "#0b0b0b"
    gradient: Gradient {
        GradientStop { position: 0; color: "#070707" }
        GradientStop { position: 1; color: "#161616" }
    }

    Rectangle {
        z: -1
        anchors.fill: parent
        anchors.topMargin: 1
        anchors.bottomMargin: -1
        radius: parent.radius
        color: "#505050"
    }

    Repeater {
        model: 2

        Item {
            id: side

            required property int index
            readonly property int on: vu.value < 0.02 ? 0 : Math.max(1, Math.min(root.leds, Math.round(vu.value * root.leds)))

            x: root.pad
            y: root.pad + index * (root.ledH + root.gap)

            Mixxx.ControlProxy {
                id: vu

                group: "[Main]"
                key: side.index === 0 ? "vu_meter_left" : "vu_meter_right"
            }
            Repeater {
                model: root.leds

                Rectangle {
                    id: led

                    required property int index
                    readonly property bool lit: side.on > index
                    readonly property color luz: index >= root.leds - 2 ? "#ff3a30" : index >= root.leds - 6 ? "#ff9a2e" : "#b9e61e"

                    x: index * (root.ledW + root.gap)
                    width: root.ledW
                    height: root.ledH
                    radius: Math.max(1, Math.round(root.s))
                    gradient: Gradient {
                        GradientStop { position: 0; color: led.lit ? Qt.lighter(led.luz, 1.28) : Qt.darker(led.luz, 4.6) }
                        GradientStop { position: 0.45; color: led.lit ? led.luz : Qt.darker(led.luz, 5.6) }
                        GradientStop { position: 1; color: led.lit ? Qt.darker(led.luz, 1.3) : Qt.darker(led.luz, 7.5) }
                    }

                    // O brilho da luz acesa no fundo preto
                    Rectangle {
                        z: -1
                        visible: led.lit
                        x: -root.gap
                        y: -root.gap
                        width: parent.width + 2 * root.gap
                        height: parent.height + 2 * root.gap
                        radius: parent.radius + root.gap
                        color: Qt.alpha(led.luz, 0.13)
                    }
                }
            }
        }
    }
}
