import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Theme"
import "../Waveforms" as Waveforms

// Um deck da TRACK IDJ CORE, medido na imagem aprovada (386 x 92 px, na escala
// da imagem). Deck 1, da esquerda para a direita:
//   numero | cabecalho (titulo, artista, Editar Grid, tempo restante, ±range
//   e pitch, visao geral embaixo) | lapis (quantize)
//   modos dos pads | 8 pads | SYNC, CUE PLAY e o loop < AUTO 4 LOOP >
// No deck 2 o cabecalho fica a esquerda com o lapis e o numero a direita, e
// os pads e o transporte trocam de lado. Tudo segue a Pioneer DDJ-FLX4:
// modos dos pads (HOT CUE, PAD FX, BEAT JUMP, SAMPLER e os modos com SHIFT,
// STEMS e STEM FX), SYNC, CUE, PLAY, 4 BEAT/EXIT, RELOOP e CUE/LOOP CALL.
Item {
    id: root

    required property int deckNumber
    property real sx: 1
    property real sy: 1
    readonly property real s: Math.min(sx, sy)
    readonly property string group: "[Channel" + root.deckNumber + "]"
    readonly property bool leftDeck: root.deckNumber % 2 === 1
    readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(root.group)
    readonly property Mixxx.Track track: root.player ? root.player.currentTrack : null
    readonly property bool trackLoaded: trackSamplesProxy.value > 0
    readonly property real deckWidth: 386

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
    function fs(size) {
        return Math.max(7, Math.round(size * root.s));
    }
    // x de uma peca medida no deck 1; no deck 2 vira o espelho
    function mx(x, w) {
        return root.leftDeck ? root.px(x) : root.width - root.px(x) - root.px(w);
    }
    // Tempo restante como no layout: -06:09.9
    function formatRemaining(seconds) {
        const total = Math.max(0, seconds);
        const minutes = Math.floor(total / 60);
        const rest = total - minutes * 60;
        return "-" + minutes.toString().padStart(2, "0") + ":" + rest.toFixed(1).padStart(4, "0");
    }

    readonly property var padModes: ["hotcue", "padfx1", "beatjump", "sampler",
        "keyboard", "padfx2", "beatloop", "keyshift", "stems", "stemfx"]
    readonly property int padModeIndex: Math.max(0, Math.min(9, Math.round(padModeProxy.value)))

    Mixxx.ControlProxy {
        id: padModeProxy

        group: root.group
        key: "controller_pad_mode"
    }
    Mixxx.ControlProxy {
        id: trackSamplesProxy

        group: root.group
        key: "track_samples"
    }
    Mixxx.ControlProxy {
        id: durationProxy

        group: root.group
        key: "duration"
    }
    Mixxx.ControlProxy {
        id: playPositionProxy

        group: root.group
        key: "playposition"
    }
    Mixxx.ControlProxy {
        id: rateRatioProxy

        group: root.group
        key: "rate_ratio"
    }
    Mixxx.ControlProxy {
        id: bpmProxy

        group: root.group
        key: "bpm"
    }
    Mixxx.ControlProxy {
        id: fileBpmProxy

        group: root.group
        key: "file_bpm"
    }
    Mixxx.ControlProxy {
        id: keyProxy

        group: root.group
        key: "key"
    }
    Mixxx.ControlProxy {
        id: fileKeyProxy

        group: root.group
        key: "file_key"
    }
    Mixxx.ControlProxy {
        id: rateRangeProxy

        group: root.group
        key: "rateRange"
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
        id: syncProxy

        group: root.group
        key: "sync_enabled"
    }
    Mixxx.ControlProxy {
        id: gridBarProxy

        group: "[Skin]"
        key: "core_show_grid_bar"
    }

    // Corpo do deck
    Rectangle {
        anchors.fill: parent
        radius: 2
        color: Theme.deckBody
    }

    // ---------------- cabecalho ----------------
    // Numero do deck: a esquerda no deck 1, a direita no deck 2
    Rectangle {
        x: root.leftDeck ? root.px(4) : root.px(371)
        y: root.py(3)
        width: root.px(13)
        height: root.py(42)
        color: "#000000"

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            text: root.deckNumber
            color: "#e6e6e6"
font.family: "Open Sans"
            font.pixelSize: root.fs(9)
            font.weight: Font.DemiBold
        }
    }
    Rectangle {
        id: header

        x: root.leftDeck ? root.px(19) : root.px(1)
        y: root.py(3)
        width: root.px(350)
        height: root.py(42)
        color: "#000000"
        clip: true

        // Linha 1: bemol e titulo
        OnyxIcon {
            x: root.px(4)
            y: root.py(3)
            width: root.px(6)
            height: root.py(7)
            name: "flat"
            color: "#9a9a9a"
            stroke: 1.2
        }
        Text {
            renderType: Text.NativeRendering
            x: root.px(12)
            y: root.py(1.6)
            // Termina antes do tempo: nunca passa por baixo dele
            width: infoBlock.x - x - root.px(8)
            text: !root.trackLoaded ? "No track loaded"
                    : (root.track && root.track.title !== "" ? root.track.title : "Untitled")
            color: root.trackLoaded ? "#e6e6e6" : "#5a5a5a"
            elide: Text.ElideRight
            font.family: "Open Sans"
            font.pixelSize: root.fs(8)
            font.weight: Font.DemiBold
        }
        // Linha 2: artista
        Text {
            renderType: Text.NativeRendering
            x: root.px(12)
            y: root.py(11.4)
            width: infoBlock.x - x - root.px(8)
            text: root.track ? root.track.artist : ""
            color: "#9a9a9a"
            elide: Text.ElideRight
            font.family: "Open Sans"
            font.pixelSize: root.fs(6.5)
        }
        // Tempo restante, grande (com folga para a coluna do pitch)
        Text {
            id: timeText

            renderType: Text.NativeRendering
            anchors.right: parent.right
            anchors.rightMargin: root.px(30)
            y: root.py(4.2)
            horizontalAlignment: Text.AlignRight
            text: root.trackLoaded ? root.formatRemaining(durationProxy.value * (1 - playPositionProxy.value)) : "00:00.0"
            color: root.trackLoaded ? "#e6e6e6" : "#5a5a5a"
            font.family: "Open Sans"
            font.pixelSize: root.fs(10.5)
            font.weight: Font.DemiBold
            // Numeros de largura fixa: o tempo nao treme ao correr
            font.features: { "tnum": 1 }
        }
        // BPM e tom (KEY) da musica. Quando o pitch muda o BPM ou o tom,
        // o valor atual fica laranja e o original aparece antes, apagado
        Item {
            id: infoBlock

            readonly property real fileBpm: fileBpmProxy.value
            readonly property real bpm: bpmProxy.value
            readonly property bool bpmChanged: root.trackLoaded && fileBpm > 0
                    && Math.abs(bpm - fileBpm) >= 0.05
            readonly property bool keyChanged: root.trackLoaded && fileKeyProxy.value > 0
                    && Math.round(keyProxy.value) !== Math.round(fileKeyProxy.value)

            function keyName(value) {
                if (!(value > 0)) {
                    return "—";
                }
                // Only the short notation (11A), as in the reference
                return Mixxx.KeyUtils.keyToString(value).split(" ")[0];
            }

            anchors.right: timeText.left
            anchors.rightMargin: root.px(10)
            y: 0
            width: Math.max(bpmRow.width, keyRow.width)
            height: root.py(20)
            visible: root.trackLoaded

            Row {
                id: bpmRow

                anchors.right: parent.right
                y: root.py(1.6)
                spacing: root.px(3)

                Text {
                    renderType: Text.NativeRendering
                    anchors.baseline: bpmValue.baseline
                    visible: infoBlock.bpmChanged
                    text: infoBlock.fileBpm.toFixed(1) + " ›"
                    color: "#6a6a6a"
                    font.family: "Open Sans"
                    font.pixelSize: root.fs(6)
                    font.features: { "tnum": 1 }
                }
                Text {
                    id: bpmValue

                    renderType: Text.NativeRendering
                    text: infoBlock.bpm > 0 ? infoBlock.bpm.toFixed(1) : "—"
                    color: infoBlock.bpmChanged ? "#ff9f1a" : "#e6e6e6"
                    font.family: "Open Sans"
                    font.pixelSize: root.fs(8)
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
                Text {
                    renderType: Text.NativeRendering
                    anchors.baseline: bpmValue.baseline
                    text: "BPM"
                    color: "#6a6a6a"
                    font.family: "Open Sans"
                    font.pixelSize: root.fs(5)
                }
            }
            Row {
                id: keyRow

                anchors.right: parent.right
                y: root.py(11.4)
                spacing: root.px(3)

                Text {
                    renderType: Text.NativeRendering
                    anchors.baseline: keyValue.baseline
                    visible: infoBlock.keyChanged
                    text: infoBlock.keyName(fileKeyProxy.value) + " ›"
                    color: "#6a6a6a"
                    font.family: "Open Sans"
                    font.pixelSize: root.fs(6)
                }
                Text {
                    id: keyValue

                    renderType: Text.NativeRendering
                    text: infoBlock.keyName(keyProxy.value)
                    color: infoBlock.keyChanged ? "#ff9f1a" : "#bdbdbd"
                    font.family: "Open Sans"
                    font.pixelSize: root.fs(6.5)
                    font.weight: Font.DemiBold
                }
                Text {
                    renderType: Text.NativeRendering
                    anchors.baseline: keyValue.baseline
                    text: "KEY"
                    color: "#6a6a6a"
                    font.family: "Open Sans"
                    font.pixelSize: root.fs(5)
                }
            }
        }
        // Faixa do pitch (±8) e o pitch (+0.00)
        Text {
            renderType: Text.NativeRendering
            anchors.right: parent.right
            anchors.rightMargin: root.px(3)
            y: root.py(2.4)
            text: "±" + Math.round(rateRangeProxy.value * 100)
            color: "#6a6a6a"
            font.family: "Open Sans"
            font.pixelSize: root.fs(5)
        }
        Text {
            renderType: Text.NativeRendering
            anchors.right: parent.right
            anchors.rightMargin: root.px(3)
            y: root.py(11.6)
            text: {
                const pct = (rateRatioProxy.value - 1) * 100;
                return (pct >= 0 ? "+" : "") + pct.toFixed(2);
            }
            color: "#8a8a8a"
            font.family: "Open Sans"
            font.pixelSize: root.fs(5.5)
            font.features: { "tnum": 1 }
        }
        // Visao geral da musica, fina, embaixo do cabecalho
        Waveforms.ProOverview {
            x: 0
            y: root.py(21)
            width: parent.width
            height: parent.height - y
            group: root.group
        }
    }
    // Lapis: quantize (SHIFT + cue de fone na FLX4)
    OnyxKey {
        x: root.leftDeck ? root.px(371) : root.px(354)
        y: root.py(3)
        width: root.px(13)
        height: root.py(42)
        group: root.group
        key: "quantize"
        toggle: true
        text: "Q"
        fontSize: root.fs(8)
        baseColor: Theme.button
        textColor: "#bdbdbd"
    }
    // ---------------- modos dos pads (FLX4) ----------------
    // 1: HOT CUE (botao direito: KEYBOARD)
    // 2: SAMPLER; tocar de novo passa para STEMS e STEM FX, como o SAMPLER
    //    da FLX4 (botao direito: KEY SHIFT)
    // 3: PAD FX e BEAT JUMP, alternando (botao direito: PAD FX 2 e BEAT LOOP)
    Repeater {
        model: [
            {"icon": "tag", "modes": [0, 4]},
            {"icon": "sampler", "modes": [3, 7, 8, 9]},
            {"icon": "", "modes": [1, 2, 5, 6]}
        ]

        OnyxKey {
            id: modeKey

            required property var modelData
            required property int index
            readonly property bool on: modelData.modes.indexOf(root.padModeIndex) >= 0

            x: root.mx(4, 13)
            y: root.py(50 + index * 17)
            width: root.px(13)
            height: root.py(15)
            icon: modelData.icon !== "" ? modelData.icon
                    : (root.padModeIndex === 1 || root.padModeIndex === 5 ? "fx"
                    : root.padModeIndex === 2 ? "jump" : root.padModeIndex === 6 ? "loop" : "")
            iconScale: 0.72
            checked: on
            baseColor: Theme.button
            textColor: on ? "#ffffff" : "#8a8a8a"
            onClicked: {
                const m = root.padModeIndex;
                if (index === 0) {
                    padModeProxy.value = 0;
                } else if (index === 1) {
                    padModeProxy.value = m === 3 ? 8 : (m === 8 ? 9 : 3);
                } else {
                    padModeProxy.value = m === 1 ? 2 : 1;
                }
            }
            onRightClicked: {
                const m = root.padModeIndex;
                if (index === 0) {
                    padModeProxy.value = 4;
                } else if (index === 1) {
                    padModeProxy.value = 7;
                } else {
                    padModeProxy.value = m === 5 ? 6 : 5;
                }
            }

            // Circulo do terceiro botao quando nenhum desses modos esta ligado
            Rectangle {
                visible: modeKey.icon === ""
                anchors.centerIn: parent
                width: Math.min(parent.width, parent.height) * 0.5
                height: width
                radius: width / 2
                color: "transparent"
                border.width: Math.max(1, root.s)
                border.color: "#5a5a5a"
            }
        }
    }

    // ---------------- 8 pads ----------------
    FlxPads {
        x: root.mx(19, 201)
        y: root.py(49)
        width: root.px(201)
        height: root.py(52)
        group: root.group
        deckNumber: root.deckNumber
        mode: root.padModes[root.padModeIndex]
        // Escala menor: com a da skin (1,9x) a margem dos pads apertava o
        // texto ate 6 px
        s: root.s / 1.6
        columns: 4
    }

    // ---------------- transporte e loop ----------------
    Item {
        x: root.mx(225, 159)
        width: root.px(159)
        y: 0
        height: parent.height

        // SYNC (BEAT SYNC da FLX4) liga e desliga
        OnyxKey {
            x: 0
            y: root.py(50)
            width: root.px(61)
            height: root.py(14)
            group: root.group
            key: "sync_enabled"
            toggle: true
            text: "SYNC"
            fontSize: root.fs(6)
            baseColor: Theme.button
            textColor: "#d0d0d0"
        }
        // CUE da FLX4
        OnyxKey {
            x: root.px(91)
            y: root.py(50)
            width: root.px(18)
            height: root.py(14)
            group: root.group
            key: "cue_default"
            displayKey: "cue_indicator"
            icon: "prev"
            iconScale: 0.6
            baseColor: Theme.button
            textColor: "#d0d0d0"
        }
        // PLAY/PAUSE da FLX4: verde tocando, como no layout
        OnyxKey {
            x: root.px(111)
            y: root.py(50)
            width: root.px(48)
            height: root.py(14)
            group: root.group
            key: "play"
            displayKey: "play_indicator"
            toggle: true
            icon: "play"
            iconScale: 0.6
            baseColor: Theme.button
            textColor: "#d0d0d0"
        }

        // < metade do loop (CUE/LOOP CALL ◀ com loop na FLX4)
        OnyxKey {
            x: 0
            y: root.py(77)
            width: root.px(21)
            height: root.py(24)
            icon: "chevronLeft"
            iconScale: 0.55
            baseColor: Theme.button
            textColor: "#d0d0d0"
            onPressedChanged: loopHalveProxy.value = pressed ? 1 : 0
        }
        // AUTO 4 LOOP
        Rectangle {
            x: root.px(24)
            y: root.py(77)
            width: root.px(111)
            height: root.py(24)
            color: "#000000"

            // AUTO: loop automatico do tamanho (4 BEAT/EXIT da FLX4)
            OnyxKey {
                x: 0
                width: root.px(36)
                height: parent.height
                group: root.group
                key: "beatloop_activate"
                displayKey: "loop_enabled"
                text: "AUTO"
                fontSize: root.fs(5.5)
                baseColor: Theme.button
                textColor: loopEnabledProxy.value > 0 ? "#ffffff" : "#8a8a8a"
                litColor: Theme.accent
            }
            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: {
                    const v = beatloopSizeProxy.value;
                    if (v >= 1) {
                        return Math.round(v).toString();
                    }
                    return "1/" + Math.round(1 / Math.max(0.03125, v));
                }
                color: "#e6e6e6"
                font.family: Theme.fontFamily
                font.pixelSize: root.fs(13)
            }
            // LOOP: sai do loop e volta para ele (RELOOP/EXIT da FLX4)
            OnyxKey {
                anchors.right: parent.right
                width: root.px(36)
                height: parent.height
                group: root.group
                key: "reloop_toggle"
                text: "LOOP"
                fontSize: root.fs(5.5)
                baseColor: Theme.button
                textColor: "#8a8a8a"
            }
        }
        // > dobro do loop (CUE/LOOP CALL ▶ com loop na FLX4)
        OnyxKey {
            x: root.px(137)
            y: root.py(77)
            width: root.px(22)
            height: root.py(24)
            icon: "chevronRight"
            iconScale: 0.55
            baseColor: Theme.button
            textColor: "#d0d0d0"
            onPressedChanged: loopDoubleProxy.value = pressed ? 1 : 0
        }
    }

    // Faixa arrastada da biblioteca carrega ao soltar no deck
    Mixxx.PlayerDropArea {
        anchors.fill: parent
        group: root.group
    }
}
