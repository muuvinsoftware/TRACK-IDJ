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
    // Espaco entre as teclas (o deck passa o mesmo dos outros botoes)
    property real gap: 3
    // Posicao de cada uma das 11 teclas (x, w), dada pelo deck para ficarem
    // sobre as colunas de baixo; vazia: fila com o rotulo e teclas iguais
    property var keyRects: []
    readonly property bool aligned: root.keyRects && root.keyRects.length === 11
    // The red dot shares the column of SET
    readonly property var keySlots: {
        if (!root.aligned) {
            return [];
        }
        const slots = root.keyRects.slice();
        const set = slots[4];
        const half = Math.floor((set.w - root.gap) / 2);
        slots.splice(4, 1, {"x": set.x, "w": set.w - half - root.gap},
                {"x": set.x + set.w - half, "w": half});
        return slots;
    }
    readonly property var keys: [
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

    // Quiet row of text keys on a faint strip, no frame
    color: "#101113"
    radius: 6
    implicitHeight: 28

    // Teclas alinhadas com as colunas do deck
    Repeater {
        model: root.keySlots.length

        PButton {
            required property int index
            readonly property bool lock: index === root.keys.length

            x: root.keySlots[index].x
            width: root.keySlots[index].w
            height: root.height
            group: root.group
            key: lock ? "bpmlock" : root.keys[index].key
            rightClickKey: lock ? "" : (root.keys[index].fine ?? "")
            toggle: lock
            text: lock ? qsTr("LOCK") : root.keys[index].text
            fontSize: Theme.fontTiny
                inactiveColor: "#00000000"
                textColor: Theme.textDim
            activeColor: lock ? Theme.gold : Theme.accent
            activeTextColor: Theme.buttonActiveText

            // Red dot: the beat at the play position becomes the 1 of the bars
            Rectangle {
                visible: key === "beats_set_bar_start"
                anchors.centerIn: parent
                width: Math.max(6, Math.min(10, Math.round(parent.height * 0.42)))
                height: width
                radius: width / 2
                antialiasing: true
                color: "#ff3b3b"
            }
        }
    }

    RowLayout {
        visible: !root.aligned
        anchors.fill: parent
        anchors.margins: 0
        spacing: root.gap

        Text {
            renderType: Text.NativeRendering
            // Narrow decks need the room for the buttons
            visible: root.width >= 560
            Layout.leftMargin: 2
            Layout.rightMargin: 2
            text: qsTr("BEAT GRID")
            color: Theme.textFaint
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontTiny
            font.bold: true
        }

        Repeater {
            model: root.keys

            PButton {
                required property var modelData

                Layout.fillWidth: true
                Layout.minimumWidth: 0
                // Todas as teclas com a mesma largura: fila alinhada
                Layout.preferredWidth: 40
                Layout.fillHeight: true
                group: root.group
                key: modelData.key
                rightClickKey: modelData.fine ?? ""
                text: modelData.text
                fontSize: Theme.fontTiny
                inactiveColor: "#00000000"
                textColor: Theme.textDim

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
            fontSize: Theme.fontTiny
                inactiveColor: "#00000000"
                textColor: Theme.textDim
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
