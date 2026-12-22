import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import "../Controls"
import "../Theme"

// Beat FX of an effect slot, like the display of a Pioneer mixer:
//   ◀  ECHO · 1/2  ▶
// The name and the beat value follow BEAT FX SELECT and BEAT ◀ ▶ of the
// controller; clicking the arrows changes the beat value, clicking the name
// goes to the next Beat FX. Empty when the slot holds another effect.
// The names and values are those of src/effects/beatfx.h, in its order.
Item {
    id: root

    required property string slotGroup
    property real s: 1

    readonly property var names: ["DELAY", "ECHO", "PING PONG", "SPIRAL", "HELIX", "REVERB", "SHIMMER", "FLANGER", "PHASER", "FILTER", "TRANS", "ROLL", "PITCH", "VINYL BRAKE"]
    readonly property var echoBeats: ["1/8", "1/4", "1/2", "3/4", "1", "2", "4"]
    readonly property var lfoBeats: ["1/4", "1/2", "1", "3/2", "2", "3", "4", "8", "16", "32", "64"]
    readonly property var percent: ["20%", "40%", "60%", "80%", "100%"]
    readonly property var steps: [root.echoBeats, root.echoBeats, root.echoBeats, root.echoBeats, root.echoBeats, root.percent, root.percent, root.lfoBeats, root.lfoBeats, root.lfoBeats, ["1/8", "1/4", "1/2", "1"], ["1/32", "1/16", "1/8", "1/4", "1/2", "1", "2", "4"], ["-12", "-7", "-5", "-3", "-2", "-1", "+1", "+2", "+3", "+5", "+7", "+12"], ["1/4", "1/2", "1", "2", "4", "8", "16"]]

    readonly property int index: Math.round(beatFxProxy.value) - 1
    readonly property int step: Math.round(stepProxy.value) - 1
    readonly property bool active: root.index >= 0 && root.index < root.names.length
    readonly property string beatText: {
        if (!root.active) {
            return "";
        }
        const values = root.steps[root.index];
        return root.step >= 0 && root.step < values.length ? values[root.step] : "";
    }
    readonly property bool on: enabledProxy.value > 0

    implicitHeight: Math.round(24 * root.s)
    visible: root.active

    Mixxx.ControlProxy {
        id: beatFxProxy

        group: root.slotGroup
        key: "beat_fx"
    }
    Mixxx.ControlProxy {
        id: stepProxy

        group: root.slotGroup
        key: "beat_fx_step"
    }
    Mixxx.ControlProxy {
        id: enabledProxy

        group: root.slotGroup
        key: "enabled"
    }
    Mixxx.ControlProxy {
        id: nextProxy

        group: root.slotGroup
        key: "beat_fx_next"
    }
    Mixxx.ControlProxy {
        id: stepDownProxy

        group: root.slotGroup
        key: "beat_fx_step_down"
    }
    Mixxx.ControlProxy {
        id: stepUpProxy

        group: root.slotGroup
        key: "beat_fx_step_up"
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radius
        color: Theme.chromeDark
        border.width: 1
        border.color: root.on ? Theme.text : Theme.border

        Behavior on border.color {
            ColorAnimation {
                duration: 120
            }
        }
    }

    Row {
        anchors.fill: parent

        Text {
            renderType: Text.NativeRendering
            id: leftArrow

            width: Math.round(18 * root.s)
            height: parent.height
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: "◀"
            color: leftArea.containsMouse ? Theme.text : Theme.textDim
            font.pixelSize: Math.round(9 * root.s)

            MouseArea {
                id: leftArea

                anchors.fill: parent
                hoverEnabled: true
                onClicked: stepDownProxy.value = 1
            }
        }
        Item {
            width: parent.width - leftArrow.width - rightArrow.width
            height: parent.height

            Text {
                renderType: Text.NativeRendering
                anchors.fill: parent
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                textFormat: Text.StyledText
                text: root.active ? root.names[root.index] + "  <b>" + root.beatText + "</b>" : ""
                color: root.on ? Theme.text : Theme.textDim
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(10 * root.s)
                font.bold: false
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                ToolTip.visible: containsMouse
                ToolTip.delay: 500
                ToolTip.text: qsTr("Beat FX: click for the next effect; the arrows change the beat (BEAT ◀ ▶ on the FLX4)")
                onClicked: nextProxy.value = 1
            }
        }
        Text {
            renderType: Text.NativeRendering
            id: rightArrow

            width: Math.round(18 * root.s)
            height: parent.height
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: "▶"
            color: rightArea.containsMouse ? Theme.text : Theme.textDim
            font.pixelSize: Math.round(9 * root.s)

            MouseArea {
                id: rightArea

                anchors.fill: parent
                hoverEnabled: true
                onClicked: stepUpProxy.value = 1
            }
        }
    }
}
