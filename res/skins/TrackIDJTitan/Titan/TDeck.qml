import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Deck" as Deck
import "../Flx" as Flx
import "../Theme"
import "../Waveforms" as Waveforms
import "../../../qml/Effects" as SharedEffects

// One deck of TRACK IDJ TITAN, laid out like the approved mockup and driven like
// a DDJ-FLX4 deck. Deck 1 from left to right: FX + pads, loop column, tempo
// fader, jog wheel; deck 2 is the mirror image (jog wheel next to the mixer
// on both decks). Above: the track header with the overview and the beat
// grid keys.
//   pad mode tabs   HOT CUE, PAD FX, BEAT JUMP, SAMPLER (right click: the
//                   SHIFT mode of the FLX4: KEYBOARD, PAD FX 2, BEAT LOOP,
//                   KEY SHIFT); shared with the controller
//   LOOP ‹ ›        CUE/LOOP CALL ◀ ▶ (halve / double the loop)
//   4 BEAT / EXIT   4 BEAT/EXIT, RELOOP is the reloop of the controller
Item {
    id: root

    required property int deckNumber
    property real sx: 1
    property real sy: 1
    property bool showFx: true
    readonly property real s: Math.min(sx, sy)
    readonly property string group: "[Channel" + root.deckNumber + "]"
    readonly property string fxGroup: "[EffectRack1_EffectUnit" + root.deckNumber + "]"
    readonly property bool leftDeck: root.deckNumber % 2 === 1
    readonly property color deckColor: Theme.deckMarkColor(root.deckNumber)
    readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(root.group)
    readonly property Mixxx.Track track: root.player ? root.player.currentTrack : null
    readonly property bool trackLoaded: trackSamplesProxy.value > 0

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
    // x of a block measured from the outer edge of the deck (deck 2 mirrors)
    function mx(x, w) {
        return root.leftDeck ? x : root.width - x - w;
    }

    // One gap everywhere, the same across and down
    readonly property real gap: root.phys(Math.max(3, 5 * root.s))
    readonly property real btnH: root.py(22)
    readonly property real headerH: root.py(50)
    readonly property real gridH: root.py(22)
    readonly property real ctrlTop: root.headerH + root.gap + root.gridH + root.gap
    readonly property real ctrlH: root.height - root.ctrlTop
    // Control area: the jog wheel is square and takes the whole height; the
    // FX row spans the pads and the loop keys; the pads are square and take
    // the height left under the FX row, the loop keys the width left
    readonly property real jogW: root.ctrlH
    readonly property real pitchW: root.px(26)
    readonly property real leftW: root.width - root.jogW - root.gap
    readonly property real fxW: root.leftW - root.pitchW - root.gap
    readonly property real fxH: root.showFx ? root.py(58) : 0
    readonly property real unitW: root.px(52)
    readonly property real lowTop: root.ctrlTop + (root.showFx ? root.fxH + root.gap : 0)
    readonly property real lowH: root.height - root.lowTop
    readonly property real tabsH: root.btnH
    readonly property real padSize: Math.floor((root.lowH - 4 * root.gap - root.tabsH) / 2)
    readonly property real padsW: 4 * root.padSize + 5 * root.gap
    readonly property real loopW: root.fxW - root.padsW - root.gap
    readonly property real padsX: 0
    readonly property real loopX: root.padsW + root.gap
    readonly property real pitchX: root.fxW + root.gap
    readonly property real jogX: root.pitchX + root.pitchW + root.gap

    // Pad mode of the deck, shared with the controller (its mode keys set it)
    readonly property var padModes: ["hotcue", "padfx1", "beatjump", "sampler",
        "keyboard", "padfx2", "beatloop", "keyshift", "stems", "stemfx"]
    readonly property int padModeIndex: Math.max(0, Math.min(9, Math.round(padModeProxy.value)))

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
        id: trackSamplesProxy

        group: root.group
        key: "track_samples"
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
        id: beatjumpSizeProxy

        group: root.group
        key: "beatjump_size"
    }

    function sizeText(v) {
        if (v <= 0) {
            return "-";
        }
        if (v >= 1) {
            return Math.round(v).toString();
        }
        return "1/" + Math.round(1 / v);
    }

    // ---------------- track header ----------------
    Panel3D {
        id: header

        width: root.width
        height: root.headerH

        // Deck letter
        Rectangle {
            x: root.leftDeck ? 0 : parent.width - width
            width: root.px(28)
            height: parent.height
            radius: 6
            color: "transparent"

            // Thin deck-colored mark on the outer edge, the letter beside it
            Rectangle {
                x: root.leftDeck ? 0 : parent.width - width
                y: root.gap * 2
                width: 3
                height: parent.height - 4 * root.gap
                radius: 1.5
                color: root.deckColor
            }
            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: root.leftDeck ? "A" : "B"
                color: root.deckColor
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(18 * root.s)
                font.bold: true
            }
        }
        Item {
            id: headerBody

            x: root.leftDeck ? root.px(28) : 0
            width: parent.width - root.px(28)
            height: parent.height

            // Cover art
            Rectangle {
                id: cover

                x: root.gap
                anchors.verticalCenter: parent.verticalCenter
                width: parent.height - 2 * root.gap
                height: width
                radius: 4
                color: Theme.button
                clip: true

                Image {
                    anchors.fill: parent
                    source: root.track && root.track.coverArtUrl ? root.track.coverArtUrl : ""
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    visible: status === Image.Ready
                }
            }
            Column {
                x: cover.x + cover.width + root.gap * 1.5
                anchors.verticalCenter: parent.verticalCenter
                width: overview.x - x - root.gap * 2
                spacing: root.py(2)

                // Long titles and artists scroll so they can be read in full
                MarqueeText {
                    width: parent.width
                    text: !root.trackLoaded ? qsTr("No track loaded")
                            : (root.track && root.track.title !== "" ? root.track.title : qsTr("Untitled"))
                    color: root.trackLoaded ? Theme.text : Theme.textFaint
                    pixelSize: Math.round(14 * root.s)
                    bold: true
                }
                MarqueeText {
                    width: parent.width
                    text: root.track ? root.track.artist : ""
                    color: Theme.textDim
                    pixelSize: Math.round(13 * root.s)
                }
            }
            // Overview of the whole track
            Rectangle {
                id: overview

                // Title and artist keep a narrow column; the overview takes
                // the rest of the header up to the BPM keys
                x: cover.x + cover.width + root.gap * 1.5 + root.px(150) + root.gap * 2
                anchors.verticalCenter: parent.verticalCenter
                width: infoKeys.x - x - root.gap * 1.5
                height: parent.height - 2 * root.gap
                radius: Math.round(4 * root.s)
                color: Theme.display
                clip: true

                Waveforms.ProOverview {
                    anchors.fill: parent
                    anchors.margins: 1
                    group: root.group
                }
            }
            // BPM, key and key lock
            Item {
                id: infoKeys

                x: parent.width - width - root.gap
                width: root.px(178)
                height: parent.height

                Row {
                    y: root.gap
                    spacing: root.gap

                    Display3D {
                        width: root.px(70)
                        height: root.btnH
                        text: bpmProxy.value > 0 ? bpmProxy.value.toFixed(2) : "--.--"
                        textColor: root.deckColor
                        fontSize: Math.round(13 * root.s)
                    }
                    Display3D {
                        width: root.px(48)
                        height: root.btnH
                        text: root.trackLoaded && root.track ? (root.track.keyText || "-") : "-"
                        textColor: Theme.keyBadge
                        fontSize: Math.round(13 * root.s)
                    }
                    PButton {
                        width: parent.parent.width - root.px(70) - root.px(48) - 2 * root.gap
                        height: root.btnH
                        group: root.group
                        key: "keylock"
                        toggle: true
                        text: qsTr("KEY")
                        activeColor: root.deckColor
                        fontSize: Math.round(10 * root.s)
                    }
                }
                PButton {
                    y: root.gap + root.btnH + root.py(3)
                    width: root.px(70)
                    height: root.py(17)
                    group: root.group
                    key: "sync_leader"
                    toggle: true
                    text: qsTr("MASTER")
                    activeColor: Theme.gold
                    fontSize: Math.round(9 * root.s)
                }
                PButton {
                    x: parent.width - width
                    y: root.gap + root.btnH + root.py(3)
                    width: root.px(58)
                    height: root.py(17)
                    group: root.group
                    key: "repeat"
                    toggle: true
                    text: qsTr("REPEAT")
                    activeColor: root.deckColor
                    fontSize: Math.round(9 * root.s)
                }
            }
        }
    }

    // ---------------- beat grid keys (the stock TRACK IDJ grid editor) ----------------
    Deck.GridEditBar {
        y: root.headerH + root.gap
        width: root.width
        height: root.gridH
        gap: root.gap
        group: root.group
    }

    // ---------------- FX row (over pads and loop keys) ----------------
    Panel3D {
        id: fxPanel

        visible: root.showFx
        x: root.mx(0, root.fxW)
        y: root.ctrlTop
        width: root.fxW
        height: root.fxH

        Row {
            x: root.gap
            y: root.gap
            spacing: root.gap

            Repeater {
                model: 3

                Item {
                    id: fxSlot

                    required property int index
                    readonly property string slotGroup: "[EffectRack1_EffectUnit" + root.deckNumber + "_Effect" + (index + 1) + "]"

                    width: (fxPanel.width - 5 * root.gap - root.unitW) / 3
                    height: fxPanel.height - 2 * root.gap

                    SharedEffects.EffectSelector {
                        id: selector

                        width: parent.width
                        height: root.btnH
                        slot: Mixxx.EffectsManager.getEffectSlot(root.deckNumber, fxSlot.index + 1)
                        font.pixelSize: Math.round(10 * root.s)

                        background: Rectangle {
                            radius: 4
                            color: Theme.button
                        }
                        indicator: Text {
                            x: selector.width - width - 6
                            anchors.verticalCenter: parent.verticalCenter
                            text: "▾"
                            color: Theme.textDim
                            font.pixelSize: Math.round(10 * root.s)
                        }
                        contentItem: Text {
                            leftPadding: 7
                            rightPadding: 16
                            text: selector.displayText.toUpperCase()
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Math.round(10 * root.s)
                            font.bold: true
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }
                    }
                    PButton {
                        y: root.btnH + root.gap
                        width: (parent.width - root.gap) / 2
                        height: parent.height - root.btnH - root.gap
                        group: fxSlot.slotGroup
                        key: "enabled"
                        toggle: true
                        text: qsTr("ON")
                        activeColor: root.deckColor
                        fontSize: Math.round(10 * root.s)
                    }
                    Item {
                        x: (parent.width + root.gap) / 2
                        y: root.btnH + root.gap
                        width: (parent.width - root.gap) / 2
                        height: parent.height - root.btnH - root.gap

                        PKnob {
                            anchors.centerIn: parent
                            width: Math.min(parent.width, parent.height + 4)
                            height: width
                            group: fxSlot.slotGroup
                            key: "meta"
                            resetParameter: 0
                            arcColor: root.deckColor
                        }
                    }
                }
            }
            // The unit on this deck and its dry/wet
            Item {
                width: root.unitW
                height: fxPanel.height - 2 * root.gap

                PButton {
                    width: parent.width
                    height: root.btnH
                    group: root.fxGroup
                    key: "group_" + root.group + "_enable"
                    toggle: true
                    text: qsTr("FX")
                    activeColor: root.deckColor
                    fontSize: Math.round(10 * root.s)
                }
                Item {
                    y: root.btnH + root.gap
                    width: parent.width
                    height: parent.height - root.btnH - root.gap

                    PKnob {
                        anchors.centerIn: parent
                        width: Math.min(parent.width, parent.height + 4)
                        height: width
                        group: root.fxGroup
                        key: "mix"
                        resetParameter: 1
                        arcColor: root.deckColor
                    }
                }
            }
        }
    }

    // ---------------- square pads ----------------
    Panel3D {
        id: padPanel

        x: root.mx(root.padsX, root.padsW)
        y: root.lowTop
        width: root.padsW
        height: root.lowH

        // Pad mode tabs of the FLX4 (right click: the SHIFT mode)
        Row {
            id: tabs

            x: root.gap
            y: root.gap
            spacing: root.gap

            Repeater {
                model: [
                    {"base": 0, "text": qsTr("HOT CUE"), "shiftText": qsTr("KEYBOARD")},
                    {"base": 1, "text": qsTr("PAD FX"), "shiftText": qsTr("PAD FX 2")},
                    {"base": 2, "text": qsTr("JUMP"), "shiftText": qsTr("BEAT LOOP")},
                    {"base": 3, "text": qsTr("SAMPLER"), "shiftText": qsTr("KEY SHIFT")},
                    {"base": 8, "text": qsTr("STEMS"), "shiftText": qsTr("STEM FX")}
                ]

                Key3D {
                    required property var modelData
                    readonly property bool baseOn: root.padModeIndex === modelData.base
                    readonly property bool shiftOn: (modelData.base < 4 &&
                            root.padModeIndex === modelData.base + 4 ||
                            modelData.base === 8 && root.padModeIndex === 9)

                    // 5 tabs over the width of the 4 pad columns
                    width: (4 * root.padSize - root.gap) / 5
                    height: root.tabsH
                    lit: baseOn || shiftOn
                    litColor: root.deckColor
                    text: shiftOn ? modelData.shiftText : modelData.text
                    fontSize: Math.round(9 * root.s)
                    acceptRight: true
                    onClicked: right => {
                        padModeProxy.value = modelData.base + (right && modelData.base < 4 ? 4 : (modelData.base === 8 && root.padModeIndex === 8 ? 1 : 0));
                    }
                }
            }
        }
        Flx.FlxPads {
            x: root.gap
            y: root.gap + root.tabsH + root.gap
            width: 4 * root.padSize + 3 * root.gap
            height: 2 * root.padSize + root.gap
            gap: root.gap
            group: root.group
            deckNumber: root.deckNumber
            mode: root.padModes[root.padModeIndex]
            s: root.s
            columns: 4
        }
    }

    // ---------------- loop and transport keys, three columns ----------------
    Panel3D {
        id: loopPanel

        x: root.mx(root.loopX, root.loopW)
        y: root.lowTop
        width: root.loopW
        height: root.lowH

        readonly property real colW: (width - 4 * root.gap) / 3
        readonly property real rowH: (height - 6 * root.gap) / 5.4
        function cx(i) {
            return root.gap + i * (colW + root.gap);
        }
        function ry(i) {
            return root.gap + i * (rowH + root.gap);
        }

        // Beat jump
        PButton {
            x: loopPanel.cx(0)
            y: loopPanel.ry(0)
            width: loopPanel.colW
            height: loopPanel.rowH
            group: root.group
            key: "beatjump_backward"
            text: "◀ " + qsTr("JUMP")
            fontSize: Math.round(9 * root.s)
        }
        Display3D {
            x: loopPanel.cx(1)
            y: loopPanel.ry(0)
            width: loopPanel.colW
            height: loopPanel.rowH
            caption: qsTr("JUMP")
            text: root.sizeText(beatjumpSizeProxy.value)
            fontSize: Math.round(13 * root.s)
        }
        PButton {
            x: loopPanel.cx(2)
            y: loopPanel.ry(0)
            width: loopPanel.colW
            height: loopPanel.rowH
            group: root.group
            key: "beatjump_forward"
            text: qsTr("JUMP") + " ▶"
            fontSize: Math.round(9 * root.s)
        }
        // Loop size: CUE/LOOP CALL ◀ ▶ of the FLX4
        PButton {
            x: loopPanel.cx(0)
            y: loopPanel.ry(1)
            width: loopPanel.colW
            height: loopPanel.rowH
            group: root.group
            key: "loop_halve"
            text: "‹ ½"
            fontSize: Math.round(11 * root.s)
        }
        Display3D {
            x: loopPanel.cx(1)
            y: loopPanel.ry(1)
            width: loopPanel.colW
            height: loopPanel.rowH
            caption: qsTr("LOOP")
            text: root.sizeText(beatloopSizeProxy.value)
            textColor: loopEnabledProxy.value > 0 ? Theme.playOn : Theme.text
            fontSize: Math.round(13 * root.s)
        }
        PButton {
            x: loopPanel.cx(2)
            y: loopPanel.ry(1)
            width: loopPanel.colW
            height: loopPanel.rowH
            group: root.group
            key: "loop_double"
            text: "×2 ›"
            fontSize: Math.round(11 * root.s)
        }
        Repeater {
            model: [
                {"row": 2, "col": 0, "key": "loop_in", "text": qsTr("IN"), "toggle": false},
                {"row": 2, "col": 1, "key": "loop_out", "text": qsTr("OUT"), "toggle": false},
                {"row": 2, "col": 2, "key": "reloop_toggle", "text": qsTr("RELOOP"), "toggle": false},
                {"row": 3, "col": 0, "key": "beatloop_4_toggle", "text": qsTr("4 BEAT"), "toggle": false},
                {"row": 3, "col": 1, "key": "slip_enabled", "text": qsTr("SLIP"), "toggle": true},
                {"row": 3, "col": 2, "key": "quantize", "text": qsTr("QUANT"), "toggle": true}
            ]

            PButton {
                required property var modelData

                x: loopPanel.cx(modelData.col)
                y: loopPanel.ry(modelData.row)
                width: loopPanel.colW
                height: loopPanel.rowH
                group: root.group
                key: modelData.key
                toggle: modelData.toggle
                text: modelData.text
                activeColor: root.deckColor
                fontSize: Math.round(10 * root.s)
            }
        }
        // Transport: CUE, PLAY, SYNC (taller, like the controller)
        PButton {
            x: loopPanel.cx(0)
            y: loopPanel.ry(4)
            width: loopPanel.colW
            height: loopPanel.height - y - root.gap
            group: root.group
            key: "cue_default"
            displayKey: "cue_indicator"
            text: qsTr("CUE")
            activeColor: Theme.cueOn
            fontSize: Math.round(13 * root.s)
        }
        PButton {
            x: loopPanel.cx(1)
            y: loopPanel.ry(4)
            width: loopPanel.colW
            height: loopPanel.height - y - root.gap
            group: root.group
            key: "play"
            displayKey: "play_indicator"
            toggle: true
            text: "▶ ❚❚"
            activeColor: Theme.playOn
            fontSize: Math.round(13 * root.s)
        }
        PButton {
            x: loopPanel.cx(2)
            y: loopPanel.ry(4)
            width: loopPanel.colW
            height: loopPanel.height - y - root.gap
            group: root.group
            key: "sync_enabled"
            rightClickKey: "sync_leader"
            toggle: true
            text: qsTr("SYNC")
            activeColor: root.deckColor
            fontSize: Math.round(13 * root.s)
        }
    }

    // ---------------- tempo fader ----------------
    Panel3D {
        x: root.mx(root.pitchX, root.pitchW)
        y: root.ctrlTop
        width: root.pitchW
        height: root.ctrlH

        PPitchSlider {
            anchors.fill: parent
            anchors.topMargin: root.gap * 1.5
            anchors.bottomMargin: root.gap * 1.5
            group: root.group
        }
    }

    // ---------------- jog wheel, the whole height ----------------
    Panel3D {
        id: jogPanel

        x: root.mx(root.jogX, root.jogW)
        y: root.ctrlTop
        width: root.jogW
        height: root.ctrlH

        Deck.Platter {
            readonly property real size: 2 * Math.floor((Math.min(jogPanel.width, jogPanel.height) - 2 * root.gap) / 2)

            x: Math.round((jogPanel.width - size) / 2)
            y: Math.round((jogPanel.height - size) / 2)
            width: size
            height: size
            group: root.group
        }
    }

    // A track dragged from the library loads when dropped anywhere on the
    // deck (clicks still reach the controls)
    Mixxx.PlayerDropArea {
        anchors.fill: parent
        group: root.group
    }
}
