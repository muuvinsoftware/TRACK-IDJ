import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Suggested entry point of a deck while the other deck plays: the hot cue
// to start from (the Magic Cue "Intro" first, else "Groove", else the first
// hot cue) and how many bars are left until the next phrase (8 bars, counted
// from bar 1 of the grid) of the deck that plays. A badge in the style of the
// bar counter, shown only when it helps: this deck stopped, the other one
// playing.
Rectangle {
    id: root

    required property string group
    property real fontSize: 11

    readonly property string otherGroup: group === "[Channel1]" ? "[Channel2]" : "[Channel1]"
    readonly property bool wanted: trackLoadedProxy.value > 0 && playProxy.value <= 0 &&
            otherPlayProxy.value > 0 && otherBarProxy.value > 0
    // Bars left until the next phrase of 8 bars of the deck that plays
    readonly property int barsLeft: {
        const bar = Math.round(otherBarProxy.value);
        const beat = Math.round(otherBeatProxy.value);
        if (bar <= 0 || beat <= 0) {
            return 0;
        }
        const beatsLeft = (8 - ((bar - 1) % 8)) * 4 - (beat - 1);
        return Math.max(1, Math.ceil(beatsLeft / 4));
    }
    property string cueText: ""

    width: hintText.implicitWidth + 12
    height: hintText.implicitHeight + 2
    radius: 3
    color: "#99000000"
    border.width: 1
    border.color: Theme.deckMarkColor(root.otherGroup === "[Channel1]" ? 1 : 2)
    visible: wanted

    function updateCue() {
        const player = Mixxx.PlayerManager.getPlayer(root.group);
        const track = player ? player.currentTrack : null;
        const model = track ? track.hotcuesModel : null;
        let best = null;
        let bestRank = 99;
        if (model) {
            for (let row = 0; row < 64; row++) {
                const cue = model.get(row);
                if (!cue || cue.hotcueNumber === undefined || cue.hotcueNumber === null) {
                    break;
                }
                if (cue.hotcueNumber < 0 || cue.isLoop) {
                    continue;
                }
                const label = (cue.label || "").toString();
                let rank = 10 + cue.hotcueNumber;
                if (/intro/i.test(label)) {
                    rank = 0;
                } else if (/groove/i.test(label)) {
                    rank = 1;
                }
                if (rank < bestRank) {
                    bestRank = rank;
                    best = {number: cue.hotcueNumber + 1, label: label};
                }
            }
        }
        if (!best) {
            root.cueText = qsTr("CUE");
            return;
        }
        const label = best.label !== "" && !/^\d+$/.test(best.label)
                ? " " + best.label.toUpperCase() : "";
        root.cueText = qsTr("CUE %1").arg(best.number) + label;
    }

    Timer {
        interval: 500
        repeat: true
        running: root.wanted
        triggeredOnStart: true
        onTriggered: root.updateCue()
    }

    Text {
        renderType: Text.NativeRendering
        id: hintText

        anchors.centerIn: parent
        text: qsTr("ENTRAR ▸ %1 · frase em %2 comp.").arg(root.cueText).arg(root.barsLeft)
        color: "#e6e6e6"
        font.family: Theme.fontFamily
        font.bold: true
        font.pixelSize: root.fontSize
    }

    Mixxx.ControlProxy {
        id: trackLoadedProxy

        group: root.group
        key: "track_loaded"
    }
    Mixxx.ControlProxy {
        id: playProxy

        group: root.group
        key: "play"
    }
    Mixxx.ControlProxy {
        id: otherPlayProxy

        group: root.otherGroup
        key: "play"
    }
    Mixxx.ControlProxy {
        id: otherBarProxy

        group: root.otherGroup
        key: "bar_current"
    }
    Mixxx.ControlProxy {
        id: otherBeatProxy

        group: root.otherGroup
        key: "bar_beat"
    }
}
