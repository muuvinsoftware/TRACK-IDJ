import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Deck" as Deck
import "../Theme"

// Um deck da TRACK IDJ ONYX, medido na imagem de referencia (deck de 567 x 315
// px numa tela de 1920 x 1080). Acima dele, a barra de ajuste do beatgrid
// do TRACK IDJ. Deck 1, da esquerda para a direita:
//   numero | faixa (titulo, tom, BPM, artista, duracao) | BEAT FX
//   modos dos pads | 8 pads | linhas de loop | tamanhos de loop
//   SYNC CUE PLAY | disco | reverse, ejetar
//   TRIM e medidor do canal
// O deck 2 e o espelho (disco a esquerda, pads a direita), com o numero
// depois da faixa. Todos os botoes usam os controles que a Pioneer DDJ-FLX4
// move: os modos dos pads, CUE, PLAY, SYNC, loops, 4 BEAT/EXIT, CUE/LOOP
// CALL, TRIM, BEAT FX CH SELECT e o jog.
Item {
    id: root

    required property int deckNumber
    property real sx: 1
    property real sy: 1
    property bool showGrid: true
    readonly property real s: Math.min(sx, sy)
    readonly property string group: "[Channel" + root.deckNumber + "]"
    readonly property bool leftDeck: root.deckNumber % 2 === 1
    readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(root.group)
    readonly property Mixxx.Track track: root.player ? root.player.currentTrack : null
    readonly property bool trackLoaded: trackSamplesProxy.value > 0
    readonly property real gridHeight: 26
    readonly property real panelWidth: 567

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
    // x de uma peca medida no deck 1; no deck 2 vira o espelho
    function mx(x, w) {
        return root.leftDeck ? root.px(x) : panel.width - root.px(x) - root.px(w);
    }
    function formatDuration(seconds) {
        const total = Math.max(0, seconds);
        const minutes = Math.floor(total / 60);
        const rest = total - minutes * 60;
        return minutes.toString().padStart(2, "0") + ":" + rest.toFixed(2).padStart(5, "0");
    }
    // Cores do tom (roda Camelot), medidas na referencia: "A" claro e "B"
    // mais escuro
    function keyColor(keyText) {
        const match = /^(\d+)([AB])/.exec(keyText || "");
        if (!match) {
            return Theme.text;
        }
        const colors = ["#2fd28a", "#34c232", "#9bc626", "#eec725", "#f08c2a", "#e8683a",
            "#cf403c", "#da54bf", "#9a6ad8", "#3b67d8", "#24a4d6", "#1fbdb3"];
        const c = colors[(Number(match[1]) - 1) % 12];
        return match[2] === "B" ? Qt.darker(c, 1.45) : c;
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
        id: bpmProxy

        group: root.group
        key: "bpm"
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
        id: repeatProxy

        group: root.group
        key: "repeat"
    }
    Mixxx.ControlProxy {
        id: gridBarProxy

        group: "[Skin]"
        key: "core_show_grid_bar"
    }
    Mixxx.ControlProxy {
        id: pregainProxy

        group: root.group
        key: "pregain"
    }
    Mixxx.ControlProxy {
        id: vuLeftProxy

        group: root.group
        key: "vu_meter_left"
    }
    Mixxx.ControlProxy {
        id: vuRightProxy

        group: root.group
        key: "vu_meter_right"
    }
    // BEAT FX CH SELECT da FLX4: o efeito 1 neste canal
    Mixxx.ControlProxy {
        id: fxAssignProxy

        group: "[EffectRack1_EffectUnit1]"
        key: "group_" + root.group + "_enable"
    }

    // Barra de ajuste do beatgrid do TRACK IDJ, acima do deck
    Deck.GridEditBar {
        visible: root.showGrid
        x: root.px(4)
        width: root.px(root.panelWidth - 8)
        y: 0
        height: root.py(root.gridHeight - 4)
        group: root.group
    }

    Rectangle {
        id: panel

        y: root.showGrid ? root.py(root.gridHeight) : 0
        width: root.px(root.panelWidth)
        height: root.height - y
        radius: 3
        color: Theme.deckBody

        // ---------------- cabecalho da faixa ----------------
        // Numero do deck
        Rectangle {
            x: root.leftDeck ? root.px(4) : root.px(537)
            y: root.py(4)
            width: root.px(26)
            height: root.py(54)
            color: "#000000"

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: root.deckNumber
                color: "#f2f2f2"
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(22 * root.s)
            }
        }
        Rectangle {
            id: header

            x: root.leftDeck ? root.px(32) : root.px(4)
            y: root.py(4)
            width: root.px(503)
            height: root.py(54)
            color: "#000000"
            clip: true

            // Linha 1: bemol (tom), titulo, tom colorido; BPM ou TAP a direita
            OnyxIcon {
                x: root.px(8)
                y: root.py(9)
                width: root.px(14)
                height: root.py(16)
                name: "flat"
                color: "#a0a0a0"
                stroke: 1.4
            }
            Text {
                renderType: Text.NativeRendering
                id: titleText

                x: root.px(26)
                y: root.py(3)
                // O titulo encolhe (com "...") para o tom caber logo depois
                width: Math.max(0, Math.min(implicitWidth, header.width - x - bpmText.implicitWidth
                        - keyText.implicitWidth - root.px(36)))
                text: !root.trackLoaded ? "No track loaded"
                        : (root.track && root.track.title !== "" ? root.track.title : "Untitled")
                color: root.trackLoaded ? "#f2f2f2" : "#6a6a6a"
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(23 * root.s)
            }
            Text {
                renderType: Text.NativeRendering
                id: keyText

                x: titleText.x + titleText.width + root.px(12)
                y: root.py(3)
                // So o codigo Camelot ("4A"), como a referencia
                text: {
                    if (!root.trackLoaded || !root.track) {
                        return "";
                    }
                    const match = /^\s*(\d+[AB])/.exec(root.track.keyText || "");
                    return match ? match[1] : root.track.keyText;
                }
                color: root.keyColor(text)
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(23 * root.s)
            }
            // BPM da faixa; sem faixa (ou clicando) e o TAP
            Text {
                renderType: Text.NativeRendering
                id: bpmText

                anchors.right: parent.right
                anchors.rightMargin: root.px(6)
                y: root.py(3)
                text: root.trackLoaded && bpmProxy.value > 0 ? bpmProxy.value.toFixed(1) : "--"
                color: root.trackLoaded && bpmProxy.value > 0 ? "#f2f2f2" : "#444444"
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(23 * root.s)
            }
            // Linha 2: artista e duracao
            Text {
                renderType: Text.NativeRendering
                x: root.px(8)
                y: root.py(30)
                width: root.px(400)
                text: root.track ? root.track.artist : ""
                color: "#f2f2f2"
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(17 * root.s)
            }
            Row {
                anchors.right: parent.right
                anchors.rightMargin: root.px(6)
                y: root.py(30)
                height: root.py(22)
                spacing: root.px(22)

                Text {
                    renderType: Text.NativeRendering
                    anchors.bottom: parent.bottom
                    text: root.trackLoaded ? root.formatDuration(durationProxy.value) : "00:00.00"
                    color: "#f2f2f2"
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(17 * root.s)
                }
            }
        }
        // BEAT FX CH SELECT da FLX4: o efeito 1 neste canal
        OnyxKey {
            x: root.leftDeck ? root.px(537) : root.px(509)
            y: root.py(4)
            width: root.px(26)
            height: root.py(54)
            icon: "mixer"
            iconScale: 0.78
            checked: fxAssignProxy.value > 0
            onClicked: fxAssignProxy.value = fxAssignProxy.value > 0 ? 0 : 1
        }

        // ---------------- modos dos pads (FLX4) ----------------
        // HOT CUE, PAD FX, BEAT JUMP, SAMPLER, STEMS; botao direito: o modo
        // SHIFT da FLX4 (KEYBOARD, PAD FX 2, BEAT LOOP, KEY SHIFT, STEM FX)
        Repeater {
            model: [
                {"base": 0, "icon": "tag"},
                {"base": 1, "icon": "fx"},
                {"base": 2, "icon": "jump"},
                {"base": 3, "icon": "sampler"},
                {"base": 8, "icon": "stems"}
            ]

            OnyxKey {
                required property var modelData
                required property int index
                readonly property bool baseOn: root.padModeIndex === modelData.base
                readonly property bool shiftOn: modelData.base < 4 && root.padModeIndex === modelData.base + 4 ||
                        modelData.base === 8 && root.padModeIndex === 9

                x: root.mx(4, 25)
                y: root.py(70 + index * 34)
                width: root.px(25)
                height: root.py(31)
                icon: modelData.icon
                iconScale: 0.7
                checked: baseOn || shiftOn
                // Modo SHIFT: azul mais claro
                litColor: shiftOn ? "#2b86c5" : Theme.accent
                textColor: "#d0d0d0"
                onClicked: padModeProxy.value = modelData.base + (modelData.base === 8 && root.padModeIndex === 8 ? 1 : 0)
                onRightClicked: padModeProxy.value = modelData.base < 4 ? modelData.base + 4 : 9
            }
        }

        // ---------------- 8 pads ----------------
        FlxPads {
            x: root.mx(33, 275)
            y: root.py(70)
            width: root.px(275)
            height: root.py(111)
            group: root.group
            deckNumber: root.deckNumber
            mode: root.padModes[root.padModeIndex]
            s: root.s
            columns: 4
        }

        // ---------------- loop manual (LOOP IN, OUT e RELOOP/EXIT da FLX4) ----------------
        Repeater {
            // Uma linha so (o 4 BEAT repetia o "4" dos tamanhos de loop)
            model: [
                {"y": 184, "h": 55, "keys": [
                    {"key": "loop_in", "text": "IN"},
                    {"key": "loop_out", "text": "OUT"},
                    {"key": "reloop_toggle", "text": "RELOOP / EXIT"}]}
            ]

            Rectangle {
                id: slot

                required property var modelData
                required property int index

                x: root.mx(32, 276)
                y: root.py(modelData.y)
                width: root.px(276)
                height: root.py(modelData.h)
                color: "#111111"
                // Linha de cima com contorno azul, como a referencia; acende
                // inteira com o loop ligado
                border.width: 1
                border.color: index === 0 ? (loopEnabledProxy.value > 0 ? "#3d9be0" : "#2b6a9a") : "#111111"

                OnyxIcon {
                    x: root.px(5)
                    anchors.verticalCenter: parent.verticalCenter
                    width: root.px(20)
                    height: width
                    name: "loopsave"
                    color: loopEnabledProxy.value > 0 && slot.index === 0 ? "#3d9be0" : "#5a5a5a"
                    stroke: 1.5
                }
                Row {
                    x: root.px(30)
                    y: 1
                    height: parent.height - 2
                    width: parent.width - x - 1
                    spacing: 1

                    Repeater {
                        model: slot.modelData.keys

                        OnyxKey {
                            required property var modelData

                            width: (parent.width - (slot.modelData.keys.length - 1)) / slot.modelData.keys.length
                            height: parent.height
                            group: root.group
                            key: modelData.key
                            displayKey: modelData.key === "reloop_toggle" ? "loop_enabled" : ""
                            text: modelData.text
                            fontSize: Math.round(12 * root.s)
                            baseColor: "#111111"
                            textColor: "#8a8a8a"
                            litColor: "#1f4f74"
                        }
                    }
                }
            }
        }

        // ---------------- tamanhos de loop e CUE/LOOP CALL ----------------
        Repeater {
            model: [
                {"double": false, "icon": "chevronLeft", "x": 33},
                {"double": true, "icon": "chevronRight", "x": 285}
            ]

            OnyxKey {
                required property var modelData

                x: root.mx(modelData.x, 22)
                y: root.py(249)
                width: root.px(22)
                height: root.py(53)
                icon: modelData.icon
                iconScale: 0.75
                baseColor: "#111111"
                textColor: "#9a9a9a"
                onPressedChanged: {
                    if (modelData.double) {
                        loopDoubleProxy.value = pressed ? 1 : 0;
                    } else {
                        loopHalveProxy.value = pressed ? 1 : 0;
                    }
                }
            }
        }
        Repeater {
            model: [
                {"size": 0.125, "text": "1/8"},
                {"size": 0.25, "text": "1/4"},
                {"size": 0.5, "text": "1/2"},
                {"size": 1, "text": "1"},
                {"size": 2, "text": "2"},
                {"size": 4, "text": "4"},
                {"size": 8, "text": "8"},
                {"size": 16, "text": "16"}
            ]

            OnyxKey {
                required property var modelData
                required property int index
                readonly property bool current: Math.abs(beatloopSizeProxy.value - modelData.size) < 0.0001

                x: root.mx(57 + (index % 4) * 56.5, 53.5)
                y: root.py(249 + Math.floor(index / 4) * 28)
                width: root.px(53.5)
                height: root.py(25)
                group: root.group
                key: "beatloop_" + modelData.size + "_toggle"
                trigger: true
                checked: current && loopEnabledProxy.value > 0
                text: modelData.text
                fontSize: Math.round(14 * root.s)
                baseColor: "#111111"
                textColor: "#e6e6e6"
                outline: current ? "#2b86c5" : "transparent"
            }
        }

        // ---------------- transporte ----------------
        Item {
            id: transport

            // Coluna do meio: 326..516 no deck 1
            x: root.mx(326, 190)
            width: root.px(190)
            y: 0
            height: parent.height

            // BEAT SYNC da FLX4 (liga e desliga)
            OnyxKey {
                x: root.px(0)
                y: root.py(70)
                width: root.px(91)
                height: root.py(23)
                group: root.group
                key: "sync_enabled"
                toggle: true
                text: "SYNC"
                fontSize: Math.round(12 * root.s)
            }
            // CUE da FLX4
            OnyxKey {
                x: root.px(96)
                y: root.py(70)
                width: root.px(28)
                height: root.py(23)
                group: root.group
                key: "cue_default"
                displayKey: "cue_indicator"
                icon: "prev"
                iconScale: 0.62
            }
            // PLAY/PAUSE da FLX4
            OnyxKey {
                id: playKey

                x: root.px(126)
                y: root.py(70)
                width: root.px(64)
                height: root.py(23)
                group: root.group
                key: "play"
                displayKey: "play_indicator"
                toggle: true
                icon: lit ? "pause" : "play"
                iconScale: 0.62
            }
            // Posicao na musica: clique para ir ao ponto
            Rectangle {
                y: root.py(95)
                width: parent.width
                height: root.py(4)
                color: "#111111"

                Rectangle {
                    width: parent.width * Math.max(0, Math.min(1, playPositionProxy.value))
                    height: parent.height
                    color: "#3a3a3a"
                    visible: root.trackLoaded
                }
                MouseArea {
                    anchors.fill: parent
                    anchors.topMargin: -2
                    anchors.bottomMargin: -2
                    cursorShape: Qt.PointingHandCursor
                    onClicked: mouse => {
                        if (root.trackLoaded) {
                            playPositionProxy.value = Math.max(0, Math.min(1, mouse.x / width));
                        }
                    }
                }
            }
            // Quantize (SHIFT + cue de fone na FLX4) e voltar ao inicio
            // parado (SHIFT + CUE na FLX4)
            OnyxKey {
                x: root.leftDeck ? 0 : parent.width - width
                y: root.py(102)
                width: root.px(27)
                height: root.py(26)
                group: root.group
                key: "quantize"
                toggle: true
                text: "Q"
                bold: true
                fontSize: Math.round(14 * root.s)
            }
            OnyxKey {
                x: root.leftDeck ? parent.width - width : 0
                y: root.py(102)
                width: root.px(27)
                height: root.py(26)
                group: root.group
                key: "start_stop"
                icon: "prev"
                iconScale: 0.6
            }
            // Reverse (censor) e ejetar
            OnyxKey {
                x: root.leftDeck ? 0 : parent.width - width
                y: root.py(274)
                width: root.px(27)
                height: root.py(26)
                group: root.group
                key: "reverseroll"
                icon: "censor"
                iconScale: 0.76
            }
            OnyxKey {
                x: root.leftDeck ? parent.width - width : 0
                y: root.py(274)
                width: root.px(27)
                height: root.py(26)
                group: root.group
                key: "eject"
                icon: "eject"
                iconScale: 0.66
            }
            // Disco (jog da FLX4)
            Deck.OnyxPlatter {
                anchors.horizontalCenter: parent.horizontalCenter
                // Do fim da barra de posicao ate o fundo do painel
                y: root.py(201) - height / 2
                width: Math.min(root.px(190), root.py(196))
                height: width
                group: root.group
            }
        }

        // ---------------- TRIM e medidor do canal ----------------
        Item {
            x: root.mx(532, 33)
            width: root.px(33)
            y: 0
            height: parent.height

            // TRIM da FLX4: arco branco; arraste para cima/baixo, duplo
            // clique volta ao meio
            Canvas {
                id: trimArc

                readonly property real p: Math.max(0, Math.min(1, pregainProxy.parameter))

                x: (parent.width - width) / 2
                y: root.py(73)
                width: Math.min(root.px(30), root.py(30))
                height: width
                onPChanged: requestPaint()
                onWidthChanged: requestPaint()
                renderStrategy: Canvas.Immediate
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.reset();
                    const r = width / 2 - 3;
                    ctx.lineWidth = Math.max(3, width * 0.16);
                    ctx.strokeStyle = "#3a3a3a";
                    ctx.beginPath();
                    ctx.arc(width / 2, height / 2, r, Math.PI * 0.75, Math.PI * 2.25);
                    ctx.stroke();
                    ctx.strokeStyle = "#ffffff";
                    ctx.beginPath();
                    ctx.arc(width / 2, height / 2, r, Math.PI * 0.75, Math.PI * (0.75 + 1.5 * p));
                    ctx.stroke();
                }

                MouseArea {
                    property real startY: 0
                    property real startP: 0

                    anchors.fill: parent
                    cursorShape: Qt.SizeVerCursor
                    onPressed: mouse => {
                        startY = mouse.y;
                        startP = pregainProxy.parameter;
                    }
                    onPositionChanged: mouse => {
                        pregainProxy.parameter = Math.max(0, Math.min(1, startP + (startY - mouse.y) / 150));
                    }
                    onDoubleClicked: pregainProxy.value = 1
                    onWheel: wheel => {
                        pregainProxy.parameter = Math.max(0, Math.min(1, pregainProxy.parameter + wheel.angleDelta.y / 120 * 0.02));
                    }
                }
            }
            // Medidor do canal (esquerdo e direito), em tracos
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                y: root.py(113)
                height: root.py(188)
                spacing: root.px(3)

                Repeater {
                    model: [vuLeftProxy, vuRightProxy]

                    Column {
                        id: meter

                        required property var modelData
                        readonly property int count: 30

                        width: root.px(7)
                        height: parent.height
                        spacing: 0

                        Repeater {
                            model: meter.count

                            Item {
                                required property int index
                                // De cima (pico) para baixo
                                readonly property real level: (meter.count - index) / meter.count

                                width: meter.width
                                height: meter.height / meter.count

                                Rectangle {
                                    width: parent.width
                                    height: Math.max(1, parent.height - 3)
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: meter.modelData.value >= parent.level - 0.0001
                                            ? (parent.level > 0.92 ? "#e5302f" : (parent.level > 0.75 ? "#f0c020" : "#2ecc71"))
                                            : "#333333"
                                }
                            }
                        }
                    }
                }
            }
        }

        // Faixa arrastada da biblioteca carrega ao soltar no deck
        Mixxx.PlayerDropArea {
            anchors.fill: parent
            group: root.group
        }
    }
}
