import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Deck" as Deck
import "../Theme"
import "../Waveforms" as Waveforms

// One deck of the FLX-S skin, drawn like the classic two deck screen and
// driven like a DDJ-FLX4 deck. Positions are in reference pixels of a 1920 px
// wide window (sx, sy scale them). Deck 1 from left to right: number, track
// header with the overview, edit keys, jog wheel; below the header: pad mode
// keys, the 8 pads, KEY / SYNC / IN / OUT / CUE / PLAY and the loop sizes.
// Deck 2 has the jog wheel on the left and the lower row mirrored, the same
// as the reference.
//   pad mode keys   HOT CUE, PAD FX, BEAT JUMP, SAMPLER (right click: the
//                   SHIFT mode of the FLX4: KEYBOARD, PAD FX2, BEAT LOOP,
//                   KEY SHIFT); shared with the controller
//   ‹ ›             CUE/LOOP CALL ◀ ▶ (halve / double the loop)
//   1/8 … 16        loop sizes, 4 = 4BEAT/EXIT
Item {
    id: root

    required property int deckNumber
    // FLX-V: the jog wheel can be drawn outside the deck (bigger, next to
    // the level meters), then the deck shows only its controls
    property bool showJog: true
    // FLX-V: vertical scale of the lower row (pad modes, pads, transport,
    // loops), the same as the horizontal one so the keys keep their shape;
    // the header above takes the rest of the height
    property real lowerSy: root.sy
    readonly property real lowerTop: root.py(root.lowerY)
    property real sx: 1
    property real sy: 1
    readonly property real s: Math.min(sx, sy)
    readonly property string group: "[Channel" + root.deckNumber + "]"
    readonly property bool leftDeck: root.deckNumber % 2 === 1
    readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(root.group)
    readonly property Mixxx.Track track: root.player ? root.player.currentTrack : null
    readonly property bool trackLoaded: trackSamplesProxy.value > 0

    // Reference x of each part (deck 1 / deck 2), the deck is 918 x 252
    readonly property real numberX: 4
    readonly property real headerX: 36
    readonly property real headerWidth: 640
        readonly property real jogSize: 224
    // Posicao em pixels de uma parte com x e largura do deck 1: no deck 2 e o
    // espelho exato (mesmas distancias a partir do meio da tela)
    function mx(x, w) {
        return root.leftDeck ? root.px(x) : root.width - root.px(x) - root.px(w);
    }
    // Recuo do medidor de nivel dentro do mixer do meio (igual a SMixer)
    readonly property real vuInset: root.phys((root.phys(32 * root.sx) - root.phys(22 * root.sx)) / 2)
    // Fim dos botoes do deck, do lado do disco
    // (a borda real do ultimo botao, "›", com o mesmo arredondamento)
    readonly property real controlsEnd: root.px(root.controlsX) + root.px(262) + root.px(26)
    readonly property real modesX: 6
    readonly property real padsX: 60
    readonly property real controlsX: 390
    // Header texts (0-44), the overview in its own line (47-68), the beat
    // grid keys (71-94) and the lower row with pad modes, pads and the
    // transport (98-240)
    readonly property real headerHeight: 44
    readonly property real overviewY: 47
    readonly property real overviewHeight: 31
    readonly property real gridY: 81
    readonly property real lowerY: 108
    readonly property real lowerHeight: 142

    // Arredonda em pixels fisicos da tela (com a escala do Windows), para
    // o deck 2 ser o espelho exato do deck 1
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
    function pl(y) {
        return root.phys(y * root.lowerSy);
    }
    function formatTime(seconds) {
        const total = Math.max(0, seconds);
        const minutes = Math.floor(total / 60);
        const rest = total - minutes * 60;
        return minutes.toString().padStart(2, "0") + ":" + rest.toFixed(2).padStart(5, "0");
    }
    // Camelot key colors, a different hue for each number
    function keyColor(keyText) {
        const match = /^(\d+)/.exec(keyText || "");
        if (!match) {
            return Theme.text;
        }
        const number = (Number(match[1]) - 1) % 12;
        return Qt.hsla(((number * 30 + 15) % 360) / 360, 0.95, 0.6, 1);
    }

    // Pad mode of the deck, shared with the controller (its mode keys set it)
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

    // Deck number
    Text {
        renderType: Text.NativeRendering
        x: root.mx(root.numberX, 28)
        width: root.px(28)
        y: 0
        height: root.py(66)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: root.deckNumber
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Math.round(26 * root.s)
    }

    // Track header: title, key and BPM; artist, Repeat and the remaining
    // time. The overview has its own line below, so it never covers a text
    Rectangle {
        id: header

        x: root.mx(root.headerX, root.headerWidth)
        width: root.px(root.headerWidth)
        y: 0
        height: root.py(root.headerHeight)
        color: Theme.display

        // Titulo, artista, tom e Repeat juntos (espacamento da FLX-S),
        // centralizados na altura do cabecalho, mesmo quando ele estica
        readonly property real textTop: Math.round((height - root.pl(root.headerHeight)) / 2)

        Text {
            renderType: Text.NativeRendering
            x: root.px(10)
            y: parent.textTop + root.pl(4)
            width: root.px(440)
            text: !root.trackLoaded ? qsTr("Nenhuma faixa carregada")
                    : (root.track && root.track.title !== "" ? root.track.title : qsTr("Sem título"))
            color: root.trackLoaded ? Theme.text : Theme.textFaint
            elide: Text.ElideRight
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(19 * root.s)
        }
        Text {
            renderType: Text.NativeRendering
            x: root.px(10)
            y: parent.textTop + root.pl(25)
            width: root.px(380)
            text: root.track ? root.track.artist : ""
            color: Theme.textDim
            elide: Text.ElideRight
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(14 * root.s)
        }
        Text {
            renderType: Text.NativeRendering
            // BPM e tempo ficam so no disco
            anchors.right: parent.right
            anchors.rightMargin: root.px(10)
            y: parent.textTop + root.pl(4)
            text: root.trackLoaded && root.track ? root.track.keyText : ""
            color: root.keyColor(text)
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(19 * root.s)
            font.bold: true
        }
        // Repeat, a small word that lights up blue
        Row {
            anchors.right: parent.right
            anchors.rightMargin: root.px(10)
            y: parent.textTop + root.pl(27)
            spacing: root.px(14)

            Text {
                renderType: Text.NativeRendering
                text: qsTr("Repeat")
                color: repeatProxy.value > 0 ? Theme.accentLight : Theme.textDim
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(12 * root.s)

                Mixxx.ControlProxy {
                    id: repeatProxy

                    group: root.group
                    key: "repeat"
                }
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -4
                    cursorShape: Qt.PointingHandCursor
                    onClicked: repeatProxy.value = repeatProxy.value > 0 ? 0 : 1
                }
            }
        }
    }
    // Overview of the whole track, on its own line under the header
    Waveforms.ProOverview {
        x: root.mx(root.headerX, root.headerWidth)
        width: root.px(root.headerWidth)
        y: root.py(root.overviewY)
        height: root.py(root.overviewHeight)
        group: root.group
    }
    // Beat grid keys, always shown like in the stock Mixxx skins: move the
    // grid earlier / later, slower / faster (right click: fine), set it on
    // the play position, match the other deck, halve / double, tap, undo
    // and lock the BPM
    Deck.GridEditBar {
        x: root.mx(root.headerX, root.headerWidth)
        width: root.px(root.headerWidth)
        y: root.py(root.gridY)
        height: root.py(23)
        group: root.group
    }

    // Jog wheel with BPM, tempo, elapsed and remaining time; the FLX4 jog
    // turns it. Quantize, slip and eject are in the DECKS menu.
    Item {
        id: jog

        visible: root.showJog

        // Do fim dos botoes ate o medidor de nivel: o disco fica no meio
        // exato, com o mesmo espaco dos dois lados e nos dois decks
        x: root.leftDeck ? root.controlsEnd : -root.vuInset
        y: root.py(2)
        width: root.width + root.vuInset - root.controlsEnd
        height: root.py(248)

        Deck.Platter {
            anchors.verticalCenter: parent.verticalCenter
            // O disco perde 1 pixel fisico quando a sobra e impar: assim o
            // espaco ate os botoes e ate o medidor e exatamente igual
            width: {
                const d = Math.max(1, Screen.devicePixelRatio);
                const space = Math.round(parent.width * d);
                let size = Math.round(Math.min(root.px(root.jogSize), parent.height) * d);
                if ((space - size) % 2 !== 0) {
                    size -= 1;
                }
                return size / d;
            }
            x: (parent.width - width) / 2
            height: width
            group: root.group
        }
    }

    // Pad mode keys of the FLX4 (right click: the SHIFT mode)
    Column {
        x: root.mx(root.modesX, 48)
        y: root.lowerTop
        spacing: root.pl(4)

        Repeater {
            model: [
                {"base": 0, "text": qsTr("HOT\nCUE"), "shiftText": qsTr("KEY\nBOARD")},
                {"base": 1, "text": qsTr("PAD\nFX"), "shiftText": qsTr("PAD\nFX 2")},
                {"base": 2, "text": qsTr("BEAT\nJUMP"), "shiftText": qsTr("BEAT\nLOOP")},
                {"base": 3, "text": qsTr("SAM\nPLER"), "shiftText": qsTr("KEY\nSHIFT")},
                {"base": 8, "text": qsTr("STEMS"), "shiftText": qsTr("STEM FX")}
            ]

            Rectangle {
                id: modeKey

                required property var modelData
                readonly property bool baseOn: root.padModeIndex === modelData.base
                readonly property bool shiftOn: (modelData.base < 4 && root.padModeIndex === modelData.base + 4 || modelData.base === 8 && root.padModeIndex === 9)

                width: root.px(48)
                height: Math.round((root.lowerHeight * root.lowerSy - 4 * root.pl(4)) / 5)
                radius: Math.round(3 * root.s)
                color: baseOn || shiftOn ? Theme.accent : (modeMouse.containsMouse ? Theme.buttonHover : Theme.keyDark)

                Text {
                    renderType: Text.NativeRendering
                    anchors.centerIn: parent
                    text: modeKey.shiftOn ? modeKey.modelData.shiftText : modeKey.modelData.text
                    horizontalAlignment: Text.AlignHCenter
                    lineHeight: 0.9
                    color: modeKey.baseOn || modeKey.shiftOn ? "white" : Theme.buttonText
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(10 * root.s)
                    font.bold: true
                }
                MouseArea {
                    id: modeMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    cursorShape: Qt.PointingHandCursor
                    onClicked: mouse => {
                        padModeProxy.value = modeKey.modelData.base +
                                (mouse.button === Qt.RightButton && modeKey.modelData.base < 4 ? 4 : (modeKey.modelData.base === 8 && root.padModeIndex === 8 ? 1 : 0));
                    }
                }
            }
        }
    }

    // The 8 pads, they follow the pad mode like the controller
    FlxPads {
        x: root.mx(root.padsX, 320)
        y: root.lowerTop
        width: root.px(320)
        height: root.pl(root.lowerHeight)
        group: root.group
        deckNumber: root.deckNumber
        mode: root.padModes[root.padModeIndex]
        s: root.s
        columns: 4
    }
    // KEY (key lock), SYNC, LOOP IN / OUT; CUE and PLAY; the loop sizes
    Item {
        x: root.leftDeck ? root.px(root.controlsX) : root.width - root.controlsEnd
        y: root.lowerTop
        width: root.px(288)
        height: root.pl(root.lowerHeight)

        PButton {
            x: 0
            width: root.px(64)
            height: root.pl(28)
            group: root.group
            key: "keylock"
            toggle: true
            text: qsTr("KEY")
            fontSize: Math.round(12 * root.s)
        }
        PButton {
            x: root.px(70)
            width: root.px(102)
            height: root.pl(28)
            group: root.group
            key: "sync_enabled"
            toggle: true
            text: qsTr("SYNC")
            fontSize: Math.round(14 * root.s)
        }
        PButton {
            x: root.px(178)
            width: root.px(52)
            height: root.pl(28)
            group: root.group
            key: "loop_in"
            text: qsTr("IN")
            fontSize: Math.round(12 * root.s)
        }
        PButton {
            x: root.px(236)
            width: root.px(52)
            height: root.pl(28)
            group: root.group
            key: "loop_out"
            text: qsTr("OUT")
            fontSize: Math.round(12 * root.s)
        }
        PButton {
            y: root.pl(34)
            width: root.px(141)
            height: root.pl(40)
            group: root.group
            key: "cue_default"
            displayKey: "cue_indicator"
            text: qsTr("CUE")
            fontSize: Math.round(16 * root.s)
            activeColor: Theme.cueOn
        }
        PButton {
            x: root.px(147)
            y: root.pl(34)
            width: root.px(141)
            height: root.pl(40)
            group: root.group
            key: "play"
            displayKey: "play_indicator"
            toggle: true
            text: "▶ ❚❚"
            fontSize: Math.round(16 * root.s)
        }

        // ‹ › halve / double the loop, like CUE/LOOP CALL on the FLX4
        Repeater {
            model: [
                {"double": false, "text": "‹", "x": 0},
                {"double": true, "text": "›", "x": 262}
            ]

            Rectangle {
                id: halfKey

                required property var modelData

                function press(value) {
                    if (modelData.double) {
                        loopDoubleProxy.value = value;
                    } else {
                        loopHalveProxy.value = value;
                    }
                }

                x: root.px(modelData.x)
                y: root.pl(80)
                width: root.px(26)
                height: root.pl(62)
                radius: Math.round(3 * root.s)
                color: halfMouse.pressed ? Theme.buttonHover : Theme.keyDark

                Text {
                    renderType: Text.NativeRendering
                    anchors.centerIn: parent
                    text: halfKey.modelData.text
                    color: Theme.buttonText
                    font.pixelSize: Math.round(22 * root.s)
                }
                MouseArea {
                    id: halfMouse

                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onPressed: halfKey.press(1)
                    onReleased: halfKey.press(0)
                    onCanceled: halfKey.press(0)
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

            Rectangle {
                id: loopCell

                required property var modelData
                required property int index
                readonly property bool current: Math.abs(beatloopSizeProxy.value - modelData.size) < 0.0001
                readonly property bool playing: current && loopEnabledProxy.value > 0

                x: root.px(30 + (index % 4) * 58)
                y: root.pl(80 + Math.floor(index / 4) * 33)
                width: root.px(54)
                height: root.pl(29)
                radius: Math.round(3 * root.s)
                color: playing ? Theme.accentLight : (cellMouse.pressed ? Theme.buttonHover : Theme.keyDark)
                border.width: current && !playing ? 2 : 0
                border.color: Theme.accentLight

                Mixxx.ControlProxy {
                    id: loopToggleProxy

                    group: root.group
                    key: "beatloop_" + loopCell.modelData.size + "_toggle"
                }
                Text {
                    renderType: Text.NativeRendering
                    anchors.centerIn: parent
                    text: loopCell.modelData.text
                    color: loopCell.playing ? "white" : Theme.buttonText
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(15 * root.s)
                }
                MouseArea {
                    id: cellMouse

                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        loopToggleProxy.value = 1;
                        loopToggleProxy.value = 0;
                    }
                }
            }
        }
    }

    // A track dragged from the library loads when dropped anywhere on the
    // deck (clicks still reach the controls)
    Mixxx.PlayerDropArea {
        anchors.fill: parent
        group: root.group
    }
}
