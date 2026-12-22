import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// The waveforms of both decks across the whole window: deck 1 on top, the
// beat ticks of both decks in the middle strip to compare their phase,
// deck 2 below. A track dropped on a waveform loads on its deck.
Rectangle {
    id: root

    property real sy: 1
    readonly property int stripHeight: Math.round(34 * root.sy)
    readonly property int waveHeight: Math.floor((height - stripHeight - 4) / 2)

    color: Theme.waveformBackground

    Repeater {
        model: 2

        Item {
            id: lane

            required property int index
            readonly property string group: "[Channel" + (index + 1) + "]"

            y: index === 0 ? 0 : root.waveHeight + root.stripHeight + 4
            width: root.width
            height: root.waveHeight

            ProWaveformDisplay {
                anchors.fill: parent
                group: lane.group
            }
            Mixxx.PlayerDropArea {
                anchors.fill: parent
                group: lane.group
            }
        }
    }
    Column {
        y: root.waveHeight + 2
        width: root.width
        height: root.stripHeight
        spacing: 1

        BeatTicks {
            width: parent.width
            height: (parent.height - 3) / 2
            group: "[Channel1]"
        }
        // Traco branco suave que separa a waveform do deck 1 da do deck 2
        Rectangle {
            width: parent.width
            height: 1
            color: "#ffffff"
            opacity: 0.35
        }
        BeatTicks {
            width: parent.width
            height: (parent.height - 3) / 2
            group: "[Channel2]"
        }
    }
}
