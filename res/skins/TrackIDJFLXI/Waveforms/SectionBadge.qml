import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// The part of the phrase map playing (Intro, Verse, Build, Drop, Break,
// Outro) and the bars left to the next part, in its color, over the bottom
// right corner of the waveform. SHIFT + CUE/LOOP CALL ◀ ▶ of the FLX4 jump
// part by part.
Rectangle {
    id: root

    required property string group
    property real fontSize: 11

    readonly property int kind: Math.round(sectionProxy.value)
    readonly property int barsLeft: Math.round(barsLeftProxy.value)
    readonly property var names: ["", "INTRO", "VERSE", "BUILD", "DROP", "BREAK", "OUTRO"]
    readonly property var colors: ["#808080", "#9dff00", "#00e5ff", "#fff200", "#ff2a2a", "#3d7bff", "#ff8c00"]
    readonly property color kindColor: root.colors[Math.max(0, Math.min(6, root.kind))]

    width: badgeRow.implicitWidth + 12
    height: badgeText.implicitHeight + 2
    radius: 3
    color: "#99000000"
    border.width: 1
    border.color: root.kindColor
    visible: trackLoadedProxy.value > 0 && root.kind > 0

    Mixxx.ControlProxy {
        id: sectionProxy

        group: root.group
        key: "pulse_section"
    }
    Mixxx.ControlProxy {
        id: barsLeftProxy

        group: root.group
        key: "pulse_section_bars_left"
    }
    Mixxx.ControlProxy {
        id: trackLoadedProxy

        group: root.group
        key: "track_loaded"
    }

    Row {
        id: badgeRow

        anchors.centerIn: parent
        spacing: 5

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.round(root.fontSize * 0.6)
            height: width
            radius: width / 2
            color: root.kindColor
        }
        Text {
            renderType: Text.NativeRendering
            id: badgeText

            text: root.barsLeft > 0
                    ? qsTr("%1 ▸ %2 comp.").arg(root.names[Math.max(0, Math.min(6, root.kind))]).arg(root.barsLeft)
                    : root.names[Math.max(0, Math.min(6, root.kind))]
            color: "#e6e6e6"
            font.family: Theme.fontFamily
            font.bold: true
            font.pixelSize: root.fontSize
        }
    }
}
