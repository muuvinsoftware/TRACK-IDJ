import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Layouts
import "../Controls"
import "../Theme"

// Beatgrid alignment, in groups, under the overview of the deck: move the
// grid, change its tempo, set it to the play position, choose the 1 of the
// bars (ALIGN), match it to the other deck, halve/double, tap, undo and lock the BPM.
Rectangle {
    id: root

    required property string group
    property int fontSize: Theme.fontTiny

    // Quiet row of gray keys, no frame
    color: "transparent"
    implicitHeight: 28

    // ALIGN is measuring the whole track
    Mixxx.ControlProxy {
        id: aligning

        group: root.group
        key: "beats_align_running"
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 0
        spacing: 1

        Repeater {
            model: [
                // Left click: 5 ms / 0.01 BPM. Right click: fine 1 ms / 0.001 BPM
                {"key": "beats_translate_earlier", "fine": "beats_translate_earlier_fine", "text": "◀◀"},
                {"key": "beats_translate_later", "fine": "beats_translate_later_fine", "text": "▶▶"},
                {"key": "beats_adjust_slower", "fine": "beats_adjust_slower_fine", "first": true, "text": "−"},
                {"key": "beats_adjust_faster", "fine": "beats_adjust_faster_fine", "text": "+"},
                {"key": "beats_translate_curpos", "first": true, "text": "SET"},
                // ALIGN: the bar (red line) starts at the play position
                {"key": "beats_set_bar_start", "color": "#ff6257", "text": "ALIGN"},
                {"key": "beats_translate_match_alignment", "text": "MATCH"},
                {"key": "beats_set_halve", "first": true, "text": "½"},
                {"key": "beats_set_double", "text": "×2"},
                {"key": "bpm_tap", "text": "TAP"},
                {"key": "beats_undo_adjustment", "first": true, "text": "UNDO"}
            ]

            PButton {
                required property var modelData

                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.leftMargin: modelData.first ? 8 : 0
                textColor: modelData.color ?? Theme.buttonText

                // While ALIGN works, a red line under the key
                Rectangle {
                    visible: parent.modelData.text === "ALIGN" && aligning.value > 0
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 2
                    color: "#ff6257"
                }
                // Todas as teclas com a mesma largura: fila alinhada
                Layout.preferredWidth: 40
                Layout.fillHeight: true
                group: root.group
                key: modelData.key
                rightClickKey: modelData.fine ?? ""
                text: modelData.text
                fontSize: root.fontSize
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
            text: "LOCK"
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
