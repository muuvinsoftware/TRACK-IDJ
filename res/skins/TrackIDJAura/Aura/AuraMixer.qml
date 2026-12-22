import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Window
import "../Controls"
import "../Theme"

// Mixer central da Aura, na ordem da DDJ-FLX4: LOAD em cima, depois TRIM,
// HI, MID, LOW e CFX de cada canal (os nomes no meio), os faders com os
// medidores entre eles, CUE dos fones e o crossfader. Canal 1 a esquerda,
// canal 2 a direita, o espelho exato. Medidas de referencia: 400 x 300.
Rectangle {
    id: root

    property real sx: 1
    property real sy: 1
    readonly property real s: Math.min(sx, sy)

    function phys(v) {
        const d = Math.max(1, Screen.devicePixelRatio);
        return Math.round(v * d) / d;
    }
    function px(x) {
        return root.phys(x * root.sx);
    }
    function py(y) {
        return root.phys(y * root.sy);
    }
    // x de uma parte medida no canal 1; no canal 2, o espelho
    function mx(left, x, w) {
        return left ? root.px(x) : root.width - root.px(x) - root.px(w);
    }
    function fs(size) {
        return Math.max(8, Math.round(size * root.s));
    }

    readonly property var rows: [qsTr("TRIM"), qsTr("HI"), qsTr("MID"), qsTr("LOW"), qsTr("CFX")]

    color: "#000000"
    radius: 6
    border.width: 1
    border.color: "#181818"

    // Nomes das linhas, no meio
    Repeater {
        model: root.rows

        Text {
            renderType: Text.NativeRendering
            required property var modelData
            required property int index

            x: 0
            width: root.width
            y: root.py(44 + index * 30)
            height: root.py(30)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: modelData
            color: "#5e5e5e"
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(10.5)
            font.letterSpacing: 0.8
        }
    }

    Repeater {
        model: 2

        Item {
            id: channel

            required property int index
            readonly property bool isLeft: index === 0
            readonly property string group: "[Channel" + (index + 1) + "]"
            readonly property color accent: Theme.deckAccent(index + 1)
            readonly property var knobs: [
                {"group": channel.group, "key": "pregain"},
                {"group": "[EqualizerRack1_" + channel.group + "_Effect1]", "key": "parameter3"},
                {"group": "[EqualizerRack1_" + channel.group + "_Effect1]", "key": "parameter2"},
                {"group": "[EqualizerRack1_" + channel.group + "_Effect1]", "key": "parameter1"},
                {"group": "[QuickEffectRack1_" + channel.group + "]", "key": "super1"}
            ]

            anchors.fill: parent

            AuraButton {
                x: root.mx(channel.isLeft, 12, 120)
                y: root.py(10)
                width: root.px(120)
                height: root.py(26)
                group: channel.group
                key: "LoadSelectedTrack"
                text: qsTr("LOAD %1").arg(channel.index + 1)
                accent: channel.accent
                fontSize: 10.5 * root.s
            }

            // TRIM, HI, MID, LOW, CFX: o centro de cada knob a 70 px da borda
            Repeater {
                model: channel.knobs

                PKnob {
                    required property var modelData
                    required property int index

                    x: root.mx(channel.isLeft, 70 - 14, 28)
                    y: root.py(44 + index * 30) + (root.py(30) - height) / 2
                    width: root.phys(28 * root.s)
                    height: width
                    group: modelData.group
                    key: modelData.key
                    bipolar: true
                    resetParameter: 0.5
                    arcColor: channel.accent
                }
            }
            // E as mesmas linhas do lado de dentro, com os valores do EQ (kill
            // marcado) para ler de longe
            Repeater {
                model: channel.knobs

                Item {
                    id: valueCell

                    required property var modelData
                    required property int index

                    x: root.mx(channel.isLeft, 104, 60)
                    y: root.py(44 + index * 30)
                    width: root.px(60)
                    height: root.py(30)

                    Mixxx.ControlProxy {
                        id: valueProxy

                        group: valueCell.modelData.group
                        key: valueCell.modelData.key
                    }
                    Rectangle {
                        // Barra centrada: para a esquerda corta, para a direita reforca
                        anchors.verticalCenter: parent.verticalCenter
                        x: Math.min(parent.width / 2, parent.width * valueProxy.parameter)
                        width: Math.max(1, Math.abs(valueProxy.parameter - 0.5) * parent.width)
                        height: 2
                        radius: 1
                        color: channel.accent
                        opacity: 0.8
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: 1
                        height: root.py(8)
                        color: "#2a2a2a"
                    }
                }
            }

            // Fader do canal e o medidor ao lado dele
            AuraFader {
                x: root.mx(channel.isLeft, 58, 24)
                y: root.py(200)
                width: root.px(24)
                height: root.py(60)
                group: channel.group
                accent: channel.accent
            }
            PVuMeter {
                x: root.mx(channel.isLeft, 186, 8)
                y: root.py(200)
                width: root.px(8)
                height: root.py(60)
                group: channel.group
                segments: 16
                classicColors: true
            }

            // CUE dos fones (PFL)
            AuraButton {
                x: root.mx(channel.isLeft, 12, 80)
                y: root.py(268)
                width: root.px(80)
                height: root.py(24)
                group: channel.group
                key: "pfl"
                toggle: true
                text: qsTr("CUE %1").arg(channel.index + 1)
                accent: channel.accent
                fontSize: 10.5 * root.s
            }
        }
    }

    // MASTER no topo, entre os LOAD
    PKnob {
        x: (root.width - width) / 2
        y: root.py(9)
        width: root.phys(28 * root.s)
        height: width
        group: "[Master]"
        key: "gain"
        resetParameter: 0.5
        arcColor: "#dcdcdc"
    }
    Crossfader {
        x: root.px(104)
        y: root.py(268)
        width: root.width - 2 * root.px(104)
        height: root.py(24)
    }
}
