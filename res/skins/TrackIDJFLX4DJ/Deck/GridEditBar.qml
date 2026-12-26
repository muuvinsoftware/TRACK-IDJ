import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Layouts
import "../Controls"
import "../Theme"

// Beatgrid alignment, always shown under the track display: move the
// grid, change its tempo, set it to the play position, choose the 1 of the
// bars (red dot), match it to the other deck, halve/double, tap, undo and lock the BPM.
Rectangle {
    id: root

    required property string group
    property int fontSize: Theme.fontTiny

    // Quiet row of gray keys, no frame
    color: "transparent"
    implicitHeight: 28

    RowLayout {
        anchors.fill: parent
        anchors.margins: 0
        spacing: 4

        Text {
            renderType: Text.NativeRendering
            // Narrow decks need the room for the buttons
            visible: root.width >= 560
            Layout.leftMargin: 2
            Layout.rightMargin: 2
            text: qsTr("BEAT GRID")
            color: Theme.textFaint
            font.family: Theme.fontFamily
            font.pixelSize: root.fontSize
            font.bold: true
        }

        Repeater {
            model: [
                // Left click: 5 ms / 0.01 BPM. Right click: fine 1 ms / 0.001 BPM
                {"key": "beats_translate_earlier", "fine": "beats_translate_earlier_fine", "text": "◀◀"},
                {"key": "beats_translate_later", "fine": "beats_translate_later_fine", "text": "▶▶"},
                {"key": "beats_adjust_slower", "fine": "beats_adjust_slower_fine", "text": "−"},
                {"key": "beats_adjust_faster", "fine": "beats_adjust_faster_fine", "text": "+"},
                {"key": "beats_translate_curpos", "text": qsTr("SET")},
                // Red dot: the bar (red line) starts at the play position
                {"key": "beats_set_bar_start", "text": ""},
                {"key": "beats_translate_match_alignment", "text": qsTr("MATCH")},
                {"key": "beats_set_halve", "text": "½"},
                {"key": "beats_set_double", "text": "×2"},
                {"key": "bpm_tap", "text": qsTr("TAP")},
                {"key": "beats_undo_adjustment", "text": "↶"}
            ]

            PButton {
                required property var modelData

                Layout.fillWidth: true
                Layout.minimumWidth: 0
                // Word labels get more room than the symbol ones
                Layout.preferredWidth: text.length > 2 ? 40 : 24
                Layout.fillHeight: true
                group: root.group
                key: modelData.key
                rightClickKey: modelData.fine ?? ""
                text: modelData.text
                fontSize: root.fontSize

                // Red dot: the beat at the play position becomes the 1 of the bars
                Rectangle {
                    visible: modelData.key === "beats_set_bar_start"
                    anchors.centerIn: parent
                    width: Math.max(6, Math.min(10, Math.round(parent.height * 0.42)))
                    height: width
                    radius: width / 2
                    antialiasing: true
                    color: "#ff3b3b"
                }
            }
        }

        PButton {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 40
            Layout.fillHeight: true
            group: root.group
            key: "bpmlock"
            toggle: true
            text: qsTr("LOCK")
            fontSize: root.fontSize
            activeColor: Theme.gold
            activeTextColor: Theme.buttonActiveText
        }
    }

    // A track dragged from the library loads when dropped anywhere on the
    // deck, not only on its waveform (clicks still reach the controls)
    Mixxx.PlayerDropArea {
        anchors.fill: parent
        group: root.group
    }
}
