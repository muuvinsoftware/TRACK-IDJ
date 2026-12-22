import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Theme"

// Middle of the deck row: the TRIM knob and the level meter of channel 1
// (left) and channel 2 (right). EQ, filter and faders stay on the FLX4.
Item {
    id: root

    property real sx: 1
    property real sy: 1
    readonly property real s: Math.min(sx, sy)

    // Pixels fisicos (escala do Windows): os dois canais ficam espelhados
    function phys(v) {
        const d = Math.max(1, Screen.devicePixelRatio);
        return Math.round(v * d) / d;
    }

    Repeater {
        model: 2

        Item {
            id: channel

            required property int index
            readonly property string group: "[Channel" + (index + 1) + "]"

            // Canal 2 espelha o canal 1 (mesma distancia de cada disco)
            width: root.phys(32 * root.sx)
            x: index === 0 ? 0 : root.width - width
            height: root.height

            PKnob {
                x: root.phys((channel.width - width) / 2)
                y: Math.round(10 * root.sy)
                width: root.phys(32 * root.s)
                height: width
                group: channel.group
                key: "pregain"
                resetParameter: 0.5
            }
            PVuMeter {
                // Centralizado no canal
                x: root.phys((channel.width - width) / 2)
                y: Math.round(52 * root.sy)
                width: root.phys(22 * root.sx)
                height: Math.round(184 * root.sy)
                group: channel.group
                segments: 32
            }
        }
    }
}
