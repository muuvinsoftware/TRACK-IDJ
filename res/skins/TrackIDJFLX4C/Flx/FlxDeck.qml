import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Layouts
import "../Controls"
import "../Deck" as Deck
import "../Theme"

// One deck of the DDJ-FLX4, the same for A and B:
//   IN | OUT | 4 BEAT/EXIT | CUE/LOOP CALL ◀ ▶ | BEAT SYNC (MASTER)
//   jog wheel (the platter with the track info)  | TEMPO
//   SHIFT | HOT CUE | PAD FX1 | BEAT JUMP | SAMPLER
//   CUE   | 8 pads
//   PLAY  |
// The small gray labels are the functions with SHIFT. SHIFT latches (click
// it again to release), so the mouse can reach the SHIFT functions.
Rectangle {
    id: root

    required property int deckNumber
    property real s: 1
    readonly property string group: "[Channel" + root.deckNumber + "]"
    readonly property color accent: Theme.deckAccent(root.deckNumber)
    property bool shift: false
    // Pad mode of the deck, shared with the controller (its mode keys set it)
    readonly property var padModes: ["hotcue", "padfx1", "beatjump", "sampler",
        "keyboard", "padfx2", "beatloop", "keyshift", "stems", "stemfx"]
    readonly property string padMode: root.padModes[Math.max(0,
            Math.min(9, Math.round(padModeProxy.value)))]
    function setPadMode(mode) {
        padModeProxy.value = Math.max(0, root.padModes.indexOf(mode));
    }

    Mixxx.ControlProxy {
        id: padModeProxy

        group: root.group
        key: "controller_pad_mode"
    }

    // A deck much wider than high (no mixer) puts the jog wheel on the left
    // over the whole height and the keys and pads on its right, so the jog
    // wheel is as large as possible
    readonly property bool wide: root.width > root.height * 2.1
    // Without the mixer the jog wheel is a bit smaller than the deck height
    readonly property real wideJogScale: 0.82
    readonly property real keyHeight: Math.round(26 * root.s)
    readonly property real columnGap: Math.round(6 * root.s)
    // Title bar on top: deck letter, title and artist of the loaded track
    readonly property real titleBarHeight: Math.round(38 * root.s)
    // Height left for the controls under the title bar
    readonly property real contentHeight: root.height - root.titleBarHeight - Math.round(20 * root.s)
    readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(root.group)
    readonly property Mixxx.Track track: root.player ? root.player.currentTrack : null
    // An empty deck still has a track object, without samples
    readonly property bool trackLoaded: trackSamplesProxy.value > 0
    readonly property real widePadHeight: Math.max(Math.round(82 * root.s),
            root.contentHeight - topRow.implicitHeight -
            toolRow.implicitHeight - modeGrid.implicitHeight - 4 * Math.round(8 * root.s))
    // CUE and PLAY/PAUSE grow with the pads, like on the hardware
    readonly property real bigKeySize: Math.max(Math.round(34 * root.s),
            Math.min(Math.round(60 * root.s), (padSection.height - Math.round(6 * root.s)) / 2))
    // Width of the left column: SHIFT, CUE and PLAY line up in it
    readonly property real sideColumn: Math.round(50 * root.s)

    color: Theme.flxBody
    // Acabamento profissional: painel com leve volume (luz de cima)
    gradient: Gradient {
        GradientStop {
            position: 0.0
            color: Qt.lighter(root.color, 1.07)
        }
        GradientStop {
            position: 1.0
            color: root.color
        }
    }
    radius: Math.round(8 * root.s)

    // Deck state
    Mixxx.ControlProxy {
        id: loopEnabledProxy

        group: root.group
        key: "loop_enabled"
    }
    Mixxx.ControlProxy {
        id: syncProxy

        group: root.group
        key: "sync_enabled"
    }
    Mixxx.ControlProxy {
        id: syncLeaderProxy

        group: root.group
        key: "sync_leader"
    }
    Mixxx.ControlProxy {
        id: rateRangeProxy

        group: root.group
        key: "rateRange"
    }
    Mixxx.ControlProxy {
        id: cueIndicatorProxy

        group: root.group
        key: "cue_indicator"
    }
    Mixxx.ControlProxy {
        id: playIndicatorProxy

        group: root.group
        key: "play_indicator"
    }
    Mixxx.ControlProxy {
        id: playProxy

        group: root.group
        key: "play"
    }
    Mixxx.ControlProxy {
        id: playPositionProxy

        group: root.group
        key: "playposition"
    }
    Mixxx.ControlProxy {
        id: trackSamplesProxy

        group: root.group
        key: "track_samples"
    }

    Mixxx.ControlProxy {
        id: undoPossibleProxy

        group: root.group
        key: "beats_undo_possible"
    }

    // A momentary control: 1 while pressed
    component Hold: Mixxx.ControlProxy {
        function press() {
            value = 1;
        }
        function release() {
            value = 0;
        }
        function trigger() {
            value = 1;
            value = 0;
        }
    }
    Hold {
        id: loopIn
        group: root.group

        key: "loop_in"
    }
    Hold {
        id: loopOut
        group: root.group

        key: "loop_out"
    }
    Hold {
        id: loopInGoto
        group: root.group

        key: "loop_in_goto"
    }
    Hold {
        id: loopOutGoto
        group: root.group

        key: "loop_out_goto"
    }
    Hold {
        id: reloop
        group: root.group

        key: "reloop_toggle"
    }
    Hold {
        id: beatloop4
        group: root.group

        key: "beatloop_4_activate"
    }
    Hold {
        id: loopHalve
        group: root.group

        key: "loop_halve"
    }
    Hold {
        id: loopDouble
        group: root.group

        key: "loop_double"
    }
    Hold {
        id: jumpBack
        group: root.group

        key: "beatjump_backward"
    }
    Hold {
        id: jumpForward
        group: root.group

        key: "beatjump_forward"
    }
    Hold {
        id: cueDefault
        group: root.group

        key: "cue_default"
    }
    Hold {
        id: jumpStart
        group: root.group

        key: "start"
    }
    Hold {
        id: reverseRoll
        group: root.group

        key: "reverseroll"
    }

    // Hot cue positions, to call the previous / next one (CUE/LOOP CALL)
    Repeater {
        id: hotcues

        model: 8

        Item {
            required property int index
            readonly property real status: statusProxy.value
            readonly property real position: positionProxy.value

            visible: false

            Mixxx.ControlProxy {
                id: statusProxy

                group: root.group
                key: "hotcue_" + (index + 1) + "_status"
            }
            Mixxx.ControlProxy {
                id: positionProxy

                group: root.group
                key: "hotcue_" + (index + 1) + "_position"
            }
            Mixxx.ControlProxy {
                id: gotoProxy

                group: root.group
                key: "hotcue_" + (index + 1) + "_goto"
            }
            function goTo() {
                gotoProxy.value = 1;
                gotoProxy.value = 0;
            }
        }
    }

    // Jumps to the closest hot cue before (-1) or after (1) the play position
    function callHotcue(direction) {
        const position = playPositionProxy.value * trackSamplesProxy.value;
        const tolerance = 4410;
        let best = null;
        let bestDistance = Infinity;
        for (let i = 0; i < hotcues.count; i++) {
            const hotcue = hotcues.itemAt(i);
            if (!hotcue || hotcue.status <= 0) {
                continue;
            }
            const distance = (hotcue.position - position) * direction;
            if (distance > tolerance && distance < bestDistance) {
                bestDistance = distance;
                best = hotcue;
            }
        }
        if (best) {
            best.goTo();
        }
    }

    // ±6 -> ±10 -> ±16 -> WIDE, like TEMPO RANGE on the hardware
    function nextTempoRange() {
        const ranges = [0.06, 0.10, 0.16, 1.0];
        let next = ranges[0];
        for (let i = 0; i < ranges.length; i++) {
            if (ranges[i] > rateRangeProxy.value + 0.001) {
                next = ranges[i];
                break;
            }
        }
        rateRangeProxy.value = next;
    }

    // Title bar: deck letter (A / B) in the deck color, then the title of
    // the loaded track with its artist below
    Row {
        id: titleBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Math.round(8 * root.s)
        height: root.titleBarHeight
        spacing: Math.round(10 * root.s)

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.round(32 * root.s)
            height: width
            radius: Math.round(5 * root.s)
            color: root.accent

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: root.deckNumber % 2 === 1 ? "A" : "B"
                color: Theme.deckLetterText
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(19 * root.s)
                font.bold: true
            }
        }
        Column {
            anchors.verticalCenter: parent.verticalCenter
            width: titleBar.width - Math.round(32 * root.s) - titleBar.spacing
            spacing: 0

            Text {
                renderType: Text.NativeRendering
                width: parent.width
                text: !root.trackLoaded ? qsTr("Nenhuma faixa carregada")
                        : (root.track && root.track.title !== "" ? root.track.title : qsTr("Sem título"))
                color: root.trackLoaded ? Theme.flxLabel : Theme.flxShiftLabel
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(16 * root.s)
                font.bold: true
            }
            Text {
                renderType: Text.NativeRendering
                width: parent.width
                visible: root.trackLoaded && root.track !== null && root.track.artist !== ""
                text: root.track ? root.track.artist : ""
                color: root.accent
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(13 * root.s)
            }
        }
    }

    // The deck keeps the proportions of the hardware (its controls stay
    // together in the middle), on a wide deck the jog wheel moves left
    GridLayout {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: root.titleBarHeight + Math.round(12 * root.s)
        anchors.bottomMargin: Math.round(8 * root.s)
        width: Math.min(parent.width - Math.round(20 * root.s),
                Math.round((root.wide ? 1100 : 760) * root.s))
        columns: 2
        rowSpacing: Math.round(8 * root.s)
        columnSpacing: Math.round(16 * root.s)

        // IN | OUT | 4 BEAT/EXIT | CUE/LOOP CALL | BEAT SYNC
        RowLayout {
            id: topRow

            Layout.row: 0
            Layout.column: root.wide ? 1 : 0
            Layout.columnSpan: root.wide ? 1 : 2
            Layout.fillWidth: true
            spacing: root.columnGap

            FlxKey {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                style: "round"
                s: root.s
                keyHeight: root.keyHeight
                caption: "IN"
                shiftCaption: "IN ADJ"
                lit: loopEnabledProxy.value > 0
                onPressed: root.shift ? loopInGoto.trigger() : loopIn.press()
                onReleased: loopIn.release()
            }
            FlxKey {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                style: "round"
                s: root.s
                keyHeight: root.keyHeight
                caption: "OUT"
                shiftCaption: "OUT ADJ"
                lit: loopEnabledProxy.value > 0
                onPressed: root.shift ? loopOutGoto.trigger() : loopOut.press()
                onReleased: loopOut.release()
            }
            FlxKey {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                style: "small"
                s: root.s
                keyHeight: root.keyHeight
                caption: "4 BEAT/EXIT"
                shiftCaption: "ACTIVE"
                lit: loopEnabledProxy.value > 0
                onPressed: {
                    if (root.shift || loopEnabledProxy.value > 0) {
                        reloop.trigger();
                    } else {
                        beatloop4.trigger();
                    }
                }
            }
            Item {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitWidth: callRow.implicitWidth
                implicitHeight: callColumn.implicitHeight

                Column {
                    id: callColumn

                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 2 * root.s

                    Row {
                        id: callRow

                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 3 * root.s

                        FlxKey {
                            s: root.s
                            text: "◀"
                            keyWidth: Math.round(34 * root.s)
                            keyHeight: root.keyHeight
                            onPressed: {
                                if (root.shift) {
                                    jumpBack.trigger();
                                } else {
                                    // 1/2X / 2X of the loop, or of the next loop
                                    loopHalve.trigger();
                                }
                            }
                        }
                        FlxKey {
                            s: root.s
                            text: "▶"
                            keyWidth: Math.round(34 * root.s)
                            keyHeight: root.keyHeight
                            onPressed: {
                                if (root.shift) {
                                    jumpForward.trigger();
                                } else {
                                    // 1/2X / 2X of the loop, or of the next loop
                                    loopDouble.trigger();
                                }
                            }
                        }
                    }
                    Text {
                        renderType: Text.NativeRendering
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "CUE/LOOP CALL"
                        color: Theme.flxLabel
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.max(8, Math.round(10 * root.s))
                        font.bold: true
                    }
                    Text {
                        renderType: Text.NativeRendering
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "1/2X · 2X"
                        color: Theme.flxShiftLabel
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.max(8, Math.round(9 * root.s))
                    }
                }
            }
            Item {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitWidth: syncColumn.implicitWidth
                implicitHeight: syncColumn.implicitHeight

                Column {
                    id: syncColumn

                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 2 * root.s

                    // MASTER: this deck leads the sync (click to choose)
                    Text {
                        renderType: Text.NativeRendering
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "MASTER"
                        color: syncLeaderProxy.value > 0 ? Theme.flxOrange : Theme.flxLabel
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.max(8, Math.round(10 * root.s))
                        font.bold: true

                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            cursorShape: Qt.PointingHandCursor
                            onClicked: syncLeaderProxy.value = syncLeaderProxy.value > 0 ? 0 : 1
                        }
                    }
                    FlxKey {
                        anchors.horizontalCenter: parent.horizontalCenter
                        style: "outline"
                        s: root.s
                        text: "SYNC"
                        keyWidth: Math.round(64 * root.s)
                        keyHeight: root.keyHeight
                        lit: syncProxy.value > 0
                        shiftCaption: "TEMPO RANGE"
                        onPressed: {
                            if (root.shift) {
                                root.nextTempoRange();
                            } else {
                                syncProxy.value = syncProxy.value > 0 ? 0 : 1;
                            }
                        }
                    }
                }
            }
        }

        // Jog wheel and TEMPO
        RowLayout {
            Layout.row: root.wide ? 0 : 1
            Layout.column: root.wide ? 0 : 1
            Layout.rowSpan: root.wide ? 5 : 1
            Layout.fillWidth: !root.wide
            // Wide deck: a square jog wheel over the whole height
            Layout.preferredWidth: root.wide ? (root.contentHeight) * root.wideJogScale + Math.round(56 * root.s) : -1
            Layout.fillHeight: true
            spacing: root.columnGap

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                // The jog wheel: the platter of the skin (scratch, nudge,
                // BPM, times, progress ring in the hot cue colors)
                Deck.Platter {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height * (root.wide ? root.wideJogScale : 1))
                    height: width
                    group: root.group
                }
            }
            ColumnLayout {
                Layout.preferredWidth: Math.round(30 * root.s)
                Layout.fillHeight: true
                spacing: 2 * root.s

                // TEMPO is also the key lock key: click to keep the key of
                // the track when the tempo changes; orange while locked
                Text {
                    renderType: Text.NativeRendering
                    Layout.alignment: Qt.AlignHCenter
                    text: "TEMPO"
                    color: keylockProxy.value > 0 ? Theme.flxOrange : Theme.flxLabel
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.max(8, Math.round(10 * root.s))
                    font.bold: true

                    Mixxx.ControlProxy {
                        id: keylockProxy

                        group: root.group
                        key: "keylock"
                    }
                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -4
                        cursorShape: Qt.PointingHandCursor
                        onClicked: keylockProxy.value = keylockProxy.value > 0 ? 0 : 1
                    }
                }
                PPitchSlider {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Math.round(20 * root.s)
                    Layout.fillHeight: true
                    group: root.group
                }
                Text {
                    renderType: Text.NativeRendering
                    Layout.alignment: Qt.AlignHCenter
                    text: rateRangeProxy.value >= 0.99 ? "WIDE" : "±" + Math.round(rateRangeProxy.value * 100)
                    color: Theme.flxShiftLabel
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.max(8, Math.round(9 * root.s))
                }
            }
            // Level of the deck: green and yellow, red at the top on peaks
            ColumnLayout {
                Layout.preferredWidth: Math.round(14 * root.s)
                Layout.fillHeight: true
                spacing: 2 * root.s

                Text {
                    renderType: Text.NativeRendering
                    Layout.alignment: Qt.AlignHCenter
                    text: "VU"
                    color: Theme.flxLabel
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.max(8, Math.round(10 * root.s))
                    font.bold: true
                }
                PVuMeter {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Math.round(8 * root.s)
                    Layout.fillHeight: true
                    group: root.group
                    segments: 18
                    classicColors: true
                }
                Item {
                    Layout.preferredHeight: Math.max(8, Math.round(9 * root.s)) + 2
                }
            }
        }

        // Beat grid tools: move the grid, make it slower or faster, set the
        // first beat here, match it to the other deck, half or double BPM,
        // tap the tempo, undo and lock the BPM. With SHIFT the moves and
        // tempo changes are fine steps. A row on a wide deck; with the mixer
        // a column left of the jog wheel, so the jog wheel stays big.
        GridLayout {
            id: toolRow

            readonly property real narrowKeyHeight: Math.max(Math.round(10 * root.s),
                    (toolRow.height - 12 * toolRow.rowSpacing) / 13)

            Layout.row: root.wide ? 2 : 1
            Layout.column: root.wide ? 1 : 0
            Layout.fillWidth: root.wide
            Layout.fillHeight: !root.wide
            Layout.preferredWidth: root.wide ? -1 : Math.round(58 * root.s)
            columns: root.wide ? 15 : 1
            columnSpacing: Math.round(6 * root.s)
            rowSpacing: Math.round(3 * root.s)

            Repeater {
                model: [
                    {text: "◀◀", key: "beats_translate_earlier", fineKey: "beats_translate_earlier_fine", weight: 1},
                    {text: "▶▶", key: "beats_translate_later", fineKey: "beats_translate_later_fine", weight: 1},
                    {text: "−", key: "beats_adjust_slower", fineKey: "beats_adjust_slower_fine", weight: 1},
                    {text: "+", key: "beats_adjust_faster", fineKey: "beats_adjust_faster_fine", weight: 1},
                    {text: "SET", key: "beats_translate_curpos", fineKey: "", weight: 1.4},
                    // Red dot: the bar (red line) starts at the play position
                    {text: "", key: "beats_set_bar_start", fineKey: "", weight: 1},
                    {text: "MATCH", key: "beats_translate_match_alignment", fineKey: "", weight: 1.6},
                    {text: "½", key: "beats_set_halve", fineKey: "", weight: 1},
                    {text: "×2", key: "beats_set_double", fineKey: "", weight: 1},
                    {text: "TAP", key: "bpm_tap", fineKey: "", weight: 1.4},
                    {text: "↶", key: "beats_undo_adjustment", fineKey: "", weight: 1},
                    {text: "LOCK", key: "bpmlock", fineKey: "", weight: 1.4},
                    // Mix Point Link: starts on its mix in point when the
                    // other deck reaches its mix out; FRASE: on the phrase
                    // of the deck playing
                    {text: qsTr("LINK"), key: "mix_link", fineKey: "", weight: 1.4},
                    {text: qsTr("FRASE"), key: "phrase_lock", fineKey: "", weight: 1.6},
                    // Phrase Loop: the 8 bars of the phrase playing
                    {text: qsTr("LOOP 8"), key: "phrase_loop", fineKey: "", weight: 1.6}
                ]

                FlxKey {
                    id: toolKey

                    required property var modelData

                    // LOCK, LINK and FRASE: on with a press, off only with
                    // the next press
                    readonly property bool isLock: modelData.key === "bpmlock" ||
                            modelData.key === "mix_link" || modelData.key === "phrase_lock"
                    readonly property bool isUndo: modelData.key === "beats_undo_adjustment"

                    Layout.fillWidth: true
                    Layout.fillHeight: !root.wide
                    Layout.preferredWidth: root.wide ? modelData.weight : -1
                    s: root.s
                    fillWidth: true
                    text: modelData.text
                    keyWidth: Math.round(26 * root.s)
                    keyHeight: root.wide ? root.keyHeight : toolRow.narrowKeyHeight
                    tint: Theme.flxOrange
                    lit: toolKey.isLock && toolProxy.value > 0
                    opacity: toolKey.isUndo && undoPossibleProxy.value <= 0 ? 0.45 : 1
                    onPressed: {
                        if (toolKey.isLock) {
                            toolProxy.value = toolProxy.value > 0 ? 0 : 1;
                        } else if (root.shift && modelData.fineKey !== "") {
                            fineProxy.value = 1;
                        } else {
                            toolProxy.value = 1;
                        }
                    }
                    onReleased: {
                        if (!toolKey.isLock) {
                            toolProxy.value = 0;
                            if (modelData.fineKey !== "")
                                fineProxy.value = 0;
                        }
                    }

                    // Red dot: the beat at the play position becomes the 1 of the bars
                    Rectangle {
                        visible: toolKey.modelData.key === "beats_set_bar_start"
                        anchors.centerIn: parent
                        width: Math.max(6, Math.min(10, Math.round(parent.height * 0.42)))
                        height: width
                        radius: width / 2
                        antialiasing: true
                        color: "#ff3b3b"
                    }

                    Mixxx.ControlProxy {
                        id: toolProxy

                        group: root.group
                        key: toolKey.modelData.key
                    }
                    Mixxx.ControlProxy {
                        id: fineProxy

                        group: root.group
                        key: toolKey.modelData.fineKey !== "" ? toolKey.modelData.fineKey : toolKey.modelData.key
                    }
                }
            }
        }

        // SHIFT and the pad modes, with the SHIFT modes below
        GridLayout {
            id: modeGrid

            Layout.row: 3
            Layout.column: root.wide ? 1 : 0
            Layout.columnSpan: root.wide ? 1 : 2
            Layout.fillWidth: true
            columns: 6
            columnSpacing: Math.round(6 * root.s)
            rowSpacing: 1

            FlxKey {
                Layout.preferredWidth: root.sideColumn
                s: root.s
                text: "SHIFT"
                keyWidth: root.sideColumn
                keyHeight: root.keyHeight
                lit: root.shift
                onPressed: root.shift = !root.shift
            }
            Repeater {
                model: [
                    {mode: "hotcue", shiftMode: "keyboard", text: "HOT CUE", shiftText: "KEYBOARD"},
                    {mode: "padfx1", shiftMode: "padfx2", text: "PAD FX1", shiftText: "PAD FX2"},
                    {mode: "beatjump", shiftMode: "beatloop", text: "BEAT JUMP", shiftText: "BEAT LOOP"},
                    {mode: "sampler", shiftMode: "keyshift", text: "SAMPLER", shiftText: "KEY SHIFT"},
                    {mode: "stems", shiftMode: "stemfx", text: "STEMS", shiftText: "STEM FX"}
                ]

                FlxKey {
                    required property var modelData

                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    style: "outline"
                    s: root.s
                    fillWidth: true
                    text: root.padMode === modelData.shiftMode ? modelData.shiftText : modelData.text
                    keyWidth: Math.round(60 * root.s)
                    keyHeight: root.keyHeight
                    lit: root.padMode === modelData.mode || root.padMode === modelData.shiftMode
                    onPressed: root.setPadMode(root.shift || modelData.mode === "stems" && root.padMode === "stems"
                            ? modelData.shiftMode : modelData.mode)
                }
            }
            Item {
                Layout.preferredWidth: root.sideColumn
            }
            Repeater {
                model: ["KEYBOARD", "PAD FX2", "BEAT LOOP", "KEY SHIFT", ""]

                Text {
                    renderType: Text.NativeRendering
                    required property string modelData

                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData
                    color: Theme.flxShiftLabel
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.max(8, Math.round(9 * root.s))
                }
            }
        }

        // CUE and PLAY/PAUSE beside the pads
        RowLayout {
            id: padSection

            Layout.row: 4
            Layout.column: root.wide ? 1 : 0
            Layout.columnSpan: root.wide ? 1 : 2
            Layout.fillWidth: true
            // Wide deck: the pads take all the height under the keys
            Layout.preferredHeight: root.wide ? root.widePadHeight : Math.round(82 * root.s)
            Layout.maximumHeight: root.wide ? root.widePadHeight : Math.round(82 * root.s)
            spacing: Math.round(6 * root.s)

            ColumnLayout {
                Layout.preferredWidth: root.sideColumn
                Layout.fillHeight: true
                spacing: Math.round(6 * root.s)

                FlxKey {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.fillHeight: true
                    style: "big"
                    s: root.s
                    text: "CUE"
                    keyWidth: root.bigKeySize
                    keyHeight: root.bigKeySize
                    tint: Theme.flxOrange
                    lit: cueIndicatorProxy.value > 0
                    onPressed: root.shift ? jumpStart.trigger() : cueDefault.press()
                    onReleased: cueDefault.release()
                }
                FlxKey {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.fillHeight: true
                    style: "big"
                    s: root.s
                    text: "▶❚❚"
                    keyWidth: root.bigKeySize
                    keyHeight: root.bigKeySize
                    tint: Theme.playOn
                    lit: playIndicatorProxy.value > 0
                    onPressed: {
                        if (root.shift) {
                            reverseRoll.press();
                        } else {
                            playProxy.value = playProxy.value > 0 ? 0 : 1;
                        }
                    }
                    onReleased: reverseRoll.release()
                }
            }
            FlxPads {
                Layout.fillWidth: true
                Layout.fillHeight: true
                group: root.group
                deckNumber: root.deckNumber
                mode: root.padMode
                shift: root.shift
                s: root.s
            }
        }
    }

    // A track dragged from the library loads when dropped anywhere on the
    // deck, not only on its waveform (clicks still reach the controls)
    Mixxx.PlayerDropArea {
        anchors.fill: parent
        group: root.group
    }
}
