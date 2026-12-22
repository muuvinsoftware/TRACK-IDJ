import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../Controls" as SC
import "../Theme"

// The 8 performance pads of a DDJ-FLX4 deck. Their function follows the pad
// mode, the same as the controller mapping:
//   hotcue    hot cues 1-8 (SHIFT or right click: delete)
//   padfx1    the effect chosen for the pad while held (right click:
//             choose the effect); LEVEL/DEPTH of the controller sets
//             how strong it is
//   beatjump  jump back / forward 1, 2, 4 and 8 beats
//   sampler   play samplers 1-8 (deck B: 9-16), load when empty
//             (SHIFT: stop or eject)
//   keyboard  play the selected hot cue transposed by the pad
//             (SHIFT + pad: select the hot cue)
//   padfx2    the same as padfx1
//   beatloop  loops of 1/4 to 32 beats (SHIFT: loop roll of 1/16 to 8
//             beats while the pad is held)
//   keyshift  key up 0 to 7 semitones (SHIFT: down)
// In PAD FX1 mode SHIFT + pad is the slicer: the next phrase (32 beats) cut
// into 8 slices of a bar. SHIFT on screen or on the keyboard while clicking.
Item {
    id: root

    required property string group
    required property int deckNumber
    property string mode: "hotcue"
    // PAD FX2 is the same pad FX as PAD FX1 (the FLX4 maps both alike)
    readonly property bool padFxMode: mode === "padfx1" || mode === "padfx2"
    property bool shift: false
    property real s: 1
    property int keyboardHotcue: 1
    property int columns: 4
    // Posicao de cada pad (x, y, w, h), dada pelo deck para alinhar com os
    // outros botoes; vazia: colunas e filas iguais com o espaco gap
    property var cellRects: []
    function cellRect(i) {
        if (root.cellRects && root.cellRects.length === 8) {
            return root.cellRects[i];
        }
        const rows = Math.ceil(8 / root.columns);
        const col = i % root.columns;
        const row = Math.floor(i / root.columns);
        const x0 = Math.round(col * (root.width + root.gap) / root.columns);
        const x1 = Math.round((col + 1) * (root.width + root.gap) / root.columns) - root.gap;
        const y0 = Math.round(row * (root.height + root.gap) / rows);
        const y1 = Math.round((row + 1) * (root.height + root.gap) / rows) - root.gap;
        return {"x": x0, "y": y0, "w": x1 - x0, "h": y1 - y0};
    }
    // Espaco entre os pads (o mesmo dos outros botoes do deck)
    property real gap: Math.round(3 * root.s)

    readonly property var rollSizes: [0.0625, 0.125, 0.25, 0.5, 1, 2, 4, 8]
    readonly property var rollLabels: ["1/16", "1/8", "1/4", "1/2", "1", "2", "4", "8"]
    readonly property var jumpSizes: [-1, 1, -2, 2, -4, 4, -8, 8]
    readonly property var loopSizes: [0.25, 0.5, 1, 2, 4, 8, 16, 32]
    readonly property var loopLabels: ["1/4", "1/2", "1", "2", "4", "8", "16", "32"]
    readonly property int samplerBase: root.deckNumber % 2 === 1 ? 0 : 8
    // Pad FX: the effect unit of the deck plays the effect of the held pad,
    // the same as the controller mapping
    readonly property string padFxUnit: root.deckNumber % 2 === 1
            ? "[EffectRack1_EffectUnit3]" : "[EffectRack1_EffectUnit4]"
    readonly property string padFxEffect: root.padFxUnit.slice(0, -1) + "_Effect1]"
    // Changes when an effect is chosen for a pad, so the labels follow
    property int padEffectsRevision: 0

    // Short name of the effect chosen for a pad
    function padEffectName(pad) {
        root.padEffectsRevision;
        const effectId = Mixxx.Application.padEffect(pad);
        const model = Mixxx.EffectsManager.visibleEffectsModel;
        for (let row = 1; row < model.rowCount(); row++) {
            const entry = model.get(row);
            if (entry.effectId === effectId) {
                return entry.display;
            }
        }
        return effectId.replace(/^org\.mixxx\.(effects|djpro)\./, "");
    }

    // STEMS mode (pad mode 8): the top row turns VOCAL, DRUMS, BASS and
    // MELODY on or off, the bottom row plays one stem alone (SOLO). Only for
    // tracks the TRACK IDJ stems service already separated (stem_count > 0).
    readonly property bool stemsMode: mode === "stems"
    // STEM FX: the top row puts the chosen effect on one stem, the bottom row
    // chooses the effect; choosing another one changes the stems that have one
    readonly property bool stemFxMode: mode === "stemfx"
    readonly property var stemFxNames: ["ECHO", "ROLL", "FILTER", "REVERB"]
    readonly property var stemFxProxies: [stemFx1, stemFx2, stemFx3, stemFx4]
    readonly property int stemFxSelected: Math.max(1, Math.min(4, Math.round(stemFxSelectProxy.value)))
    function stemFxOf(i) {
        return Math.round(root.stemFxProxies[root.stemOrder[i] - 1].value);
    }
    function pressStemFx(index) {
        if (!root.hasStems) {
            return;
        }
        const i = index % 4;
        if (index < 4) {
            root.stemFxProxies[root.stemOrder[i] - 1].value =
                    root.stemFxOf(i) === root.stemFxSelected ? 0 : root.stemFxSelected;
            return;
        }
        stemFxSelectProxy.value = i + 1;
        for (let k = 0; k < 4; k++) {
            if (root.stemFxOf(k) > 0) {
                root.stemFxProxies[root.stemOrder[k] - 1].value = i + 1;
            }
        }
    }
    // Stems of the cache: 1 drums, 2 bass, 3 other (melody), 4 vocals
    readonly property var stemOrder: [4, 1, 2, 3]
    readonly property var stemNames: ["VOCAL", "DRUMS", "BASS", "MELODY"]
    readonly property var stemColors: ["#22c7e0", "#f0455f", "#f2a516", "#9a5cf0"]
    readonly property bool hasStems: stemCountProxy.value > 0
    // Track without stems yet: where it is in the TRACK IDJ stems service
    readonly property string stemStatusText: {
        switch (Math.round(stemSeparationProxy.value)) {
        case 1:
            return qsTr("NA FILA");
        case 2:
            return Math.round(stemSeparationPctProxy.value) + "%";
        case 3:
            return qsTr("RECARREGUE");
        default:
            return "—";
        }
    }
    readonly property var stemMuteProxies: [stemMute1, stemMute2, stemMute3, stemMute4]
    function stemMuted(i) {
        return root.stemMuteProxies[root.stemOrder[i] - 1].value > 0;
    }
    // SOLO like a mixer: one or more stems at once; while any stem is in
    // solo only the stems in solo play
    readonly property var stemSoloProxies: [stemSolo1, stemSolo2, stemSolo3, stemSolo4]
    function stemSolo(i) {
        return root.stemSoloProxies[root.stemOrder[i] - 1].value > 0;
    }
    readonly property bool anyStemSolo: stemSolo1.value > 0 || stemSolo2.value > 0 ||
            stemSolo3.value > 0 || stemSolo4.value > 0
    // The stem is heard: not muted and not left out by a solo
    function stemPlays(i) {
        return !root.stemMuted(i) && (!root.anyStemSolo || root.stemSolo(i));
    }
    function pressStem(index) {
        if (!root.hasStems) {
            return;
        }
        const i = index % 4;
        if (index < 4) {
            root.setStemMuted(i, !root.stemMuted(i));
        } else {
            root.stemSoloProxies[root.stemOrder[i] - 1].value = root.stemSolo(i) ? 0 : 1;
        }
    }
    function setStemMuted(i, muted) {
        root.stemMuteProxies[root.stemOrder[i] - 1].value = muted ? 1 : 0;
    }
    Mixxx.ControlProxy {
        id: stemCountProxy

        group: root.group
        key: "stem_count"
    }
    Mixxx.ControlProxy {
        id: stemMute1

        group: root.group.slice(0, -1) + "_Stem1]"
        key: "mute"
    }
    Mixxx.ControlProxy {
        id: stemMute2

        group: root.group.slice(0, -1) + "_Stem2]"
        key: "mute"
    }
    Mixxx.ControlProxy {
        id: stemMute3

        group: root.group.slice(0, -1) + "_Stem3]"
        key: "mute"
    }
    Mixxx.ControlProxy {
        id: stemMute4

        group: root.group.slice(0, -1) + "_Stem4]"
        key: "mute"
    }
    Mixxx.ControlProxy {
        id: stemFx1

        group: root.group.slice(0, -1) + "_Stem1]"
        key: "fx"
    }
    Mixxx.ControlProxy {
        id: stemFx2

        group: root.group.slice(0, -1) + "_Stem2]"
        key: "fx"
    }
    Mixxx.ControlProxy {
        id: stemFx3

        group: root.group.slice(0, -1) + "_Stem3]"
        key: "fx"
    }
    Mixxx.ControlProxy {
        id: stemFx4

        group: root.group.slice(0, -1) + "_Stem4]"
        key: "fx"
    }
    Mixxx.ControlProxy {
        id: stemSolo1

        group: root.group.slice(0, -1) + "_Stem1]"
        key: "solo"
    }
    Mixxx.ControlProxy {
        id: stemSolo2

        group: root.group.slice(0, -1) + "_Stem2]"
        key: "solo"
    }
    Mixxx.ControlProxy {
        id: stemSolo3

        group: root.group.slice(0, -1) + "_Stem3]"
        key: "solo"
    }
    Mixxx.ControlProxy {
        id: stemSolo4

        group: root.group.slice(0, -1) + "_Stem4]"
        key: "solo"
    }
    Mixxx.ControlProxy {
        id: stemSeparationProxy

        group: root.group
        key: "stem_separation"
    }
    Mixxx.ControlProxy {
        id: stemSeparationPctProxy

        group: root.group
        key: "stem_separation_pct"
    }
    Mixxx.ControlProxy {
        id: stemFxSelectProxy

        group: root.group
        key: "stem_fx_select"
    }

    readonly property bool slicerOn: slicerEnabledProxy.value > 0

    // Leaving PAD FX1 ends the slicer, the same as the controller mapping
    onModeChanged: {
        if (!root.padFxMode && root.slicerOn) {
            slicerEnabledProxy.value = 0;
        }
    }

    Mixxx.ControlProxy {
        id: slicerEnabledProxy

        group: root.group
        key: "slicer_enabled"
    }
    Mixxx.ControlProxy {
        id: slicerSizeProxy

        group: root.group
        key: "slicer_size"
    }
    Mixxx.ControlProxy {
        id: slicerLoopProxy

        group: root.group
        key: "slicer_loop"
    }

    Connections {
        target: Mixxx.Application
        function onPadEffectsChanged() {
            root.padEffectsRevision++;
        }
    }
    Mixxx.ControlProxy {
        id: padFxLoadProxy

        group: root.padFxEffect
        key: "load_pad_effect"
    }
    Mixxx.ControlProxy {
        id: padFxEnabledProxy

        group: root.padFxEffect
        key: "enabled"
    }
    Mixxx.ControlProxy {
        id: padFxUnitEnabledProxy

        group: root.padFxUnit
        key: "enabled"
    }
    Mixxx.ControlProxy {
        id: padFxRouteProxy

        group: root.padFxUnit
        key: "group_" + root.group + "_enable"
    }
    Mixxx.ControlProxy {
        id: padFxMixProxy

        group: root.padFxUnit
        key: "mix"
    }
    // Strength of the effect (its meta knob), the unit plays it fully wet
    Mixxx.ControlProxy {
        id: padFxMetaProxy

        group: root.padFxEffect
        key: "meta"
    }

    // Effect list of a pad (right click in PAD FX1 mode)
    Menu {
        id: padFxMenu

        property int pad: 1

        Instantiator {
            model: Mixxx.EffectsManager.visibleEffectsModel

            delegate: MenuItem {
                // Roles of the effect list: display (name), effectId
                required property int index
                required property var model

                visible: index > 0
                height: visible ? implicitHeight : 0
                text: model.display
                checkable: true
                checked: root.padEffectsRevision >= 0 &&
                        model.effectId === Mixxx.Application.padEffect(padFxMenu.pad)
                onTriggered: Mixxx.Application.setPadEffect(padFxMenu.pad, model.effectId)
            }
            onObjectAdded: (index, object) => padFxMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => padFxMenu.removeItem(object)
        }
    }

    Item {
        anchors.fill: parent

        Repeater {
            model: 8

            Rectangle {
                id: pad

                required property int index
                readonly property int number: index + 1
                readonly property string samplerGroup: "[Sampler" + (root.samplerBase + number) + "]"

                readonly property color cueColor: hotcueColorProxy.value >= 0
                        ? "#" + Math.round(hotcueColorProxy.value).toString(16).padStart(6, "0")
                        : Theme.flxOrange
                // Pressed on the controller (or with the mouse): the control
                // the pad plays in its mode is held. A quick press (beat
                // jump) still shows a short flash.
                readonly property real heldValue: {
                    switch (root.mode) {
                    case "hotcue":
                        return hotcueActivateProxy.value;
                    case "padfx1":
                    case "padfx2":
                        return root.slicerOn ? sliceActivateProxy.value : 0;
                    case "beatjump":
                        return jumpProxy.value;
                    case "sampler":
                        return samplerStartProxy.value;
                    case "keyboard":
                        return keyboardPlayProxy.value;
                    case "beatloop":
                        return rollProxy.value;
                    default:
                        return 0;
                    }
                }
                property bool flash: false
                readonly property bool pressedLook: mouseArea.pressed || pad.flash || pad.heldValue > 0
                onHeldValueChanged: {
                    if (heldValue > 0) {
                        pad.flash = true;
                        flashTimer.restart();
                    }
                }
                Timer {
                    id: flashTimer

                    interval: 140
                    onTriggered: pad.flash = false
                }
                // STEMS mode: color of the stem when it plays
                readonly property int stemIdx: pad.index % 4
                readonly property bool stemLit: root.hasStems && (pad.index < 4
                        ? root.stemPlays(pad.stemIdx) : root.stemSolo(pad.stemIdx))
                readonly property string stemLabel: pad.index < 4
                        ? root.stemNames[pad.stemIdx] + "\n" + (!root.hasStems ? root.stemStatusText
                                : (root.stemMuted(pad.stemIdx) ? qsTr("MUTE")
                                        : (root.stemPlays(pad.stemIdx) ? qsTr("ON") : "—")))
                        : qsTr("SOLO") + "\n" + root.stemNames[pad.stemIdx]
                // STEM FX mode: the effect of each stem, the effect chosen
                readonly property int stemFxType: root.stemFxOf(pad.stemIdx)
                readonly property bool stemFxLit: root.hasStems && (pad.index < 4
                        ? pad.stemFxType > 0 : root.stemFxSelected === pad.stemIdx + 1)
                readonly property string stemFxLabel: pad.index < 4
                        ? root.stemNames[pad.stemIdx] + "\n" + (!root.hasStems ? root.stemStatusText
                                : (pad.stemFxType > 0 ? root.stemFxNames[pad.stemFxType - 1] : qsTr("FX OFF")))
                        : root.stemFxNames[pad.stemIdx]

                readonly property bool lit: {
                    if (root.stemsMode) {
                        return pad.stemLit;
                    }
                    if (root.stemFxMode) {
                        return pad.stemFxLit;
                    }
                    switch (root.mode) {
                    case "hotcue":
                        return hotcueStatusProxy.value > 0;
                    case "padfx1":
                    case "padfx2":
                        if (root.slicerOn) {
                            return sliceEnabledProxy.value > 0;
                        }
                        return padFxEnabledProxy.value > 0 &&
                                Math.round(padFxLoadProxy.value) === pad.number;
                    case "sampler":
                        return samplerPlayProxy.value > 0;
                    case "keyboard":
                        return pad.number === root.keyboardHotcue && root.shift;
                    case "beatloop":
                        return loopProxy.value > 0 || rollProxy.value > 0;
                    case "keyshift":
                        return Math.round(pitchProxy.value) === (root.shift ? -pad.index : pad.index);
                    default:
                        return false;
                    }
                }
                readonly property color fillColor: {
                    if (root.stemsMode) {
                        return pad.stemLit ? root.stemColors[pad.stemIdx] : Theme.padEmpty;
                    }
                    if (root.stemFxMode) {
                        if (!pad.stemFxLit) {
                            return Theme.padEmpty;
                        }
                        return pad.index < 4 ? root.stemColors[pad.stemIdx] : Theme.flxOrangeDark;
                    }
                    if (root.mode === "hotcue") {
                        return pad.lit ? pad.cueColor : Theme.padEmpty;
                    }
                    if (root.mode === "sampler" && !pad.lit && samplerLoadedProxy.value > 0) {
                        return Theme.flxOrangeDark;
                    }
                    return pad.lit || pad.pressedLook ? Theme.flxOrange : Theme.padEmpty;
                }
                readonly property string label: {
                    if (root.stemsMode) {
                        return pad.stemLabel;
                    }
                    if (root.stemFxMode) {
                        return pad.stemFxLabel;
                    }
                    switch (root.mode) {
                    case "hotcue":
                        // An empty hot cue shows "+", like the reference
                        return pad.lit ? pad.number.toString() : "+";
                    case "padfx1":
                    case "padfx2":
                        return root.slicerOn ? qsTr("SLICE") + " " + pad.number
                                             : root.padEffectName(pad.number).toUpperCase();
                    case "beatjump": {
                        const size = Math.abs(root.jumpSizes[pad.index]);
                        return root.jumpSizes[pad.index] < 0 ? "◀" + size : size + "▶";
                    }
                    case "sampler":
                        return (root.samplerBase + pad.number).toString();
                    case "keyboard":
                        return pad.index === 0 ? "0" : "+" + pad.index;
                    case "beatloop":
                        return rollProxy.value > 0 ? qsTr("ROLL") + " " + root.rollLabels[pad.index]
                                                   : root.loopLabels[pad.index];
                    case "keyshift":
                        return pad.index === 0 ? "0" : (root.shift ? "−" : "+") + pad.index;
                    default:
                        return "";
                    }
                }

                readonly property var cell: root.cellRect(index)
                x: cell.x
                y: cell.y
                width: cell.w
                height: cell.h
                // Flat gray pads without an outline
                radius: Math.round(3 * root.s)
                // Acabamento profissional: leve degrade (luz de cima), sem mudar tamanho
                color: pad.pressedLook && pad.lit ? Qt.lighter(pad.fillColor, 1.35)
                        : (pad.pressedLook && root.mode === "hotcue" ? Theme.flxOrangeDark : pad.fillColor)
                // Contorno fino de 1 px, como nos pads do Serato
                border.width: 1
                border.color: pad.lit ? Qt.lighter(pad.fillColor, 1.2) : Theme.padBorder

                // Relevo 3D do pad: sombra, luz de cima e arestas

                Text {
                    renderType: Text.NativeRendering
                    anchors.centerIn: parent
                    text: pad.label
                    color: !(pad.lit || pad.pressedLook) ? Theme.textFaint
                         : (0.299 * pad.color.r + 0.587 * pad.color.g + 0.114 * pad.color.b) > 0.6 ? "#111111" : "#ffffff"
                    font.family: Theme.fontFamily
                    // Room around the label so it never fills the pad
                    width: parent.width - Math.round(16 * root.s)
                    height: parent.height - Math.round(14 * root.s)
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    // Long effect names in full: two lines and a smaller font if needed
                    fontSizeMode: Text.Fit
                    minimumPixelSize: 6
                    font.pixelSize: Math.max(8, Math.round(10 * root.s))
                    font.bold: false
                    font.letterSpacing: 0.3
                }

                // Hot cues
                Mixxx.ControlProxy {
                    id: hotcueStatusProxy

                    group: root.group
                    key: "hotcue_" + pad.number + "_status"
                }
                Mixxx.ControlProxy {
                    id: hotcueColorProxy

                    group: root.group
                    key: "hotcue_" + pad.number + "_color"
                }
                Mixxx.ControlProxy {
                    id: hotcueActivateProxy

                    group: root.group
                    key: "hotcue_" + pad.number + "_activate"
                }
                Mixxx.ControlProxy {
                    id: hotcueClearProxy

                    group: root.group
                    key: "hotcue_" + pad.number + "_clear"
                }
                // Loop rolls, beat jumps and beat loops
                Mixxx.ControlProxy {
                    id: rollProxy

                    group: root.group
                    key: "beatlooproll_" + root.rollSizes[pad.index] + "_activate"
                }
                Mixxx.ControlProxy {
                    id: sliceActivateProxy

                    group: root.group
                    key: "slicer_" + pad.number + "_activate"
                }
                Mixxx.ControlProxy {
                    id: sliceEnabledProxy

                    group: root.group
                    key: "slicer_" + pad.number + "_enabled"
                }
                Mixxx.ControlProxy {
                    id: jumpProxy

                    group: root.group
                    key: "beatjump_" + Math.abs(root.jumpSizes[pad.index]) +
                            (root.jumpSizes[pad.index] < 0 ? "_backward" : "_forward")
                }
                Mixxx.ControlProxy {
                    id: loopToggleProxy

                    group: root.group
                    key: "beatloop_" + root.loopSizes[pad.index] + "_toggle"
                }
                Mixxx.ControlProxy {
                    id: loopProxy

                    group: root.group
                    key: "beatloop_" + root.loopSizes[pad.index] + "_enabled"
                }
                // Samplers
                Mixxx.ControlProxy {
                    id: samplerPlayProxy

                    group: pad.samplerGroup
                    key: "play"
                }
                Mixxx.ControlProxy {
                    id: samplerLoadedProxy

                    group: pad.samplerGroup
                    key: "track_loaded"
                }
                Mixxx.ControlProxy {
                    id: samplerStartProxy

                    group: pad.samplerGroup
                    key: "cue_gotoandplay"
                }
                Mixxx.ControlProxy {
                    id: samplerStopProxy

                    group: pad.samplerGroup
                    key: "cue_gotoandstop"
                }
                Mixxx.ControlProxy {
                    id: samplerLoadProxy

                    group: pad.samplerGroup
                    key: "LoadSelectedTrack"
                }
                Mixxx.ControlProxy {
                    id: samplerEjectProxy

                    group: pad.samplerGroup
                    key: "eject"
                }
                // Keyboard
                Mixxx.ControlProxy {
                    id: keyboardCueProxy

                    group: root.group
                    key: "pitchplay_cue"
                }
                Mixxx.ControlProxy {
                    id: keyboardPlayProxy

                    group: root.group
                    key: "pitchplay_" + pad.number + "_activate"
                }
                // Key shift
                Mixxx.ControlProxy {
                    id: pitchProxy

                    group: root.group
                    key: "pitch_adjust"
                }

                // What the held pad started, so the release ends the same thing
                property string heldAction: ""

                function press(keyShift) {
                    if (root.stemsMode) {
                        pad.heldAction = "";
                        root.pressStem(pad.index);
                        return;
                    }
                    if (root.stemFxMode) {
                        pad.heldAction = "";
                        root.pressStemFx(pad.index);
                        return;
                    }
                    const shift = root.shift || keyShift;
                    pad.heldAction = "";
                    if (root.padFxMode && shift) {
                        // Slicer: the domain moves along with the track, so
                        // no loop stays behind after the pads
                        if (!root.slicerOn) {
                            slicerLoopProxy.value = 0;
                            slicerSizeProxy.value = 32;
                            slicerEnabledProxy.value = 1;
                        }
                        sliceActivateProxy.value = 1;
                        pad.heldAction = "slice";
                        return;
                    }
                    if (root.mode === "beatloop" && shift) {
                        rollProxy.value = 1;
                        pad.heldAction = "roll";
                        return;
                    }
                    switch (root.mode) {
                    case "hotcue":
                        if (root.shift) {
                            hotcueClearProxy.value = 1;
                            hotcueClearProxy.value = 0;
                        } else {
                            hotcueActivateProxy.value = 1;
                        }
                        break;
                    case "padfx1":
                    case "padfx2":
                        // Route the unit to the deck (also without the controller)
                        padFxRouteProxy.value = 1;
                        padFxUnitEnabledProxy.value = 1;
                        padFxMixProxy.value = 1;
                        {
                            // Keep the strength set with LEVEL/DEPTH; loading
                            // an effect resets its meta knob
                            const strength = padFxMetaProxy.value > 0.05 ? padFxMetaProxy.value : 0.8;
                            padFxLoadProxy.value = pad.number;
                            padFxMetaProxy.value = strength;
                        }
                        padFxEnabledProxy.value = 1;
                        break;
                    case "beatjump":
                        jumpProxy.value = 1;
                        jumpProxy.value = 0;
                        break;
                    case "sampler":
                        if (root.shift) {
                            if (samplerPlayProxy.value > 0) {
                                samplerStopProxy.value = 1;
                                samplerStopProxy.value = 0;
                            } else if (samplerLoadedProxy.value > 0) {
                                samplerEjectProxy.value = 1;
                                samplerEjectProxy.value = 0;
                            }
                        } else if (samplerLoadedProxy.value > 0) {
                            samplerStartProxy.value = 1;
                            samplerStartProxy.value = 0;
                        } else {
                            samplerLoadProxy.value = 1;
                            samplerLoadProxy.value = 0;
                        }
                        break;
                    case "keyboard":
                        if (root.shift) {
                            root.keyboardHotcue = pad.number;
                        } else {
                            keyboardCueProxy.value = root.keyboardHotcue;
                            keyboardPlayProxy.value = 1;
                        }
                        break;
                    case "beatloop":
                        loopToggleProxy.value = 1;
                        loopToggleProxy.value = 0;
                        break;
                    case "keyshift":
                        pitchProxy.value = root.shift ? -pad.index : pad.index;
                        break;
                    }
                }
                function release() {
                    if (pad.heldAction === "roll") {
                        rollProxy.value = 0;
                    } else if (pad.heldAction === "slice") {
                        sliceActivateProxy.value = 0;
                    }
                    if (pad.heldAction !== "") {
                        pad.heldAction = "";
                        return;
                    }
                    switch (root.mode) {
                    case "hotcue":
                        if (!root.shift) {
                            hotcueActivateProxy.value = 0;
                        }
                        break;
                    case "padfx1":
                    case "padfx2":
                        if (Math.round(padFxLoadProxy.value) === pad.number) {
                            padFxEnabledProxy.value = 0;
                        }
                        break;
                    case "keyboard":
                        if (!root.shift) {
                            keyboardPlayProxy.value = 0;
                        }
                        break;
                    }
                }

                MouseArea {
                    id: mouseArea

                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    // Right click (two finger tap on a touchpad) deletes the
                    // hot cue of the pad, in PAD FX1 mode it chooses the
                    // effect of the pad
                    onPressed: function(mouse) {
                        if (mouse.button === Qt.RightButton) {
                            if (root.mode === "hotcue") {
                                hotcueClearProxy.value = 1;
                                hotcueClearProxy.value = 0;
                            } else if (root.padFxMode) {
                                padFxMenu.pad = pad.number;
                                padFxMenu.popup();
                            }
                            return;
                        }
                        pad.press((mouse.modifiers & Qt.ShiftModifier) !== 0);
                    }
                    onReleased: function(mouse) {
                        if (mouse.button === Qt.LeftButton) {
                            pad.release();
                        }
                    }
                    onCanceled: pad.release()
                }
            }
        }
    }
}
