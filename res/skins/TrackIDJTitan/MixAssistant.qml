import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import "Controls"
import "Theme"

// Mix assistant in the top bar, right of the logo:
// - ⇄ MIX: automatic mix, on until pressed again. It picks the tracks that
//   fit the music that plays (tempo and key), loads them into deck 1 and 2,
//   syncs them and mixes one into the other (the Auto DJ of the app).
// - GRAVES: shows while the real lows of both decks sound together (kicks
//   and basses pile up). Only a warning: it never touches the EQ, the
//   volume or any knob of the DJ.
Row {
    id: root

    property real s: 1
    property int buttonHeight: 22

    // Lows of both decks together, held for a moment (no flicker)
    property bool clash: false
    property int clashTicks: 0
    property int quietTicks: 0
    readonly property bool autoMix: autoMixProxy.value > 0

    spacing: Math.round(8 * root.s)

    DeckWatch {
        id: deck1

        group: "[Channel1]"
        crossfader: xfProxy.value
    }
    DeckWatch {
        id: deck2

        group: "[Channel2]"
        crossfader: xfProxy.value
    }
    Mixxx.ControlProxy {
        id: xfProxy

        group: "[Master]"
        key: "crossfader"
    }
    Mixxx.ControlProxy {
        id: autoMixProxy

        group: "[AutoDJ]"
        key: "pulse_auto_mix"
    }

    // Bass clash: checked 10 times a second
    Timer {
        interval: 100
        repeat: true
        running: true
        onTriggered: {
            // Lows that really sound: bass in the music at this point (not
            // an intro of hi-hats or a break) and the low knob up
            deck1.updateBass();
            deck2.updateBass();
            const lows1 = deck1.hasBass && deck1.lowKnobUp && !deck1.lowKilled;
            const lows2 = deck2.hasBass && deck2.lowKnobUp && !deck2.lowKilled;
            const together = deck1.audible && deck2.audible && lows1 && lows2;
            if (together) {
                root.clashTicks += 1;
                root.quietTicks = 0;
            } else {
                root.quietTicks += 1;
                root.clashTicks = 0;
            }
            if (!root.clash && root.clashTicks >= 4) {
                root.clash = true;
            } else if (root.clash && root.quietTicks >= 6) {
                root.clash = false;
            }
        }
    }

    // On: the automatic mix runs until it is pressed again
    PButton {
        anchors.verticalCenter: parent.verticalCenter
        height: root.buttonHeight
        width: Math.round(66 * root.s)
        text: qsTr("⇄ MIX")
        fontSize: Math.round(10 * root.s)
        checked: root.autoMix
        activeColor: Theme.deckMarkColor(deck1.playing && !deck2.playing ? 2 : 1)
        activeTextColor: "#ffffff"
        onClicked: autoMixProxy.value = root.autoMix ? 0 : 1
    }

    // Lows together: a red pill that pulses gently while it lasts
    Rectangle {
        id: clashPill

        anchors.verticalCenter: parent.verticalCenter
        height: root.buttonHeight
        width: clashText.implicitWidth + Math.round(16 * root.s)
        radius: height / 2
        color: root.clash ? "#e5302f" : Theme.button
        border.width: 1
        border.color: root.clash ? "#ff6b5e" : Theme.buttonBorder
        opacity: root.clash ? 1.0 : 0.55

        Behavior on color {
            ColorAnimation {
                duration: 120
            }
        }
        SequentialAnimation on scale {
            running: root.clash
            loops: Animation.Infinite
            onStopped: clashPill.scale = 1.0

            NumberAnimation {
                to: 1.06
                duration: 380
                easing.type: Easing.InOutSine
            }
            NumberAnimation {
                to: 1.0
                duration: 380
                easing.type: Easing.InOutSine
            }
        }

        Text {
            renderType: Text.NativeRendering
            id: clashText

            anchors.centerIn: parent
            text: root.clash ? qsTr("BASS CLASH") : qsTr("BASS OK")
            color: root.clash ? "#ffffff" : Theme.textDim
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(10 * root.s)
            font.bold: true
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            ToolTip.visible: containsMouse
            ToolTip.delay: 400
            ToolTip.text: qsTr("Warns when the lows of both decks play together. Only a warning: it does not touch the EQ, the volume or the knobs.")
        }
    }
}
