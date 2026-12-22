import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../Controls"
import "../Theme"
import "../../../qml/Effects" as SharedEffects

// The mixer of the DDJ-FLX4, laid out like the hardware:
//   LOAD ⇄            BACK            LOAD VIEW
//   MIC        | TRIM HI MID LOW CFX | VU | TRIM HI MID LOW CFX | MASTER, CUE
//   SMART CFX  |     (channel 1)     |    |     (channel 2)     | BEAT FX
//   MIX, LEVEL |                     |    |                     | ...
//   SMART FADE | CUE  fader 1        |    | CUE  fader 2        | ON/OFF
//                         crossfader
Rectangle {
    id: root

    property real s: 1
    // The knobs shrink on short windows so the faders and the crossfader
    // always fit below them
    // Everything else of the mixer needs about 300 px (at 100 %), the 6
    // knobs of a channel strip share the rest
    readonly property real knobSize: Math.max(20, Math.min(Math.round(40 * root.s),
            Math.round((root.height - 300 * root.s) / 6)))
    readonly property real smallText: Math.max(8, Math.round(9 * root.s))
    readonly property real labelText: Math.max(8, Math.round(10 * root.s))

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
    clip: true

    // Knob with its label above, like the print of the mixer
    component Knob: Column {
        id: knob

        required property string group
        required property string key
        property string label: ""
        property real resetParameter: 0.5
        property bool bipolar: true
        property real size: 32
        property real textSize: 10

        spacing: 0

        Text {
            renderType: Text.NativeRendering
            anchors.horizontalCenter: parent.horizontalCenter
            visible: knob.label !== ""
            text: knob.label
            color: Theme.flxLabel
            font.family: Theme.fontFamily
            font.pixelSize: knob.textSize
            font.bold: true
        }
        PKnob {
            anchors.horizontalCenter: parent.horizontalCenter
            width: knob.size
            height: knob.size
            group: knob.group
            key: knob.key
            resetParameter: knob.resetParameter
            bipolar: knob.bipolar
            arcColor: Theme.flxOrange
        }
    }

    // Library browsing and loading
    Mixxx.ControlProxy {
        id: moveVerticalProxy

        group: "[Library]"
        key: "MoveVertical"
    }
    Mixxx.ControlProxy {
        id: goToItemProxy

        group: "[Library]"
        key: "GoToItem"
    }
    Mixxx.ControlProxy {
        id: moveFocusProxy

        group: "[Library]"
        key: "MoveFocusBackward"
    }
    Mixxx.ControlProxy {
        id: load1Proxy

        group: "[Channel1]"
        key: "LoadSelectedTrack"
    }
    Mixxx.ControlProxy {
        id: load2Proxy

        group: "[Channel2]"
        key: "LoadSelectedTrack"
    }
    Mixxx.ControlProxy {
        id: libraryMaximizedProxy

        group: "[Skin]"
        key: "djpros_library_maximized"
    }
    Mixxx.ControlProxy {
        id: sidebarHiddenProxy

        group: "[Skin]"
        key: "djpros_sidebar_hidden"
    }
    // SMART CFX, SMART FADER, master CUE
    Mixxx.ControlProxy {
        id: quickFx1Proxy

        group: "[QuickEffectRack1_[Channel1]]"
        key: "enabled"
    }
    Mixxx.ControlProxy {
        id: quickFx2Proxy

        group: "[QuickEffectRack1_[Channel2]]"
        key: "enabled"
    }
    Mixxx.ControlProxy {
        id: crossfaderProxy

        group: "[Master]"
        key: "crossfader"
    }
    Mixxx.ControlProxy {
        id: clockBpmProxy

        group: "[InternalClock]"
        key: "bpm"
    }
    Mixxx.ControlProxy {
        id: headMixProxy

        group: "[Master]"
        key: "headMix"
    }
    Mixxx.ControlProxy {
        id: pfl1Proxy

        group: "[Channel1]"
        key: "pfl"
    }
    Mixxx.ControlProxy {
        id: pfl2Proxy

        group: "[Channel2]"
        key: "pfl"
    }
    // BEAT FX (effect unit 1, its first effect)
    Mixxx.ControlProxy {
        id: fxCh1Proxy

        group: "[EffectRack1_EffectUnit1]"
        key: "group_[Channel1]_enable"
    }
    Mixxx.ControlProxy {
        id: fxCh2Proxy

        group: "[EffectRack1_EffectUnit1]"
        key: "group_[Channel2]_enable"
    }
    Mixxx.ControlProxy {
        id: fxEnabledProxy

        group: "[EffectRack1_EffectUnit1_Effect1]"
        key: "enabled"
    }
    Mixxx.ControlProxy {
        id: fxNextProxy

        group: "[EffectRack1_EffectUnit1_Effect1]"
        key: "next_effect"
    }
    Mixxx.ControlProxy {
        id: fxPrevProxy

        group: "[EffectRack1_EffectUnit1_Effect1]"
        key: "prev_effect"
    }
    Mixxx.ControlProxy {
        id: fxMetaProxy

        group: "[EffectRack1_EffectUnit1_Effect1]"
        key: "meta"
    }

    function trigger(proxy) {
        proxy.value = 1;
        proxy.value = 0;
    }

    // SMART FADER: crossfades to the other deck over 8 beats of the tempo
    property real smartFadeFrom: 0
    property real smartFadeTo: 0
    property real smartFadeProgress: 1
    readonly property bool smartFading: smartFadeTimer.running
    function startSmartFade() {
        root.smartFadeFrom = crossfaderProxy.value;
        root.smartFadeTo = crossfaderProxy.value <= 0 ? 1 : -1;
        root.smartFadeProgress = 0;
        smartFadeTimer.start();
    }
    Timer {
        id: smartFadeTimer

        interval: 20
        repeat: true
        onTriggered: {
            const bpm = clockBpmProxy.value > 0 ? clockBpmProxy.value : 124;
            const duration = 8 * 60 / bpm * 1000;
            root.smartFadeProgress = Math.min(1, root.smartFadeProgress + interval / duration);
            crossfaderProxy.value = root.smartFadeFrom +
                    (root.smartFadeTo - root.smartFadeFrom) * root.smartFadeProgress;
            if (root.smartFadeProgress >= 1) {
                stop();
            }
        }
    }

    // Master CUE: headphones on the main mix, back to the previous mix
    property real savedHeadMix: -1
    function toggleMasterCue() {
        if (headMixProxy.value > 0.95) {
            headMixProxy.value = root.savedHeadMix;
        } else {
            root.savedHeadMix = headMixProxy.value;
            headMixProxy.value = 1;
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(10 * root.s)
        spacing: Math.round(6 * root.s)

        // LOAD ⇄ | BACK | LOAD VIEW
        RowLayout {
            Layout.fillWidth: true
            spacing: Math.round(8 * root.s)

            FlxKey {
                Layout.fillWidth: true
                s: root.s
                text: "LOAD"
                keyWidth: Math.round(54 * root.s)
                keyHeight: Math.round(22 * root.s)
                shiftCaption: "⇄"
                onPressed: root.trigger(load1Proxy)
                // ⇄: hide or show the folders of the library
                onRightClicked: sidebarHiddenProxy.value = sidebarHiddenProxy.value > 0 ? 0 : 1
            }
            Column {
                Layout.alignment: Qt.AlignHCenter
                spacing: 1

                // BACK: turn to browse, press to open, right click to go back
                Rectangle {
                    id: browseKnob

                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.round(34 * root.s)
                    height: width
                    radius: width / 2
                    color: "#f1efeb"
                    border.color: "#bdb9b2"
                    border.width: 2

                    Repeater {
                        model: 12

                        Rectangle {
                            required property int index

                            x: browseKnob.width / 2 - 1
                            y: 2
                            width: 2
                            height: 4
                            color: "#8f8c86"
                            transform: Rotation {
                                origin.x: 1
                                origin.y: browseKnob.height / 2 - 2
                                angle: index * 30
                            }
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: function(mouse) {
                            if (mouse.button === Qt.RightButton) {
                                root.trigger(moveFocusProxy);
                            } else {
                                root.trigger(goToItemProxy);
                            }
                        }
                        onWheel: function(wheel) {
                            moveVerticalProxy.value = wheel.angleDelta.y > 0 ? -1 : 1;
                        }
                    }
                }
                Text {
                    renderType: Text.NativeRendering
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "BACK"
                    color: Theme.flxLabel
                    font.family: Theme.fontFamily
                    font.pixelSize: root.labelText
                    font.bold: true
                }
            }
            FlxKey {
                Layout.fillWidth: true
                s: root.s
                text: "LOAD"
                keyWidth: Math.round(54 * root.s)
                keyHeight: Math.round(22 * root.s)
                shiftCaption: "VIEW"
                onPressed: root.trigger(load2Proxy)
                // VIEW: library over the whole window
                onRightClicked: libraryMaximizedProxy.value = libraryMaximizedProxy.value > 0 ? 0 : 1
            }
        }

        // Knob section
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Math.round(6 * root.s)

            // MIC, SMART CFX, headphones MIX and LEVEL
            ColumnLayout {
                Layout.preferredWidth: Math.round(60 * root.s)
                Layout.maximumWidth: Math.round(60 * root.s)
                Layout.fillHeight: true
                spacing: Math.round(4 * root.s)

                Knob {
                    Layout.alignment: Qt.AlignHCenter
                    group: "[Microphone]"
                    key: "pregain"
                    label: "MIC LEVEL"
                    bipolar: false
                    size: root.knobSize
                    textSize: root.smallText
                }
                FlxKey {
                    Layout.alignment: Qt.AlignHCenter
                    style: "outline"
                    s: root.s
                    text: "CFX"
                    keyWidth: Math.round(40 * root.s)
                    keyHeight: Math.round(22 * root.s)
                    shiftCaption: "SMART"
                    lit: quickFx1Proxy.value > 0 || quickFx2Proxy.value > 0
                    onPressed: {
                        const on = !(quickFx1Proxy.value > 0 || quickFx2Proxy.value > 0);
                        quickFx1Proxy.value = on ? 1 : 0;
                        quickFx2Proxy.value = on ? 1 : 0;
                    }
                }
                Knob {
                    Layout.alignment: Qt.AlignHCenter
                    group: "[Master]"
                    key: "headMix"
                    label: "🎧 MIX"
                    size: root.knobSize
                    textSize: root.smallText
                }
                Knob {
                    Layout.alignment: Qt.AlignHCenter
                    group: "[Master]"
                    key: "headGain"
                    label: "🎧 LEVEL"
                    bipolar: false
                    size: root.knobSize
                    textSize: root.smallText
                }
                Item {
                    Layout.fillHeight: true
                }
                FlxKey {
                    Layout.alignment: Qt.AlignHCenter
                    style: "outline"
                    s: root.s
                    text: "FADER"
                    keyWidth: Math.round(46 * root.s)
                    keyHeight: Math.round(22 * root.s)
                    shiftCaption: "SMART"
                    lit: root.smartFading
                    onPressed: root.smartFading ? smartFadeTimer.stop() : root.startSmartFade()
                }
            }

            // Channel 1, the meters, channel 2
            Repeater {
                model: [1, 0, 2]

                ColumnLayout {
                    id: strip

                    required property int modelData
                    // The meters column (0) has hidden controls: they use channel 1
                    readonly property string group: "[Channel" + (modelData === 0 ? 1 : modelData) + "]"

                    Layout.fillWidth: modelData !== 0
                    Layout.preferredWidth: modelData === 0 ? Math.round(18 * root.s) : Math.round(56 * root.s)
                    Layout.maximumWidth: modelData === 0 ? Math.round(18 * root.s) : Math.round(90 * root.s)
                    Layout.fillHeight: true
                    spacing: Math.round(3 * root.s)

                    // Level meters of both channels, between the strips
                    Row {
                        Layout.fillHeight: true
                        Layout.alignment: Qt.AlignHCenter
                        visible: strip.modelData === 0
                        spacing: 2

                        PVuMeter {
                            width: Math.round(6 * root.s)
                            height: parent.height
                            group: "[Channel1]"
                            segments: 15
                        }
                        PVuMeter {
                            width: Math.round(6 * root.s)
                            height: parent.height
                            group: "[Channel2]"
                            segments: 15
                        }
                    }

                    Knob {
                        Layout.alignment: Qt.AlignHCenter
                        visible: strip.modelData !== 0
                        group: strip.group
                        key: "pregain"
                        label: "TRIM"
                        size: root.knobSize
                        textSize: root.smallText
                    }
                    Repeater {
                        model: [
                            {key: "parameter3", label: "HI"},
                            {key: "parameter2", label: "MID"},
                            {key: "parameter1", label: "LOW"}
                        ]

                        Knob {
                            required property var modelData

                            Layout.alignment: Qt.AlignHCenter
                            visible: strip.modelData !== 0
                            group: "[EqualizerRack1_" + strip.group + "_Effect1]"
                            key: modelData.key
                            label: modelData.label
                            size: root.knobSize
                            textSize: root.smallText
                        }
                    }
                    Knob {
                        Layout.alignment: Qt.AlignHCenter
                        visible: strip.modelData !== 0
                        group: "[QuickEffectRack1_" + strip.group + "]"
                        key: "super1"
                        label: "CFX"
                        size: root.knobSize
                        textSize: root.smallText
                    }
                    FlxKey {
                        Layout.alignment: Qt.AlignHCenter
                        visible: strip.modelData !== 0
                        style: "outline"
                        s: root.s
                        text: "CUE"
                        keyWidth: Math.round(42 * root.s)
                        keyHeight: Math.round(20 * root.s)
                        lit: strip.modelData === 1 ? pfl1Proxy.value > 0 : pfl2Proxy.value > 0
                        onPressed: {
                            const proxy = strip.modelData === 1 ? pfl1Proxy : pfl2Proxy;
                            proxy.value = proxy.value > 0 ? 0 : 1;
                        }
                    }
                    Text {
                        renderType: Text.NativeRendering
                        Layout.alignment: Qt.AlignHCenter
                        visible: strip.modelData !== 0
                        text: strip.modelData
                        color: Theme.flxLabel
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(13 * root.s)
                        font.bold: true
                    }
                    FlxFader {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.fillHeight: true
                        Layout.minimumHeight: Math.round(50 * root.s)
                        Layout.preferredHeight: Math.round(96 * root.s)
                        visible: strip.modelData !== 0
                        group: strip.group
                        s: root.s
                    }
                }
            }

            // MASTER LEVEL, master CUE and BEAT FX
            ColumnLayout {
                Layout.preferredWidth: Math.round(88 * root.s)
                Layout.maximumWidth: Math.round(88 * root.s)
                Layout.fillHeight: true
                spacing: Math.round(3 * root.s)

                Knob {
                    Layout.alignment: Qt.AlignHCenter
                    group: "[Master]"
                    key: "gain"
                    label: "MASTER LEVEL"
                    bipolar: false
                    resetParameter: 1.0
                    size: root.knobSize
                    textSize: root.smallText
                }
                FlxKey {
                    Layout.alignment: Qt.AlignHCenter
                    style: "outline"
                    s: root.s
                    text: "CUE"
                    keyWidth: Math.round(42 * root.s)
                    keyHeight: Math.round(20 * root.s)
                    lit: headMixProxy.value > 0.95
                    onPressed: root.toggleMasterCue()
                }
                Text {
                    renderType: Text.NativeRendering
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: Math.round(4 * root.s)
                    text: "BEAT FX"
                    color: Theme.flxLabel
                    font.family: Theme.fontFamily
                    font.pixelSize: root.labelText
                    font.bold: true
                }
                // The effect of the BEAT FX (click to choose another)
                SharedEffects.EffectSelector {
                    id: fxSelector

                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.round(20 * root.s)
                    slot: Mixxx.EffectsManager.getEffectSlot(1, 1)
                    font.pixelSize: root.smallText

                    background: Rectangle {
                        color: "#f2f1ed"
                        border.color: Theme.flxKeyBorder
                        radius: 2
                    }
                    indicator: Item {
                    }
                    contentItem: Text {
                        text: fxSelector.displayText
                        color: Theme.flxOrange
                        font.family: Theme.fontFamily
                        font.pixelSize: root.smallText
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                }
                // Channel of the BEAT FX: 1, 2 or both
                Row {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 2

                    Repeater {
                        model: [
                            {text: "1", ch1: true, ch2: false},
                            {text: "2", ch1: false, ch2: true},
                            {text: "1&2", ch1: true, ch2: true}
                        ]

                        FlxKey {
                            required property var modelData

                            s: root.s
                            text: modelData.text
                            keyWidth: Math.round(modelData.text.length > 1 ? 26 : 18) * root.s
                            keyHeight: Math.round(16 * root.s)
                            lit: (fxCh1Proxy.value > 0) === modelData.ch1 && (fxCh2Proxy.value > 0) === modelData.ch2
                            onPressed: {
                                fxCh1Proxy.value = modelData.ch1 ? 1 : 0;
                                fxCh2Proxy.value = modelData.ch2 ? 1 : 0;
                            }
                        }
                    }
                }
                // FX SELECT ▼ ▲
                Text {
                    renderType: Text.NativeRendering
                    Layout.alignment: Qt.AlignHCenter
                    text: "FX SELECT"
                    color: Theme.flxShiftLabel
                    font.family: Theme.fontFamily
                    font.pixelSize: root.smallText
                }
                Row {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 3

                    FlxKey {
                        s: root.s
                        text: "▼"
                        keyWidth: Math.round(24 * root.s)
                        keyHeight: Math.round(16 * root.s)
                        onPressed: root.trigger(fxPrevProxy)
                    }
                    FlxKey {
                        s: root.s
                        text: "▲"
                        keyWidth: Math.round(24 * root.s)
                        keyHeight: Math.round(16 * root.s)
                        onPressed: root.trigger(fxNextProxy)
                    }
                }
                // BEAT ◀ ▶: beat length of the effect (its meta knob)
                Text {
                    renderType: Text.NativeRendering
                    Layout.alignment: Qt.AlignHCenter
                    text: "BEAT"
                    color: Theme.flxShiftLabel
                    font.family: Theme.fontFamily
                    font.pixelSize: root.smallText
                }
                Row {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 3

                    FlxKey {
                        s: root.s
                        text: "◀"
                        keyWidth: Math.round(24 * root.s)
                        keyHeight: Math.round(16 * root.s)
                        shiftCaption: "AUTO"
                        onPressed: fxMetaProxy.value = Math.max(0, fxMetaProxy.value - 0.125)
                    }
                    FlxKey {
                        s: root.s
                        text: "▶"
                        keyWidth: Math.round(24 * root.s)
                        keyHeight: Math.round(16 * root.s)
                        shiftCaption: "TAP"
                        onPressed: fxMetaProxy.value = Math.min(1, fxMetaProxy.value + 0.125)
                    }
                }
                Knob {
                    Layout.alignment: Qt.AlignHCenter
                    group: "[EffectRack1_EffectUnit1]"
                    key: "mix"
                    label: "LEVEL/DEPTH"
                    bipolar: false
                    resetParameter: 1
                    size: root.knobSize
                    textSize: root.smallText
                }
                Item {
                    Layout.fillHeight: true
                }
                FlxKey {
                    Layout.alignment: Qt.AlignHCenter
                    style: "round"
                    s: root.s
                    keyHeight: Math.round(30 * root.s)
                    caption: "ON/OFF"
                    shiftCaption: "RELEASE FX"
                    lit: fxEnabledProxy.value > 0
                    onPressed: fxEnabledProxy.value = fxEnabledProxy.value > 0 ? 0 : 1
                }
            }
        }

        // Crossfader
        Crossfader {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: Math.round(4 * root.s)
            Layout.preferredWidth: Math.round(190 * root.s)
            Layout.preferredHeight: Math.round(26 * root.s)
        }
    }
}
