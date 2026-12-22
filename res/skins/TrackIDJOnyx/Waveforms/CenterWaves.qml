import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Centro da TRACK IDJ ONYX, entre os dois decks, como na referencia: visao
// geral do deck 1 numa faixa fina em cima, a waveform do deck 1, a faixa
// preta com as batidas dos dois decks (para comparar a fase), a waveform do
// deck 2 e a visao geral do deck 2 embaixo. Uma faixa solta numa waveform
// carrega no deck dela.
Rectangle {
    id: root

    property real sy: 1
    readonly property int overviewHeight: Math.max(28, Math.round(52 * root.sy))
    readonly property int stripHeight: Math.round(35 * root.sy)
    readonly property int waveHeight: Math.floor((height - 2 * overviewHeight - stripHeight - 4) / 2)

    color: "#000000"

    ProOverview {
        x: 0
        y: 0
        width: root.width
        height: root.overviewHeight
        group: "[Channel1]"
    }
    Repeater {
        model: 2

        Item {
            id: lane

            required property int index
            readonly property string group: "[Channel" + (index + 1) + "]"

            y: index === 0 ? root.overviewHeight + 1
                    : root.overviewHeight + 1 + root.waveHeight + root.stripHeight + 2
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
        y: root.overviewHeight + 1 + root.waveHeight + 1
        width: root.width
        height: root.stripHeight
        spacing: 1

        BeatTicks {
            width: parent.width
            height: (parent.height - 1) / 2
            group: "[Channel1]"
        }
        BeatTicks {
            width: parent.width
            height: (parent.height - 1) / 2
            group: "[Channel2]"
        }
    }
    ProOverview {
        x: 0
        y: root.height - root.overviewHeight
        width: root.width
        height: root.overviewHeight
        group: "[Channel2]"
    }
}
