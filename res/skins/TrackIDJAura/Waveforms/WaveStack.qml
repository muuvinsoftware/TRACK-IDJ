import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Window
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

    // Linha de reproducao: uma so, branca e fina, que atravessa o campo todo
    // das waveforms (deck 1, faixa do meio e deck 2), em 1 pixel fisico. Um
    // pixel escuro de cada lado separa a linha da waveform colorida: assim
    // ela tem a mesma espessura aparente sobre a waveform e sobre o preto
    Item {
        readonly property real dpr: Math.max(1, Screen.devicePixelRatio)

        x: Math.round(root.width * Mixxx.Config.waveformPlayMarkerPosition * dpr) / dpr - 1 / dpr
        y: 0
        width: 3 / dpr
        height: root.height

        Rectangle {
            anchors.fill: parent
            color: "#000000"
            opacity: 0.55
        }
        Rectangle {
            x: 1 / parent.dpr
            width: 1 / parent.dpr
            height: parent.height
            color: WaveformTheme.waveformPlayPositionColor
        }
    }
}
