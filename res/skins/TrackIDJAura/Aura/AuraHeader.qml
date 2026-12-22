import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"
import "../Waveforms" as Waveforms

// Cabecalho de um deck: letra do deck na cor dele, titulo, artista e tom,
// BPM com duas casas, % do pitch e o tempo que falta; embaixo, a visao geral
// da faixa inteira. Os numeros tem largura fixa (nao tremem ao mudar).
Rectangle {
    id: root

    required property int deckNumber
    property real s: 1
    readonly property string group: "[Channel" + root.deckNumber + "]"
    readonly property color accent: Theme.deckAccent(root.deckNumber)
    readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(root.group)
    readonly property Mixxx.Track track: root.player ? root.player.currentTrack : null
    readonly property bool loaded: trackSamplesProxy.value > 0
    readonly property real remaining: Math.max(0, durationProxy.value * (1 - playPositionProxy.value))
    readonly property real tempoPercent: (rateRatioProxy.value - 1) * 100
    readonly property int infoHeight: Math.round(height * 0.62)
    // As duas linhas de texto cabem na faixa de cima com folga, sem encostar
    // na overview: cada uma ganha uma parte da altura e a fonte nunca passa dela
    readonly property int textRoom: root.infoHeight - Math.round(6 * root.s)
    readonly property int topLineHeight: Math.round(root.textRoom * 0.56)
    readonly property int bottomLineHeight: root.textRoom - root.topLineHeight

    function fs(size) {
        return Math.max(8, Math.round(size * root.s));
    }
    function formatTime(seconds) {
        const minutes = Math.floor(seconds / 60);
        return "-" + minutes.toString().padStart(2, "0") + ":" + Math.floor(seconds - minutes * 60).toString().padStart(2, "0");
    }

    color: "#000000"
    radius: 6
    border.width: 1
    border.color: "#181818"
    clip: true

    Mixxx.ControlProxy {
        id: trackSamplesProxy

        group: root.group
        key: "track_samples"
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
        id: bpmProxy

        group: root.group
        key: "bpm"
    }
    Mixxx.ControlProxy {
        id: rateRatioProxy

        group: root.group
        key: "rate_ratio"
    }

    Item {
        id: info

        width: parent.width
        height: root.infoHeight

        Rectangle {
            id: badge

            x: Math.round(8 * root.s)
            anchors.verticalCenter: parent.verticalCenter
            width: Math.round(24 * root.s)
            height: width
            radius: 3
            color: root.accent

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: root.deckNumber === 1 ? "A" : "B"
                color: "#000000"
                font.family: Theme.fontFamily
                font.pixelSize: root.fs(14)
                font.weight: Font.Bold
            }
        }
        Column {
            anchors.left: badge.right
            anchors.leftMargin: Math.round(8 * root.s)
            anchors.right: numbers.left
            anchors.rightMargin: Math.round(10 * root.s)
            anchors.verticalCenter: parent.verticalCenter

            Text {
                renderType: Text.NativeRendering
                width: parent.width
                height: root.topLineHeight
                verticalAlignment: Text.AlignVCenter
                text: !root.loaded ? qsTr("Nenhuma faixa carregada")
                        : (root.track && root.track.title !== "" ? root.track.title : qsTr("Sem título"))
                color: root.loaded ? "#eaeaea" : "#5e5e5e"
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.min(root.fs(16), Math.floor(root.topLineHeight * 0.92))
                font.weight: Font.DemiBold
            }
            Text {
                renderType: Text.NativeRendering
                width: parent.width
                height: root.bottomLineHeight
                verticalAlignment: Text.AlignVCenter
                text: root.loaded && root.track
                        ? root.track.artist + (root.track.keyText !== "" ? "  ·  " + root.track.keyText : "") : ""
                // Cinza claro: legivel sem competir com o titulo
                color: "#a8a8a8"
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.min(root.fs(13), Math.floor(root.bottomLineHeight * 0.9))
            }
        }
        Column {
            id: numbers

            anchors.right: parent.right
            anchors.rightMargin: Math.round(10 * root.s)
            anchors.verticalCenter: parent.verticalCenter

            Text {
                renderType: Text.NativeRendering
                anchors.right: parent.right
                height: root.topLineHeight
                verticalAlignment: Text.AlignVCenter
                text: root.loaded && bpmProxy.value > 0 ? bpmProxy.value.toFixed(2) : "--.--"
                color: "#eaeaea"
                font.family: Theme.fontFamily
                font.pixelSize: Math.min(root.fs(20), Math.floor(root.topLineHeight * 1.05))
                font.weight: Font.DemiBold
            }
            Row {
                anchors.right: parent.right
                height: root.bottomLineHeight
                spacing: Math.round(6 * root.s)

                Text {
                    renderType: Text.NativeRendering
                    text: (root.tempoPercent >= 0.005 ? "+" : "") + root.tempoPercent.toFixed(1) + "%"
                    color: Math.abs(root.tempoPercent) < 0.005 ? "#8a8a8a" : root.accent
                    font.family: Theme.fontFamily
                    anchors.verticalCenter: parent.verticalCenter
                    font.pixelSize: Math.min(root.fs(12), Math.floor(root.bottomLineHeight * 0.8))
                }
                Text {
                    renderType: Text.NativeRendering
                    text: root.loaded ? root.formatTime(root.remaining) : "--:--"
                    // Fica vermelho no fim da faixa (ultimos 30 s)
                    color: root.loaded && root.remaining < 30 ? "#ff3b30" : "#eaeaea"
                    font.family: Theme.fontFamily
                    anchors.verticalCenter: parent.verticalCenter
                    font.pixelSize: Math.min(root.fs(12), Math.floor(root.bottomLineHeight * 0.8))
                    font.weight: Font.DemiBold
                }
            }
        }
    }
    Rectangle {
        y: root.infoHeight
        width: parent.width
        height: 1
        color: "#141414"
    }
    Waveforms.ProOverview {
        x: 1
        y: root.infoHeight + 1
        width: parent.width - 2
        height: parent.height - y - 1
        group: root.group
    }
}
