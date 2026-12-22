import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Theme"

// Full mixer of the FLX4 - DJ skin (EXIBIR > Mixer completo), with only the
// controls of the DDJ-FLX4. Reference pixels of a mixer 456 x 400, scaled by
// one factor (s) like the decks:
//   top           MASTER LEVEL | BROWSE ◄ ◉ ► | PHONES MIX
//   each channel  TRIM, HI, MID, LOW, CFX, the level, the VU, the CHANNEL
//                 FADER and the headphone CUE
//   middle        BEAT FX: ◄ ► (effect slot), FX SELECT, FX ON/OFF,
//                 CH 1 / CH 2 / CH 1&2 / MASTER and LEVEL/DEPTH
//   bottom        CROSSFADER
Item {
    id: root

    property real s: 1
    readonly property string beatFx: "[EffectRack1_EffectUnit1]"
    readonly property int focusedEffect: Math.max(1, Math.round(focusedEffectProxy.value))
    readonly property bool ch1: beatFxCh1Proxy.value > 0
    readonly property bool ch2: beatFxCh2Proxy.value > 0
    readonly property bool beatFxOn: fx1Enabled.value > 0 || fx2Enabled.value > 0 || fx3Enabled.value > 0

    function px(x) {
        return Math.round(x * root.s);
    }
    function py(y) {
        return Math.round(y * root.s);
    }
    function fs(size) {
        return Math.max(7, Math.round(size * root.s));
    }
    function trigger(proxy) {
        proxy.value = 1;
        proxy.value = 0;
    }
    // Channels of the BEAT FX, like BEAT FX CH SELECT: the master gets the
    // effect when no channel is selected
    function assignBeatFx(channel1, channel2, master) {
        beatFxCh1Proxy.value = channel1 ? 1 : 0;
        beatFxCh2Proxy.value = channel2 ? 1 : 0;
        beatFxMasterProxy.value = master || (!channel1 && !channel2) ? 1 : 0;
    }
    function changeFocusedEffect(steps) {
        focusedEffectProxy.value = (((root.focusedEffect - 1 + steps) % 3) + 3) % 3 + 1;
    }
    // BEAT FX ON/OFF: the whole chain on or off, like the controller
    function toggleBeatFx() {
        const enable = !root.beatFxOn;
        const effects = [fx1Enabled, fx2Enabled, fx3Enabled];
        const loaded = [fx1Loaded, fx2Loaded, fx3Loaded];
        for (let i = 0; i < 3; i++) {
            effects[i].value = enable && loaded[i].value > 0 ? 1 : 0;
        }
    }

    Mixxx.ControlProxy {
        id: focusedEffectProxy

        group: root.beatFx
        key: "focused_effect"
    }
    Mixxx.ControlProxy {
        id: nextEffectProxy

        group: "[EffectRack1_EffectUnit1_Effect" + root.focusedEffect + "]"
        key: "next_effect"
    }
    Mixxx.ControlProxy {
        id: beatFxCh1Proxy

        group: root.beatFx
        key: "group_[Channel1]_enable"
    }
    Mixxx.ControlProxy {
        id: beatFxCh2Proxy

        group: root.beatFx
        key: "group_[Channel2]_enable"
    }
    Mixxx.ControlProxy {
        id: beatFxMasterProxy

        group: root.beatFx
        key: "group_[Master]_enable"
    }
    Mixxx.ControlProxy {
        id: fx1Enabled

        group: "[EffectRack1_EffectUnit1_Effect1]"
        key: "enabled"
    }
    Mixxx.ControlProxy {
        id: fx2Enabled

        group: "[EffectRack1_EffectUnit1_Effect2]"
        key: "enabled"
    }
    Mixxx.ControlProxy {
        id: fx3Enabled

        group: "[EffectRack1_EffectUnit1_Effect3]"
        key: "enabled"
    }
    Mixxx.ControlProxy {
        id: fx1Loaded

        group: "[EffectRack1_EffectUnit1_Effect1]"
        key: "loaded"
    }
    Mixxx.ControlProxy {
        id: fx2Loaded

        group: "[EffectRack1_EffectUnit1_Effect2]"
        key: "loaded"
    }
    Mixxx.ControlProxy {
        id: fx3Loaded

        group: "[EffectRack1_EffectUnit1_Effect3]"
        key: "loaded"
    }
    Mixxx.ControlProxy {
        id: moveUpProxy

        group: "[Library]"
        key: "MoveUp"
    }
    Mixxx.ControlProxy {
        id: moveDownProxy

        group: "[Library]"
        key: "MoveDown"
    }
    Mixxx.ControlProxy {
        id: goToItemProxy

        group: "[Library]"
        key: "GoToItem"
    }
    Mixxx.ControlProxy {
        id: crossfaderProxy

        group: "[Master]"
        key: "crossfader"
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.chromeDark
        border.width: 1
        border.color: Theme.border
    }

    // MASTER LEVEL | BROWSE ◄ ◉ ► | PHONES MIX (0-50)
    Repeater {
        model: [
            {"x": 0, "key": "gain", "label": qsTr("MASTER LEVEL")},
            {"x": 342, "key": "headMix", "label": qsTr("PHONES MIX")}
        ]

        Rectangle {
            id: topKnob

            required property var modelData

            x: root.px(modelData.x)
            width: root.px(114)
            height: root.py(50)
            color: Theme.chrome

            DJKnob {
                anchors.horizontalCenter: parent.horizontalCenter
                y: root.py(3)
                width: root.px(28)
                height: root.py(28) + labelHeight
                group: "[Master]"
                key: topKnob.modelData.key
                label: topKnob.modelData.label
                fontSize: root.fs(9)
            }
        }
    }
    Repeater {
        model: [
            {"x": 118, "text": "◀", "up": true},
            {"x": 298, "text": "▶", "up": false}
        ]

        Text {
            renderType: Text.NativeRendering
            id: arrow

            required property var modelData

            x: root.px(modelData.x)
            width: root.px(40)
            height: root.py(50)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: modelData.text
            color: arrowMouse.pressed ? "white" : Theme.buttonText
            font.pixelSize: root.fs(16)

            MouseArea {
                id: arrowMouse

                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.trigger(arrow.modelData.up ? moveUpProxy : moveDownProxy)
            }
        }
    }
    PButton {
        x: root.px(162)
        y: root.py(6)
        width: root.px(132)
        height: root.py(38)
        text: qsTr("BROWSE") + "  ◉"
        fontSize: root.fs(11)
        bold: false
        onClicked: root.trigger(goToItemProxy)

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.NoButton
            onWheel: wheel => root.trigger(wheel.angleDelta.y > 0 ? moveUpProxy : moveDownProxy)
        }
    }

    // TRIM, HI, MID, LOW, CFX of each channel, the label below each knob
    Repeater {
        model: 2

        Item {
            id: channel

            required property int index
            readonly property string group: "[Channel" + (index + 1) + "]"

            x: root.px(index === 0 ? 0 : 342)
            y: root.py(54)
            width: root.px(114)
            height: root.py(292)

            Repeater {
                model: [
                    {"label": qsTr("TRIM"), "group": channel.group, "key": "pregain"},
                    {"label": qsTr("HI"), "group": "[EqualizerRack1_" + channel.group + "_Effect1]", "key": "parameter3"},
                    {"label": qsTr("MID"), "group": "[EqualizerRack1_" + channel.group + "_Effect1]", "key": "parameter2"},
                    {"label": qsTr("LOW"), "group": "[EqualizerRack1_" + channel.group + "_Effect1]", "key": "parameter1"},
                    {"label": qsTr("CFX"), "group": "[QuickEffectRack1_" + channel.group + "]", "key": "super1"}
                ]

                DJKnob {
                    required property var modelData
                    required property int index

                    anchors.horizontalCenter: parent.horizontalCenter
                    y: root.py(index * 58)
                    width: root.px(40)
                    height: root.py(40) + labelHeight
                    group: modelData.group
                    key: modelData.key
                    label: modelData.label
                    fontSize: root.fs(10)
                }
            }
        }
    }

    // Middle: levels, VU meters, channel faders, LEVEL/DEPTH, headphone CUE
    // and the BEAT FX keys (50-346)
    Rectangle {
        id: middle

        x: root.px(114)
        y: root.py(50)
        width: root.px(228)
        height: root.py(296)
        color: Theme.background

        Repeater {
            model: 2

            Item {
                id: strip

                required property int index
                readonly property string group: "[Channel" + (index + 1) + "]"
                readonly property bool isLeft: index === 0

                anchors.fill: parent

                Mixxx.ControlProxy {
                    id: pregainProxy

                    group: strip.group
                    key: "pregain"
                }
                Mixxx.ControlProxy {
                    id: volumeProxy

                    group: strip.group
                    key: "volume"
                }
                Text {
                    renderType: Text.NativeRendering
                    readonly property real db: 20 * Math.log(Math.max(0.0001, pregainProxy.value)) / Math.LN10

                    x: root.px(strip.isLeft ? 8 : 116)
                    y: root.py(5)
                    width: root.px(104)
                    horizontalAlignment: strip.isLeft ? Text.AlignLeft : Text.AlignRight
                    text: (db >= 0.05 ? "+" : (db <= -0.05 ? "-" : "")) + Math.abs(db).toFixed(1) + " dB"
                    color: strip.isLeft ? Theme.accentLight : "#ff4a52"
                    font.family: Theme.fontFamily
                    font.pixelSize: root.fs(12)
                }
                PVuMeter {
                    x: root.px(strip.isLeft ? 12 : 204)
                    y: root.py(26)
                    width: root.px(12)
                    height: root.py(118)
                    group: strip.group
                    segments: 22
                    classicColors: true
                }
                // CHANNEL FADER
                Item {
                    x: root.px(strip.isLeft ? 32 : 164)
                    y: root.py(26)
                    width: root.px(32)
                    height: root.py(118)

                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Math.max(2, root.px(4))
                        height: parent.height
                        radius: width / 2
                        color: Theme.faderTrack
                    }
                    Repeater {
                        model: 9

                        Rectangle {
                            required property int index

                            anchors.horizontalCenter: parent.horizontalCenter
                            y: Math.round(index * (parent.height - 1) / 8)
                            width: root.px(18)
                            height: 1
                            color: "#3a3d42"
                        }
                    }
                    Rectangle {
                        id: faderHandle

                        width: parent.width
                        height: root.py(12)
                        y: Math.round((1 - volumeProxy.value) * (parent.height - height))
                        radius: Math.round(2 * root.s)
                        gradient: Gradient {
                            GradientStop { position: 0; color: "#ffffff" }
                            GradientStop { position: 1; color: "#c9cbce" }
                        }
                        border.width: 1
                        border.color: Theme.chromeDark

                        Rectangle {
                            anchors.centerIn: parent
                            width: parent.width - 6
                            height: 1
                            color: "#555"
                        }
                    }
                    MouseArea {
                        property real lastY: 0

                        anchors.fill: parent
                        cursorShape: Qt.SizeVerCursor
                        onPressed: mouse => lastY = mouse.y
                        onPositionChanged: function(mouse) {
                            const travel = Math.max(1, height - faderHandle.height);
                            volumeProxy.value = Math.max(0, Math.min(1, volumeProxy.value - (mouse.y - lastY) / travel));
                            lastY = mouse.y;
                        }
                        onDoubleClicked: volumeProxy.value = 1
                        onWheel: wheel => {
                            volumeProxy.value = Math.max(0, Math.min(1, volumeProxy.value + wheel.angleDelta.y / 120 * 0.05));
                        }
                    }
                }
                // Headphone CUE of the channel
                PButton {
                    x: root.px(strip.isLeft ? 8 : 116)
                    y: root.py(152)
                    width: root.px(104)
                    height: root.py(24)
                    group: strip.group
                    key: "pfl"
                    toggle: true
                    text: qsTr("CUE")
                    fontSize: root.fs(11)
                    bold: false
                    activeColor: Theme.deckAccent(strip.index + 1)
                }
            }
        }

        // LEVEL/DEPTH of the BEAT FX, between the channel faders
        DJKnob {
            anchors.horizontalCenter: parent.horizontalCenter
            y: root.py(40)
            width: root.px(36)
            height: root.py(36) + labelHeight
            group: root.beatFx
            key: "mix"
            resetParameter: 0
            label: qsTr("LEVEL/DEPTH")
            fontSize: root.fs(8)
        }

        // BEAT FX keys, two columns of four
        Repeater {
            model: [
                {"text": qsTr("BEAT FX ◄"), "action": "left"},
                {"text": qsTr("BEAT FX ►"), "action": "right"},
                {"text": qsTr("FX SELECT"), "action": "select"},
                {"text": qsTr("FX ON/OFF"), "action": "onoff"},
                {"text": qsTr("CH 1"), "action": "ch1"},
                {"text": qsTr("CH 2"), "action": "ch2"},
                {"text": qsTr("CH 1&2"), "action": "both"},
                {"text": qsTr("MASTER"), "action": "master"}
            ]

            PButton {
                id: fxKey

                required property var modelData
                required property int index

                x: root.px(index % 2 === 0 ? 8 : 116)
                y: root.py(184 + Math.floor(index / 2) * 28)
                width: root.px(104)
                height: root.py(24)
                text: modelData.action === "select" ? qsTr("FX SELECT") + " " + root.focusedEffect : modelData.text
                fontSize: root.fs(10)
                bold: false
                activeColor: Theme.accent
                checked: {
                    switch (modelData.action) {
                    case "onoff":
                        return root.beatFxOn;
                    case "ch1":
                        return root.ch1 && !root.ch2;
                    case "ch2":
                        return root.ch2 && !root.ch1;
                    case "both":
                        return root.ch1 && root.ch2;
                    case "master":
                        return !root.ch1 && !root.ch2;
                    default:
                        return false;
                    }
                }
                onClicked: {
                    switch (modelData.action) {
                    case "left":
                        root.changeFocusedEffect(-1);
                        break;
                    case "right":
                        root.changeFocusedEffect(1);
                        break;
                    case "select":
                        root.trigger(nextEffectProxy);
                        break;
                    case "onoff":
                        root.toggleBeatFx();
                        break;
                    case "ch1":
                        root.assignBeatFx(true, false, false);
                        break;
                    case "ch2":
                        root.assignBeatFx(false, true, false);
                        break;
                    case "both":
                        root.assignBeatFx(true, true, false);
                        break;
                    case "master":
                        root.assignBeatFx(false, false, true);
                        break;
                    }
                }
            }
        }
    }

    // CROSSFADER (350-400)
    Item {
        id: xfader

        x: root.px(108)
        width: root.px(240)
        y: root.py(352)
        height: root.py(30)

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: root.py(6)
            radius: height / 2
            color: Theme.faderTrack
        }
        Repeater {
            model: 9

            Item {
                required property int index

                x: Math.round(4 + index * (xfader.width - 8) / 8)
                width: 1
                height: xfader.height

                Rectangle {
                    width: 1
                    height: root.py(6)
                    color: "#3a3d42"
                }
                Rectangle {
                    y: xfader.height - root.py(6)
                    width: 1
                    height: root.py(6)
                    color: "#3a3d42"
                }
            }
        }
        Rectangle {
            id: xHandle

            width: Math.max(6, root.px(12))
            height: parent.height
            x: Math.round((crossfaderProxy.value + 1) / 2 * (parent.width - width))
            radius: Math.round(2 * root.s)
            gradient: Gradient {
                GradientStop { position: 0; color: "#ffffff" }
                GradientStop { position: 1; color: "#c9cbce" }
            }
            border.width: 1
            border.color: Theme.chromeDark
        }
        MouseArea {
            property real lastX: 0

            anchors.fill: parent
            cursorShape: Qt.SizeHorCursor
            onPressed: mouse => lastX = mouse.x
            onPositionChanged: function(mouse) {
                const travel = Math.max(1, width - xHandle.width);
                crossfaderProxy.value = Math.max(-1, Math.min(1, crossfaderProxy.value + (mouse.x - lastX) / travel * 2));
                lastX = mouse.x;
            }
            onDoubleClicked: crossfaderProxy.value = 0
        }
    }
    Text {
        renderType: Text.NativeRendering
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.py(384)
        text: qsTr("CROSSFADER")
        color: Theme.textFaint
        font.family: Theme.fontFamily
        font.pixelSize: root.fs(9)
    }
}
