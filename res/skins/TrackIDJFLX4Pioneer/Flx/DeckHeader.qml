import Mixxx 1.0 as Mixxx
import QtQuick
import "../Deck" as Deck
import "../Theme"
import "../Waveforms" as Waveforms

// O quadro de cada deck, sobre as waveforms: capa, musica, tom, tempo que
// falta, tempo e BPM; embaixo a musica inteira e os botoes do beatgrid. O
// deck 2 e o espelho do 1: os dois BPM ficam lado a lado, no meio da tela.
// Uma musica solta aqui carrega no deck.
Rectangle {
    id: root

    required property string group
    required property int deckNumber
    property real s: 1
    readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(group)
    readonly property Mixxx.Track track: player ? player.currentTrack : null
    readonly property bool loaded: loadedProxy.value > 0
    readonly property bool mirrored: deckNumber === 2
    readonly property int headHeight: Math.round(50 * s)
    readonly property int overviewHeight: Math.round(45 * s)

    function fs(size) {
        return Math.max(8, Math.round(size * s));
    }
    function clock(seconds) {
        const total = Math.max(0, Math.floor(seconds));
        const rest = total % 60;
        return Math.floor(total / 60) + ":" + (rest < 10 ? "0" : "") + rest;
    }

    color: "#141414"

    Mixxx.ControlProxy { id: loadedProxy; group: root.group; key: "track_loaded" }
    Mixxx.ControlProxy { id: bpm; group: root.group; key: "bpm" }
    Mixxx.ControlProxy { id: rateRatio; group: root.group; key: "rate_ratio" }
    Mixxx.ControlProxy { id: remaining; group: root.group; key: "time_remaining" }

    component Label: Text {
        renderType: Text.NativeRendering
        elide: Text.ElideRight
        color: "#a9a9a9"
        font.family: Theme.fontFamily
        font.pixelSize: root.fs(13)
        font.features: { "tnum": 1 }
    }

    component Value: Item {
        property string name: ""
        property string text: ""

        width: Math.round(82 * root.s)
        height: root.headHeight

        Label {
            y: Math.round(7 * root.s)
            width: parent.width
            horizontalAlignment: root.mirrored ? Text.AlignLeft : Text.AlignRight
            text: parent.name
            color: "#7d7d7d"
            font.pixelSize: root.fs(10)
        }
        Label {
            y: Math.round(20 * root.s)
            width: parent.width
            horizontalAlignment: root.mirrored ? Text.AlignLeft : Text.AlignRight
            text: root.loaded ? parent.text : "-"
            color: "#f2f2f2"
            font.pixelSize: root.fs(16)
            font.bold: true
        }
    }

    Rectangle {
        id: cover

        x: root.mirrored ? root.width - width : 0
        width: height
        height: root.headHeight
        color: "#242424"

        Image {
            anchors.fill: parent
            visible: root.loaded && status === Image.Ready && implicitWidth > 2
            source: root.track && root.track.coverArtUrl ? root.track.coverArtUrl : ""
            sourceSize.width: 160
            sourceSize.height: 160
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            smooth: true
            mipmap: true
        }
        Rectangle {
            x: root.mirrored ? parent.width - width : 0
            y: parent.height - height
            width: Math.round(17 * root.s)
            height: width
            color: Theme.accent

            Label {
                anchors.centerIn: parent
                text: root.deckNumber
                color: "#141414"
                font.pixelSize: root.fs(12)
                font.bold: true
            }
        }
    }
    Column {
        readonly property int margin: Math.round(12 * root.s)

        x: root.mirrored ? values.width + margin : cover.width + margin
        y: Math.round((root.headHeight - height) / 2)
        width: root.width - cover.width - values.width - 2 * margin

        Label {
            width: parent.width
            horizontalAlignment: root.mirrored ? Text.AlignRight : Text.AlignLeft
            text: !root.loaded || !root.track ? "No track loaded" : (root.track.title || "Untitled")
            color: root.loaded ? "#f4f4f4" : "#6a6a6a"
            font.pixelSize: root.fs(18)
            font.bold: true
        }
        Label {
            width: parent.width
            horizontalAlignment: root.mirrored ? Text.AlignRight : Text.AlignLeft
            text: root.loaded && root.track ? root.track.artist : ""
        }
    }
    Row {
        id: values

        x: root.mirrored ? 0 : root.width - width
        layoutDirection: root.mirrored ? Qt.LeftToRight : Qt.RightToLeft

        Label {
            width: Math.round(122 * root.s)
            height: root.headHeight
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
            text: root.loaded && bpm.value > 0 ? bpm.value.toFixed(2) : "-"
            color: Theme.accent
            font.pixelSize: root.fs(29)
            font.bold: true
        }
        Value { name: "TEMPO"; text: ((rateRatio.value - 1) * 100 >= 0 ? "+" : "") + ((rateRatio.value - 1) * 100).toFixed(2) + "%" }
        Value { name: "REMAIN"; text: "-" + root.clock(remaining.value) }
        Value { name: "KEY"; width: Math.round(92 * root.s); text: root.track && root.track.keyText ? root.track.keyText : "-" }
    }
    Waveforms.ProOverview {
        y: root.headHeight
        width: root.width
        height: root.overviewHeight
        group: root.group
    }
    Deck.GridEditBar {
        y: root.headHeight + root.overviewHeight + Math.round(2 * root.s)
        width: root.width
        height: root.height - y - Math.round(2 * root.s)
        fontSize: Math.max(Theme.fontTiny, Math.round(Theme.fontTiny * 1.08 * root.s))
        group: root.group
    }
    Mixxx.PlayerDropArea {
        anchors.fill: parent
        group: root.group
    }
}
