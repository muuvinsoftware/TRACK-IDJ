import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Deck"
import "../Theme"
import "../Waveforms" as Waveforms

// One deck of the FLX4 - DJ skin, laid out wide and low so the library fits
// below the decks. Positions are reference pixels of a deck 800 x 470 scaled
// by one factor (s), so nothing is stretched. Both decks have the same
// layout, only the color changes (deck 1 blue, deck 2 red). Every key is a
// key of the DDJ-FLX4 and lights up when it is used on the controller:
//   header        number, cover, title, artist, track menu
//   TEMPO ±x%     SHIFT + BEAT SYNC (tempo range); key; QUANTIZE (SHIFT +
//                 CUE); file BPM; MASTER (BEAT SYNC held: sync leader)
//   LOAD          loads the selected library track
//   BEAT FX       this channel in BEAT FX CH SELECT
//   ◄◄ ►►         SHIFT + CUE/LOOP CALL (quick jump of 32 beats)
//   SHIFT         the SHIFT functions of the keys and pads on screen
//   ‹ size ›      CUE/LOOP CALL (halve / double the loop)
//   LOOP IN (4 BEAT on right click), LOOP OUT, RELOOP/EXIT
//   VINYL         vinyl mode of the jog; REV (SHIFT + PLAY);
//   IN ADJ / OUT ADJ  SHIFT + LOOP IN / OUT: while a loop plays, a click
//                 starts adjusting its start / end (the key blinks), then
//                 turning the jog (drag or wheel) moves that point; a click
//                 again, the other ADJ key or leaving the loop ends it
//   REV           SHIFT + PLAY: held, the track plays backwards; released,
//                 it goes on where it would have been (right click latches)
//   tempo fader, − + pitch bend (side of the jog), CUE n ‹ › previous / next
//   hot cue; pad modes and the 8 pads follow the controller
Item {
    id: root

    required property int deckNumber
    property real s: 1
    readonly property string group: "[Channel" + root.deckNumber + "]"
    readonly property color accent: Theme.deckAccent(root.deckNumber)
    readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(root.group)
    readonly property Mixxx.Track track: root.player ? root.player.currentTrack : null
    readonly property bool trackLoaded: trackSamplesProxy.value > 0
    property bool shift: false

    // Pad mode of the deck, shared with the controller (its mode keys set it)
    readonly property var padModes: ["hotcue", "padfx1", "beatjump", "sampler",
        "keyboard", "padfx2", "beatloop", "keyshift", "stems", "stemfx"]
    readonly property int padModeIndex: Math.max(0, Math.min(9, Math.round(padModeProxy.value)))
    readonly property var tempoRanges: [0.06, 0.10, 0.16, 0.25]

    function px(x) {
        return Math.round(x * root.s);
    }
    function py(y) {
        return Math.round(y * root.s);
    }
    // Without the mixer the deck is wider than 800 x s: the header texts,
    // the overview and the right block (loop keys, pad modes, pads) take the
    // extra width, the jog and the round keys keep their size
    readonly property real extra: Math.max(0, root.width - root.px(800))
    readonly property real blockStretch: (358 * root.s + root.extra) / (358 * root.s)
    function rx(x) {
        return Math.round(x * root.s + root.extra);
    }
    function bx(x) {
        return Math.round((354 + (x - 354) * root.blockStretch) * root.s);
    }
    function bw(w) {
        return Math.round(w * root.s * root.blockStretch);
    }
    function fs(size) {
        return Math.max(7, Math.round(size * root.s));
    }
    function formatTime(seconds) {
        const total = Math.max(0, seconds);
        const minutes = Math.floor(total / 60);
        const rest = total - minutes * 60;
        return minutes + ":" + rest.toFixed(1).padStart(4, "0");
    }
    // Camelot key colors, a different hue for each number
    function keyColor(keyText) {
        const match = /^(\d+)/.exec(keyText || "");
        if (!match) {
            return Theme.text;
        }
        const number = (Number(match[1]) - 1) % 12;
        return Qt.hsla(((number * 30 + 355) % 360) / 360, 0.85, 0.62, 1);
    }
    function trigger(proxy) {
        proxy.value = 1;
        proxy.value = 0;
    }
    function cycleTempoRange() {
        const current = rateRangeProxy.value;
        let next = 0;
        for (let i = 0; i < root.tempoRanges.length; i++) {
            if (Math.abs(current - root.tempoRanges[i]) < 0.001) {
                next = (i + 1) % root.tempoRanges.length;
                break;
            }
        }
        rateRangeProxy.value = root.tempoRanges[next];
    }
    // BEAT FX CH SELECT: like the script, the master gets the effect when no
    // channel is selected
    function toggleBeatFx() {
        beatFxChannelProxy.value = beatFxChannelProxy.value > 0 ? 0 : 1;
        beatFxMasterProxy.value = beatFx1Proxy.value > 0 || beatFx2Proxy.value > 0 ? 0 : 1;
    }
    // Moves a loop point by about 10 ms (stereo samples)
    // Loop point adjusted with the jog: 0 none, 1 IN ADJ, 2 OUT ADJ
    property int loopAdjust: 0
    function toggleLoopAdjust(which) {
        if (loopEnabledProxy.value <= 0) {
            root.loopAdjust = 0;
            return;
        }
        root.loopAdjust = root.loopAdjust === which ? 0 : which;
    }
    // About 1 ms per degree of the jog (one turn: 0.36 s)
    function moveLoopPoint(degrees) {
        const proxy = root.loopAdjust === 1 ? loopStartProxy : (root.loopAdjust === 2 ? loopEndProxy : null);
        if (!proxy || loopEnabledProxy.value <= 0 || proxy.value < 0) {
            return;
        }
        const samples = Math.round(degrees * sampleRateProxy.value * 0.001) * 2;
        const value = proxy.value + samples;
        // The start stays before the end
        if (root.loopAdjust === 1) {
            proxy.value = Math.max(0, Math.min(value, loopEndProxy.value - 2));
        } else {
            proxy.value = Math.max(loopStartProxy.value + 2, value);
        }
    }
    // Leaving the loop ends the adjusting, like the controller
    Connections {
        target: loopEnabledProxy

        function onValueChanged() {
            if (loopEnabledProxy.value <= 0) {
                root.loopAdjust = 0;
            }
        }
    }
    // The ADJ key in use blinks
    Timer {
        id: adjustBlink

        property bool on: true

        interval: 400
        repeat: true
        running: root.loopAdjust > 0
        onRunningChanged: on = true
        onTriggered: on = !on
    }
    // Hot cues sorted by position, for CUE n ‹ ›
    function hotcueList() {
        const list = [];
        for (let i = 0; i < hotcuePositions.count; i++) {
            const item = hotcuePositions.itemAt(i);
            if (item && item.position >= 0) {
                list.push({number: i + 1, position: item.position});
            }
        }
        list.sort((a, b) => a.position - b.position);
        return list;
    }
    readonly property real playSamples: playPositionProxy.value * trackSamplesProxy.value
    readonly property int currentCue: {
        const _ = root.playSamples;
        let current = 0;
        const list = root.hotcueList();
        for (let i = 0; i < list.length; i++) {
            if (list[i].position <= root.playSamples + 100) {
                current = list[i].number;
            }
        }
        return current;
    }
    function callHotcue(direction) {
        const list = root.hotcueList();
        if (list.length === 0 || trackSamplesProxy.value <= 0) {
            return;
        }
        const here = root.playSamples;
        let target = null;
        if (direction > 0) {
            target = list.find(cue => cue.position > here + 1000);
        } else {
            const before = list.filter(cue => cue.position < here - 1000);
            target = before.length > 0 ? before[before.length - 1] : null;
        }
        if (target) {
            playPositionProxy.value = target.position / trackSamplesProxy.value;
        }
    }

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
        id: sampleRateProxy

        group: root.group
        key: "track_samplerate"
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
        id: fileBpmProxy

        group: root.group
        key: "file_bpm"
    }
    Mixxx.ControlProxy {
        id: rateRatioProxy

        group: root.group
        key: "rate_ratio"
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
        id: loopStartProxy

        group: root.group
        key: "loop_start_position"
    }
    Mixxx.ControlProxy {
        id: loopEndProxy

        group: root.group
        key: "loop_end_position"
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
        id: beatloop4Proxy

        group: root.group
        key: "beatloop_4_activate"
    }
    Mixxx.ControlProxy {
        id: beatjumpProxy

        group: root.group
        key: "beatjump"
    }
    Mixxx.ControlProxy {
        id: loadProxy

        group: root.group
        key: "LoadSelectedTrack"
    }
    Mixxx.ControlProxy {
        id: beatFxChannelProxy

        group: "[EffectRack1_EffectUnit1]"
        key: "group_" + root.group + "_enable"
    }
    Mixxx.ControlProxy {
        id: beatFx1Proxy

        group: "[EffectRack1_EffectUnit1]"
        key: "group_[Channel1]_enable"
    }
    Mixxx.ControlProxy {
        id: beatFx2Proxy

        group: "[EffectRack1_EffectUnit1]"
        key: "group_[Channel2]_enable"
    }
    Mixxx.ControlProxy {
        id: beatFxMasterProxy

        group: "[EffectRack1_EffectUnit1]"
        key: "group_[Master]_enable"
    }
    Mixxx.ControlProxy {
        id: rateProxy

        group: root.group
        key: "rate"
    }
    Repeater {
        id: hotcuePositions

        model: 8

        Item {
            required property int index
            readonly property real position: positionProxy.value

            Mixxx.ControlProxy {
                id: positionProxy

                group: root.group
                key: "hotcue_" + (parent.index + 1) + "_position"
            }
        }
    }

    // Deck body
    Rectangle {
        anchors.fill: parent
        color: Theme.chrome
        border.width: 1
        border.color: Theme.border
    }

    // Header: number, cover, title, artist; TEMPO and QUANTIZE; key, BPM,
    // MASTER and the track menu
    Rectangle {
        x: 1
        y: 1
        width: parent.width - 2
        height: root.py(52)
        color: Theme.chromeDark

        Rectangle {
            x: root.px(2)
            y: root.py(3)
            width: root.px(30)
            height: root.py(46)
            color: root.accent

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: root.deckNumber
                color: "white"
                font.family: Theme.fontFamily
                font.pixelSize: root.fs(20)
            }
        }
        Rectangle {
            x: root.px(37)
            y: root.py(3)
            width: root.px(46)
            height: root.py(46)
            color: "#2b2e32"
            clip: true

            Image {
                anchors.fill: parent
                source: root.track && root.track.coverArtUrl ? root.track.coverArtUrl : ""
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                smooth: true
            }
        }
        Text {
            renderType: Text.NativeRendering
            x: root.px(91)
            y: root.py(5)
            width: root.px(380) + root.extra
            text: !root.trackLoaded ? qsTr("Nenhuma faixa carregada")
                    : (root.track && root.track.title !== "" ? root.track.title : qsTr("Sem título"))
            color: root.trackLoaded ? "#f0f0f0" : Theme.textFaint
            elide: Text.ElideRight
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(17)
        }
        Text {
            renderType: Text.NativeRendering
            x: root.px(91)
            y: root.py(29)
            width: root.px(380) + root.extra
            text: root.track ? root.track.artist : ""
            color: root.deckNumber % 2 === 1 ? Theme.accentLight : root.accent
            elide: Text.ElideRight
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(14)
        }
        PButton {
            x: root.rx(478)
            y: root.py(4)
            width: root.px(80)
            height: root.py(21)
            text: qsTr("TEMPO ±%1%").arg(Math.round(rateRangeProxy.value * 100))
            fontSize: root.fs(10)
            bold: false
            onClicked: root.cycleTempoRange()
        }
        PButton {
            x: root.rx(478)
            y: root.py(27)
            width: root.px(80)
            height: root.py(21)
            group: root.group
            key: "quantize"
            toggle: true
            text: qsTr("QUANTIZE")
            fontSize: root.fs(10)
            bold: false
            activeColor: root.accent
            textColor: Theme.textFaint
        }
        Text {
            renderType: Text.NativeRendering
            x: root.rx(560)
            width: root.px(78)
            height: root.py(52)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: root.trackLoaded && root.track ? root.track.keyText : ""
            color: root.keyColor(text)
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(25)
            // Long key names (D♯m/E♭m) shrink to fit
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 8
        }
        Text {
            renderType: Text.NativeRendering
            x: root.rx(636)
            width: root.px(104)
            height: root.py(52)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: root.trackLoaded && fileBpmProxy.value > 0 ? fileBpmProxy.value.toFixed(1) : "0.0"
            color: root.deckNumber % 2 === 1 ? Theme.accentLight : "#ff4a52"
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(29)
            font.weight: Font.Light
        }
        PButton {
            x: root.rx(742)
            y: root.py(4)
            width: root.px(54)
            height: root.py(21)
            group: root.group
            key: "sync_leader"
            toggle: true
            text: qsTr("MASTER")
            fontSize: root.fs(9)
            bold: false
            activeColor: Theme.deck2Accent
            textColor: Theme.textFaint
        }
        // Track menu
        PButton {
            x: root.rx(742)
            y: root.py(27)
            width: root.px(54)
            height: root.py(21)
            text: "⌄"
            fontSize: root.fs(16)
            bold: false
            inactiveColor: Theme.chromeDark
            onClicked: trackMenu.popup()
        }
        SMenu {
            id: trackMenu

            ControlMenuItem {
                text: qsTr("Ejetar faixa")
                group: root.group
                key: "eject"
                toggle: false
            }
            ControlMenuItem {
                text: qsTr("Repetir faixa")
                group: root.group
                key: "repeat"
            }
            ControlMenuItem {
                text: qsTr("Slip")
                group: root.group
                key: "slip_enabled"
            }
            ControlMenuItem {
                text: qsTr("Reverse")
                group: root.group
                key: "reverse"
            }
            ControlMenuItem {
                text: qsTr("Tap tempo")
                group: root.group
                key: "bpm_tap"
                toggle: false
            }
            ControlMenuItem {
                text: qsTr("Sincronizar tom")
                group: root.group
                key: "sync_key"
                toggle: false
            }
        }
    }

    // ELAPSED, overview, REMAIN
    Rectangle {
        x: 1
        y: root.py(55)
        width: parent.width - 2
        height: root.py(56)
        color: Theme.chromeDark

        Column {
            x: root.px(4)
            width: root.px(88)
            y: root.py(5)

            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("ELAPSED")
                color: Theme.textDim
                font.family: Theme.fontFamily
                font.pixelSize: root.fs(11)
            }
            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.formatTime(durationProxy.value * playPositionProxy.value)
                color: "#f0f0f0"
                font.family: Theme.fontFamily
                font.pixelSize: root.fs(21)
            }
        }
        Waveforms.ProOverview {
            x: root.px(96)
            width: root.px(606) + root.extra
            y: root.py(7)
            height: root.py(42)
            group: root.group
        }
        Column {
            x: root.rx(706)
            width: root.px(90)
            y: root.py(5)

            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("REMAIN")
                color: Theme.textDim
                font.family: Theme.fontFamily
                font.pixelSize: root.fs(11)
            }
            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.formatTime(durationProxy.value * (1 - playPositionProxy.value))
                color: "#f0f0f0"
                font.family: Theme.fontFamily
                font.pixelSize: root.fs(21)
            }
        }
    }

    // Beat grid keys of the stock Mixxx skins: move the grid earlier /
    // later, slower / faster (right click: fine), set it on the play
    // position, match the other deck, halve / double, tap, undo, lock
    GridEditBar {
        x: root.px(4)
        y: root.py(115)
        width: parent.width - root.px(8)
        height: root.py(24)
        group: root.group
        fontSize: root.fs(9)
    }

    // Body (148-462) in four columns with 8 px between them:
    //   A  8-88     LOAD, BEAT FX, quick jumps, SHIFT, BEAT SYNC, CUE, PLAY
    //   B  96-346   loop size, jog with VINYL / REV, IN ADJ / OUT ADJ
    //   C  354-712  LOOP IN / OUT / RELOOP, pad modes, pads, CUE n, pitch bend
    //               (takes the extra width of a wide deck)
    //   D  720-792  tempo in percent and the TEMPO fader

    // Column A
    PButton {
        x: root.px(8)
        y: root.py(150)
        width: root.px(37)
        height: width
        radius: width / 2
        text: qsTr("LOAD")
        fontSize: root.fs(8)
        bold: false
        inactiveColor: Theme.chromeDark
        onClicked: root.trigger(loadProxy)
    }
    PButton {
        x: root.px(51)
        y: root.py(150)
        width: root.px(37)
        height: width
        radius: width / 2
        text: qsTr("BEAT") + "\n" + qsTr("FX")
        fontSize: root.fs(8)
        bold: false
        checked: beatFxChannelProxy.value > 0
        activeColor: root.accent
        inactiveColor: Theme.chromeDark
        onClicked: root.toggleBeatFx()
    }
    PButton {
        x: root.px(8)
        y: root.py(196)
        width: root.px(37)
        height: root.py(28)
        text: "◄◄"
        fontSize: root.fs(9)
        bold: false
        inactiveColor: Theme.chromeDark
        onClicked: beatjumpProxy.value = -32
    }
    PButton {
        x: root.px(51)
        y: root.py(196)
        width: root.px(37)
        height: root.py(28)
        text: "►►"
        fontSize: root.fs(9)
        bold: false
        inactiveColor: Theme.chromeDark
        onClicked: beatjumpProxy.value = 32
    }
    PButton {
        x: root.px(8)
        y: root.py(232)
        width: root.px(80)
        height: root.py(28)
        text: qsTr("SHIFT")
        fontSize: root.fs(11)
        bold: false
        checked: root.shift
        activeColor: root.accent
        inactiveColor: Theme.chromeDark
        onClicked: root.shift = !root.shift
    }
    PButton {
        x: root.px(8)
        y: root.py(268)
        width: root.px(80)
        height: root.py(30)
        group: root.group
        key: "sync_enabled"
        toggle: true
        text: qsTr("BEAT SYNC")
        fontSize: root.fs(11)
        bold: false
        activeColor: root.accent
    }
    PButton {
        x: root.px(8)
        y: root.py(306)
        width: root.px(80)
        height: root.py(70)
        group: root.group
        key: root.shift ? "start_stop" : "cue_default"
        displayKey: "cue_indicator"
        text: qsTr("CUE")
        fontSize: root.fs(13)
        bold: false
        activeColor: Theme.cueOn
    }
    PButton {
        x: root.px(8)
        y: root.py(384)
        width: root.px(80)
        height: root.py(76)
        group: root.group
        key: root.shift ? "reverseroll" : "play"
        displayKey: "play_indicator"
        toggle: !root.shift
        text: "❚❚▶"
        fontSize: root.fs(16)
        activeColor: root.accent
        inactiveColor: Theme.tint(root.accent)
    }

    // Column B: CUE/LOOP CALL ‹ size › above the jog
    PButton {
        x: root.px(96)
        y: root.py(150)
        width: root.px(40)
        height: root.py(30)
        text: "‹"
        fontSize: root.fs(18)
        bold: false
        inactiveColor: Theme.chromeDark
        onClicked: root.trigger(loopHalveProxy)
    }
    Rectangle {
        x: root.px(140)
        y: root.py(150)
        width: root.px(162)
        height: root.py(30)
        radius: Theme.radius + 1
        color: Theme.chromeDark

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            readonly property real size: beatloopSizeProxy.value
            readonly property string sizeText: size >= 1 ? Math.round(size).toString()
                    : "1/" + Math.round(1 / Math.max(0.03125, size))
            text: sizeText + " " + qsTr("LOOP")
            color: loopEnabledProxy.value > 0 ? root.accent : Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(14)
        }
    }
    PButton {
        x: root.px(306)
        y: root.py(150)
        width: root.px(40)
        height: root.py(30)
        text: "›"
        fontSize: root.fs(18)
        bold: false
        inactiveColor: Theme.chromeDark
        onClicked: root.trigger(loopDoubleProxy)
    }
    DJJog {
        x: root.px(221) - width / 2
        y: root.py(312) - height / 2
        width: root.px(232)
        height: width
        group: root.group
        accent: root.accent
        loopAdjusting: root.loopAdjust > 0
        onLoopAdjustTurned: degrees => root.moveLoopPoint(degrees)
    }
    PButton {
        x: root.px(96)
        y: root.py(188)
        width: root.px(46)
        height: root.py(28)
        // Vinyl mode of the FLX4 jog: on, touching its top scratches; off,
        // the jog only bends the pitch. Only this skin has the key: leaving
        // the skin turns vinyl mode back on for the other skins.
        group: root.group
        key: "controller_vinyl_mode"
        toggle: true
        text: qsTr("VINYL")
        fontSize: root.fs(9)
        bold: false
        activeColor: root.accent
        Component.onDestruction: vinylModeProxy.value = 1
    }
    Mixxx.ControlProxy {
        id: vinylModeProxy

        group: root.group
        key: "controller_vinyl_mode"
    }
    PButton {
        x: root.px(300)
        y: root.py(188)
        width: root.px(46)
        height: root.py(28)
        group: root.group
        key: "reverseroll"
        // Right click latches the reverse play (reverse), the key stays lit
        displayKey: reverseProxy.value > 0 ? "reverse" : "reverseroll"
        rightClickKey: ""
        text: qsTr("REV")
        fontSize: root.fs(9)
        bold: false
        activeColor: root.accent
        onRightClicked: reverseProxy.value = reverseProxy.value > 0 ? 0 : 1
    }
    Mixxx.ControlProxy {
        id: reverseProxy

        group: root.group
        key: "reverse"
    }
    PButton {
        x: root.px(96)
        y: root.py(432)
        width: root.px(121)
        height: root.py(28)
        text: qsTr("IN ADJ")
        fontSize: root.fs(10)
        bold: false
        checked: root.loopAdjust === 1 && adjustBlink.on
        activeColor: root.accent
        textColor: loopEnabledProxy.value > 0 ? Theme.buttonText : Theme.textFaint
        onClicked: root.toggleLoopAdjust(1)

        // The wheel over the key also moves the point
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.NoButton
            onWheel: wheel => {
                if (root.loopAdjust !== 1) {
                    root.toggleLoopAdjust(1);
                }
                root.moveLoopPoint(wheel.angleDelta.y / 120 * 10);
            }
        }
    }
    PButton {
        x: root.px(225)
        y: root.py(432)
        width: root.px(121)
        height: root.py(28)
        text: qsTr("OUT ADJ")
        fontSize: root.fs(10)
        bold: false
        checked: root.loopAdjust === 2 && adjustBlink.on
        activeColor: root.accent
        textColor: loopEnabledProxy.value > 0 ? Theme.buttonText : Theme.textFaint
        onClicked: root.toggleLoopAdjust(2)

        // The wheel over the key also moves the point
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.NoButton
            onWheel: wheel => {
                if (root.loopAdjust !== 2) {
                    root.toggleLoopAdjust(2);
                }
                root.moveLoopPoint(wheel.angleDelta.y / 120 * 10);
            }
        }
    }

    // Column C: LOOP IN (4 BEAT on right click), LOOP OUT, RELOOP/EXIT
    PButton {
        x: root.bx(354)
        y: root.py(150)
        width: root.bw(114)
        height: root.py(30)
        group: root.group
        key: "loop_in"
        rightClickKey: "beatloop_4_activate"
        text: qsTr("LOOP IN")
        fontSize: root.fs(11)
        bold: false
        activeColor: root.accent
    }
    PButton {
        x: root.bx(476)
        y: root.py(150)
        width: root.bw(114)
        height: root.py(30)
        group: root.group
        key: "loop_out"
        text: qsTr("LOOP OUT")
        fontSize: root.fs(11)
        bold: false
        activeColor: root.accent
    }
    PButton {
        x: root.bx(598)
        y: root.py(150)
        width: root.bw(114)
        height: root.py(30)
        group: root.group
        key: "reloop_toggle"
        displayKey: "loop_enabled"
        text: qsTr("RELOOP/EXIT")
        fontSize: root.fs(11)
        bold: false
        activeColor: root.accent
    }

    // Pad mode tabs of the FLX4 (with SHIFT: the SHIFT modes)
    Repeater {
        model: [
            {"base": 0, "text": qsTr("HOT CUE"), "shiftText": qsTr("KEYBOARD")},
            {"base": 1, "text": qsTr("PAD FX1"), "shiftText": qsTr("PAD FX2")},
            {"base": 2, "text": qsTr("BEAT JUMP"), "shiftText": qsTr("BEAT LOOP")},
            {"base": 3, "text": qsTr("SAMPLER"), "shiftText": qsTr("KEY SHIFT")},
            {"base": 8, "text": qsTr("STEMS"), "shiftText": qsTr("STEM FX")}
        ]

        Rectangle {
            id: tab

            required property var modelData
            required property int index
            readonly property bool baseOn: root.padModeIndex === modelData.base
            readonly property bool shiftOn: (modelData.base < 4 &&
                    root.padModeIndex === modelData.base + 4 ||
                    modelData.base === 8 && root.padModeIndex === 9)
            readonly property bool on: baseOn || shiftOn

            // 5 tabs over the 358 px of the pads, 8 px apart
            x: root.bx(354 + index * 73.2)
            y: root.py(188)
            width: root.bw(65.2)
            height: root.py(28)
            radius: Theme.radius + 1
            color: on ? "#111214" : (tabMouse.containsMouse ? Theme.buttonHover : Theme.button)
            border.width: 1
            border.color: on ? root.accent : Qt.lighter(Theme.button, 1.25)

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                width: parent.width - 6
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: tab.shiftOn || (root.shift && !tab.baseOn) ? tab.modelData.shiftText : tab.modelData.text
                color: tab.on ? "white" : Theme.textDim
                font.family: Theme.fontFamily
                font.pixelSize: root.fs(11)
            }
            MouseArea {
                id: tabMouse

                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: Qt.PointingHandCursor
                onClicked: mouse => {
                    const shifted = root.shift || mouse.button === Qt.RightButton;
                    padModeProxy.value = tab.modelData.base +
                            (shifted && tab.modelData.base < 4 ? 4 : (tab.modelData.base === 8 && root.padModeIndex === 8 ? 1 : 0));
                }
            }
        }
    }

    // The 8 pads, they follow the pad mode like the controller
    FlxPads {
        x: root.bx(354)
        y: root.py(224)
        width: root.bw(358)
        height: root.py(198)
        group: root.group
        deckNumber: root.deckNumber
        mode: root.padModes[root.padModeIndex]
        shift: root.shift
        s: root.s
        columns: 4
    }

    // CUE n with CUE/LOOP CALL ‹ › (previous / next hot cue) and the pitch
    // bend − + of the jog side
    Rectangle {
        x: root.bx(354)
        y: root.py(430)
        width: root.bw(106)
        height: root.py(30)
        radius: Theme.radius + 1
        color: Theme.chromeDark

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            text: qsTr("CUE %1").arg(root.currentCue)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(13)
        }
    }
    PButton {
        x: root.bx(468)
        y: root.py(430)
        width: root.bw(56)
        height: root.py(30)
        text: "‹"
        fontSize: root.fs(18)
        bold: false
        inactiveColor: Theme.chromeDark
        onClicked: root.callHotcue(-1)
    }
    PButton {
        x: root.bx(532)
        y: root.py(430)
        width: root.bw(56)
        height: root.py(30)
        text: "›"
        fontSize: root.fs(18)
        bold: false
        inactiveColor: Theme.chromeDark
        onClicked: root.callHotcue(1)
    }
    PButton {
        x: root.bx(596)
        y: root.py(430)
        width: root.bw(54)
        height: root.py(30)
        group: root.group
        key: "rate_temp_down"
        text: "−"
        fontSize: root.fs(18)
        bold: false
        inactiveColor: Theme.chromeDark
    }
    PButton {
        x: root.bx(658)
        y: root.py(430)
        width: root.bw(54)
        height: root.py(30)
        group: root.group
        key: "rate_temp_up"
        text: "+"
        fontSize: root.fs(18)
        bold: false
        inactiveColor: Theme.chromeDark
    }

    // Column D: tempo in percent and the TEMPO fader
    Rectangle {
        x: root.rx(720)
        y: root.py(150)
        width: root.px(72)
        height: root.py(30)
        radius: Theme.radius + 1
        color: Theme.chromeDark

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            readonly property real percent: (rateRatioProxy.value - 1) * 100
            text: (percent > 0.005 ? "+" : (percent < -0.005 ? "-" : "")) + Math.abs(percent).toFixed(1) + "%"
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(12)
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onDoubleClicked: rateProxy.value = 0
        }
    }
    Item {
        x: root.rx(720)
        y: root.py(188)
        width: root.px(72)
        height: root.py(272)

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: root.px(8)
            height: parent.height
            radius: width / 2
            color: Theme.faderTrack
        }
        Repeater {
            model: 13

            Item {
                required property int index

                y: Math.round(root.py(8) + index * (parent.height - root.py(16)) / 12)
                width: parent.width
                height: 1

                Rectangle {
                    x: root.px(12)
                    width: index === 6 ? root.px(14) : root.px(9)
                    height: 1
                    color: index === 6 ? Theme.textDim : "#3a3d42"
                }
                Rectangle {
                    x: parent.width - root.px(12) - width
                    width: index === 6 ? root.px(14) : root.px(9)
                    height: 1
                    color: index === 6 ? Theme.textDim : "#3a3d42"
                }
            }
        }
        // Fill from the center to the handle in the deck color
        Rectangle {
            readonly property real middle: parent.height / 2
            readonly property real handleY: (rateProxy.value + 1) / 2 * (parent.height - tempoHandle.height) + tempoHandle.height / 2

            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.max(2, root.px(4))
            y: Math.min(middle, handleY)
            height: Math.abs(handleY - middle)
            color: root.accent
        }
        Rectangle {
            id: tempoHandle

            x: root.px(8)
            width: parent.width - root.px(16)
            height: root.py(18)
            y: Math.round((rateProxy.value + 1) / 2 * (parent.height - height))
            radius: Math.round(2 * root.s)
            gradient: Gradient {
                GradientStop { position: 0; color: "#3a3d42" }
                GradientStop { position: 1; color: "#26292d" }
            }
            border.width: 1
            border.color: "#4a4d52"

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Math.max(2, root.py(2))
                color: "#f2f2f2"
            }
        }
        MouseArea {
            property real lastY: 0

            anchors.fill: parent
            cursorShape: Qt.SizeVerCursor
            onPressed: mouse => lastY = mouse.y
            onPositionChanged: function(mouse) {
                const travel = Math.max(1, height - tempoHandle.height);
                const fine = (mouse.modifiers & Qt.ShiftModifier) ? 0.2 : 1.0;
                rateProxy.value = Math.max(-1, Math.min(1, rateProxy.value + (mouse.y - lastY) / travel * 2 * fine));
                lastY = mouse.y;
            }
            onDoubleClicked: rateProxy.value = 0
            onWheel: function(wheel) {
                const step = (wheel.modifiers & Qt.ShiftModifier) ? 0.0002 : 0.001;
                rateProxy.value = Math.max(-1, Math.min(1, rateProxy.value - wheel.angleDelta.y / 120 * step * 2));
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
