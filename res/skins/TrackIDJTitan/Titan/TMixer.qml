import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Theme"

// Two channel mixer of TRACK IDJ TITAN with the controls of the DDJ-FLX4 mixer,
// laid out like the reference: on each side a column of knobs (TRIM, HI,
// MID, LOW, CFX) next to a full height channel fader with its headphone CUE;
// the MASTER level and the meters in the middle; the crossfader across the
// bottom. The small key on top hides the mixer and the crossfader.
Panel3D {
    id: root

    property real sx: 1
    property real sy: 1
    readonly property real s: Math.min(sx, sy)
    signal hideRequested

    function phys(v) {
        const d = Math.max(1, Screen.devicePixelRatio);
        return Math.round(v * d) / d;
    }

    readonly property real gap: root.phys(Math.max(3, 5 * root.s))
    readonly property real btnH: root.phys(22 * root.sy)
    readonly property real xfH: root.phys(26 * root.sy)
    readonly property real bodyH: root.height - root.xfH - 3 * root.gap
    readonly property real centerW: root.phys(30 * root.sx)
    readonly property real faderW: root.phys(30 * root.sx)
    readonly property real knobColW: (root.width - root.centerW - 2 * root.faderW - 6 * root.gap) / 2
    readonly property real knobRow: root.bodyH / 5
    readonly property real knobSize: Math.min(root.knobColW, root.knobRow - root.phys(12 * root.sy))

    Repeater {
        model: 2

        Item {
            id: chan

            required property int index
            readonly property bool isLeft: index === 0
            readonly property int deckNumber: index + 1
            readonly property string group: "[Channel" + deckNumber + "]"
            readonly property color deckColor: Theme.deckMarkColor(deckNumber)
            // Knobs on the outside, fader next to the middle
            readonly property real knobX: isLeft ? root.gap : root.width - root.gap - root.knobColW
            readonly property real faderX: isLeft ? root.gap * 2 + root.knobColW
                    : root.width - 2 * root.gap - root.knobColW - root.faderW

            Repeater {
                model: [
                    {"label": qsTr("TRIM"), "group": chan.group, "key": "pregain"},
                    {"label": qsTr("HI"), "group": "[EqualizerRack1_" + chan.group + "_Effect1]", "key": "parameter3"},
                    {"label": qsTr("MID"), "group": "[EqualizerRack1_" + chan.group + "_Effect1]", "key": "parameter2"},
                    {"label": qsTr("LOW"), "group": "[EqualizerRack1_" + chan.group + "_Effect1]", "key": "parameter1"},
                    {"label": qsTr("CFX"), "group": "[QuickEffectRack1_" + chan.group + "]", "key": "super1"}
                ]

                Item {
                    id: knobCell

                    required property var modelData
                    required property int index

                    x: chan.knobX
                    y: root.gap + index * root.knobRow
                    width: root.knobColW
                    height: root.knobRow

                    PKnob {
                        x: (parent.width - width) / 2
                        width: root.knobSize
                        height: root.knobSize
                        group: knobCell.modelData.group
                        key: knobCell.modelData.key
                        resetParameter: 0.5
                        arcColor: knobCell.index === 4 ? "#ffc21f" : chan.deckColor
                    }
                    Text {
                        renderType: Text.NativeRendering
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: root.knobSize - 1
                        text: knobCell.modelData.label
                        color: Theme.textDim
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.max(8, Math.round(8 * root.s))
                        font.bold: true
                    }
                }
            }
            // Channel fader, the whole height, and the headphone CUE under it
            ChannelFader {
                x: chan.faderX
                y: root.gap
                width: root.faderW
                height: root.bodyH - root.btnH - root.gap
                group: chan.group
                s: root.s
            }
            PButton {
                x: chan.faderX
                y: root.gap + root.bodyH - root.btnH
                width: root.faderW
                height: root.btnH
                group: chan.group
                key: "pfl"
                toggle: true
                text: qsTr("CUE")
                activeColor: Theme.cueOn
                fontSize: Math.max(8, Math.round(8 * root.s))
            }
        }
    }

    // Middle: hide key, MASTER level and the meters of both channels
    Item {
        id: middle

        x: (root.width - root.centerW) / 2
        y: root.gap
        width: root.centerW
        height: root.bodyH

        Rectangle {
            id: hideKey

            width: parent.width
            height: root.btnH * 0.8
            radius: 3
            color: hideMouse.containsMouse ? Theme.buttonHover : Theme.button

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: "✕"
                color: Theme.textDim
                font.pixelSize: Math.round(10 * root.s)
            }
            MouseArea {
                id: hideMouse

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.hideRequested()
            }
        }
        PKnob {
            x: (parent.width - width) / 2
            y: hideKey.height + root.gap
            width: parent.width
            height: width
            group: "[Master]"
            key: "gain"
            resetParameter: 0.5
            arcColor: "#ffffff"
        }
        Text {
            renderType: Text.NativeRendering
            id: masterLabel

            anchors.horizontalCenter: parent.horizontalCenter
            y: hideKey.height + root.gap + parent.width - 1
            text: qsTr("MAIN")
            color: Theme.textDim
            font.family: Theme.fontFamily
            font.pixelSize: Math.max(7, Math.round(8 * root.s))
            font.bold: true
        }
        Rectangle {
            id: meterWell

            y: masterLabel.y + masterLabel.height + root.gap
            width: parent.width
            height: parent.height - y
            radius: 3
            color: "#0a0a0c"

            Row {
                anchors.fill: parent
                anchors.margins: 3
                spacing: 2

                PVuMeter {
                    width: (meterWell.width - 8) / 2
                    height: parent.height
                    group: "[Channel1]"
                    segments: 28
                    rgb: true
                }
                PVuMeter {
                    width: (meterWell.width - 8) / 2
                    height: parent.height
                    group: "[Channel2]"
                    segments: 28
                    rgb: true
                }
            }
        }
    }

    // Crossfader across the bottom of the mixer
    Rectangle {
        x: root.gap
        y: root.height - root.gap - root.xfH
        width: root.width - 2 * root.gap
        height: root.xfH
        radius: 3
        color: "#0a0a0c"

        Text {
            renderType: Text.NativeRendering
            x: root.gap
            anchors.verticalCenter: parent.verticalCenter
            text: "A"
            color: Theme.deckAColor
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(10 * root.s)
            font.bold: true
        }
        Crossfader {
            x: root.gap * 3
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - root.gap * 6
            height: parent.height - 6
        }
        Text {
            renderType: Text.NativeRendering
            x: parent.width - width - root.gap
            anchors.verticalCenter: parent.verticalCenter
            text: "B"
            color: Theme.deckBColor
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(10 * root.s)
            font.bold: true
        }
    }
}
