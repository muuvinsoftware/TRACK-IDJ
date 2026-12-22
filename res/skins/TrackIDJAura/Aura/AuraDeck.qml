import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Window
import "../Controls"
import "../Flx"
import "../Theme"

// Um deck da Aura, na ordem da DDJ-FLX4. Deck 1, da borda para o meio:
// disco | loop, modos dos pads, 8 pads, KEY / IN / OUT / SYNC, CUE / PLAY |
// pitch. O deck 2 e o espelho exato (o pitch fica sempre do lado do mixer).
// Medidas em pixels de referencia de um deck de 760 x 300 (sx, sy escalam) e
// arredondadas em pixels fisicos, para os dois decks ficarem iguais.
// Tudo liga aos mesmos controles que a FLX4 aciona: os modos dos pads, os
// pads, CUE, PLAY, SYNC, loops, pitch e jog acendem junto com ela.
Rectangle {
    id: root

    required property int deckNumber
    property real sx: 1
    property real sy: 1
    readonly property real s: Math.min(sx, sy)
    readonly property string group: "[Channel" + root.deckNumber + "]"
    readonly property bool leftDeck: root.deckNumber % 2 === 1
    readonly property color accent: Theme.deckAccent(root.deckNumber)
    // VU duplo (esquerdo e direito) do lado do mixer: so quando o mixer esta
    // escondido (EXIBIR > Mixer); com o mixer, vale o medidor dele. Com o
    // VU, o deck tem 800 px de referencia em vez de 760.
    property bool showMeters: false

    readonly property real jogX: 14
    readonly property real jogSize: 272
    readonly property real controlsX: 300
    readonly property real controlsWidth: 400
    readonly property real pitchX: 712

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
    // x de uma parte medida no deck 1; no deck 2, o espelho
    function mx(x, w) {
        return root.leftDeck ? root.px(x) : root.width - root.px(x) - root.px(w);
    }
    function fs(size) {
        return Math.max(8, Math.round(size * root.s));
    }

    // Modo dos pads, o mesmo da controladora (as teclas de modo dela mudam)
    readonly property var padModes: ["hotcue", "padfx1", "beatjump", "sampler",
        "keyboard", "padfx2", "beatloop", "keyshift", "stems", "stemfx"]
    readonly property int padModeIndex: Math.max(0, Math.min(9, Math.round(padModeProxy.value)))

    color: "#000000"
    radius: 6
    border.width: 1
    border.color: "#181818"

    Mixxx.ControlProxy {
        id: padModeProxy

        group: root.group
        key: "controller_pad_mode"
    }
    PadModeFollower {
        group: root.group
        padModeProxy: padModeProxy
    }
    Mixxx.ControlProxy {
        id: loopEnabledProxy

        group: root.group
        key: "loop_enabled"
    }
    Mixxx.ControlProxy {
        id: beatloopSizeProxy

        group: root.group
        key: "beatloop_size"
    }
    Mixxx.ControlProxy {
        id: loopHalveProxy

        group: root.group
        key: "loop_halve"
    }
    Mixxx.ControlProxy {
        id: loopDoubleProxy

        group: root.group
        key: "loop_double"
    }
    Mixxx.ControlProxy {
        id: rateRatioProxy

        group: root.group
        key: "rate_ratio"
    }

    AuraJog {
        x: root.mx(root.jogX, root.jogSize)
        y: root.py(14)
        width: Math.min(root.px(root.jogSize), root.height - 2 * root.py(14))
        height: width
        group: root.group
        accent: root.accent
    }

    Item {
        id: controls

        x: root.mx(root.controlsX, root.controlsWidth)
        y: root.py(12)
        width: root.px(root.controlsWidth)
        height: root.py(276)

        // LOOP  ‹  1  2  4  8  16  ›
        Text {
            renderType: Text.NativeRendering
            x: root.px(0)
            width: root.px(44)
            height: root.py(30)
            verticalAlignment: Text.AlignVCenter
            text: qsTr("LOOP")
            color: "#5e5e5e"
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(11)
            font.letterSpacing: 0.8
        }
        Repeater {
            model: [
                {"double": false, "text": "‹", "x": 48},
                {"double": true, "text": "›", "x": 370}
            ]

            AuraButton {
                id: halfKey

                required property var modelData

                x: root.px(modelData.x)
                width: root.px(30)
                height: root.py(30)
                text: modelData.text
                fontSize: 16 * root.s
                onClicked: {
                    const proxy = modelData.double ? loopDoubleProxy : loopHalveProxy;
                    proxy.value = 1;
                    proxy.value = 0;
                }
            }
        }
        Repeater {
            model: [1, 2, 4, 8, 16]

            AuraButton {
                id: loopCell

                required property var modelData
                required property int index
                readonly property bool current: Math.abs(beatloopSizeProxy.value - modelData) < 0.0001

                x: root.px(82 + index * 57.6)
                width: root.px(53)
                height: root.py(30)
                text: modelData
                accent: loopEnabledProxy.value > 0 && current ? Theme.loopOn : root.accent
                checked: current
                fontSize: 12 * root.s
                onClicked: {
                    loopToggleProxy.value = 1;
                    loopToggleProxy.value = 0;
                }

                Mixxx.ControlProxy {
                    id: loopToggleProxy

                    group: root.group
                    key: "beatloop_" + loopCell.modelData + "_toggle"
                }
            }
        }

        // Modos dos pads da FLX4 (clique direito: o modo com SHIFT)
        Repeater {
            model: [
                {"base": 0, "text": qsTr("HOT CUE"), "shiftText": qsTr("KEYBOARD")},
                {"base": 1, "text": qsTr("PAD FX"), "shiftText": qsTr("PAD FX")},
                {"base": 2, "text": qsTr("BEAT JUMP"), "shiftText": qsTr("BEAT LOOP")},
                {"base": 3, "text": qsTr("SAMPLER"), "shiftText": qsTr("KEY SHIFT")},
                {"base": 8, "text": qsTr("STEMS"), "shiftText": qsTr("STEM FX")}
            ]

            AuraButton {
                id: modeKey

                required property var modelData
                required property int index
                readonly property bool shiftOn: (modelData.base < 4 &&
                        root.padModeIndex === modelData.base + 4 ||
                        modelData.base === 8 && root.padModeIndex === 9)

                // 5 keys in the room of the former 4 (397 px, gap 3)
                x: root.px(index * 79.4)
                y: root.py(38)
                width: root.px(76.4)
                height: root.py(28)
                text: shiftOn ? modelData.shiftText : modelData.text
                accent: root.accent
                checked: root.padModeIndex === modelData.base || shiftOn
                fontSize: 10.5 * root.s

                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.RightButton
                    cursorShape: Qt.PointingHandCursor
                    onClicked: padModeProxy.value = modeKey.modelData.base +
                            (modeKey.modelData.base < 4 ? 4 : (modeKey.modelData.base === 8 && root.padModeIndex === 8 ? 1 : 0))
                }
                onClicked: padModeProxy.value = modelData.base +
                        (modelData.base === 8 && root.padModeIndex === 8 ? 1 : 0)
            }
        }

        // Os 8 pads seguem o modo, como na controladora
        FlxPads {
            x: 0
            y: root.py(72)
            width: parent.width
            height: root.py(128)
            group: root.group
            deckNumber: root.deckNumber
            mode: root.padModes[root.padModeIndex]
            s: root.s
            columns: 4
        }

        Repeater {
            model: [
                {"key": "keylock", "text": qsTr("KEY"), "toggle": true},
                {"key": "loop_in", "text": qsTr("IN"), "toggle": false},
                {"key": "loop_out", "text": qsTr("OUT"), "toggle": false},
                {"key": "sync_enabled", "text": qsTr("SYNC"), "toggle": true}
            ]

            AuraButton {
                required property var modelData
                required property int index

                // A mesma ordem nos dois decks, como na controladora
                x: root.px(index * 100)
                y: root.py(206)
                width: root.px(97)
                height: root.py(28)
                group: root.group
                key: modelData.key
                toggle: modelData.toggle
                text: modelData.text
                accent: root.accent
                fontSize: 11 * root.s
            }
        }
        AuraButton {
            x: 0
            y: root.py(240)
            width: root.px(197)
            height: root.py(36)
            group: root.group
            key: "cue_default"
            displayKey: "cue_indicator"
            text: qsTr("CUE")
            accent: Theme.cueOn
            fontSize: 14 * root.s
        }
        AuraButton {
            x: root.px(200)
            y: root.py(240)
            width: root.px(197)
            height: root.py(36)
            group: root.group
            key: "play"
            displayKey: "play_indicator"
            toggle: true
            text: "▶  ❚❚"
            accent: root.accent
            fontSize: 14 * root.s
        }
    }

    // Pitch, do lado do mixer; o valor em % embaixo
    Item {
        x: root.mx(root.pitchX, 34)
        y: root.py(14)
        width: root.px(34)
        height: root.py(272)

        Text {
            renderType: Text.NativeRendering
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("PITCH")
            color: "#5e5e5e"
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(10)
            font.letterSpacing: 0.6
        }
        PPitchSlider {
            anchors.horizontalCenter: parent.horizontalCenter
            y: root.py(20)
            width: root.px(22)
            height: parent.height - root.py(44)
            group: root.group
        }
        Text {
            renderType: Text.NativeRendering
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            readonly property real percent: (rateRatioProxy.value - 1) * 100
            text: (percent >= 0.005 ? "+" : "") + percent.toFixed(1)
            color: Math.abs(percent) < 0.005 ? "#8a8a8a" : root.accent
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(11)
        }
    }

    // VU duplo do canal, L e R, rente a borda do lado do mixer
    Item {
        visible: root.showMeters
        x: root.mx(758, 30)
        y: root.py(14)
        width: root.px(30)
        height: root.py(272)

        Text {
            renderType: Text.NativeRendering
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("L  R")
            color: "#5e5e5e"
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(10)
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            y: root.py(20)
            spacing: root.px(4)

            Repeater {
                model: ["left", "right"]

                PVuMeter {
                    required property var modelData

                    width: root.px(10)
                    height: root.py(252)
                    group: root.group
                    key: "vu_meter_" + modelData
                    peakKey: "peak_indicator_" + modelData
                    segments: 32
                    classicColors: true
                }
            }
        }
    }

    // Faixa arrastada da biblioteca carrega ao soltar em qualquer ponto do deck
    Mixxx.PlayerDropArea {
        anchors.fill: parent
        group: root.group
    }
}
