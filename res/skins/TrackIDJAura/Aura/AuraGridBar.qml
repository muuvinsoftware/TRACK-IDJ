import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Faixa entre as waveforms e os decks: correcao da grid do deck A a esquerda
// e do deck B a direita. Mover a grid, mudar o BPM (clique direito: ajuste
// fino), colocar a batida na posicao atual, alinhar com o outro deck,
// metade/dobro, TAP, desfazer e travar o BPM.
Item {
    id: root

    property real s: 1

    function fs(size) {
        return Math.max(8, Math.round(size * root.s));
    }

    Component {
        id: unitComponent

        Rectangle {
            id: unit

            property int deckNumber: 1
            readonly property string group: "[Channel" + unit.deckNumber + "]"
            readonly property color accent: Theme.deckAccent(unit.deckNumber)
            readonly property int h: Math.round(height - 8 * root.s)

            color: "#000000"
            radius: 6
            border.width: 1
            border.color: "#181818"

            Text {
                renderType: Text.NativeRendering
                id: label

                anchors.verticalCenter: parent.verticalCenter
                x: Math.round(10 * root.s)
                text: qsTr("GRID %1").arg(unit.deckNumber === 1 ? "A" : "B")
                color: "#eaeaea"
                font.family: Theme.fontFamily
                font.pixelSize: root.fs(11)
                font.weight: Font.DemiBold
                font.letterSpacing: 0.8
            }

            Row {
                id: keys

                readonly property var model: [
                    // Clique esquerdo: 5 ms / 0,01 BPM. Direito: 1 ms / 0,001 BPM
                    {"key": "beats_translate_earlier", "fine": "beats_translate_earlier_fine", "text": "◀◀"},
                    {"key": "beats_translate_later", "fine": "beats_translate_later_fine", "text": "▶▶"},
                    {"key": "beats_adjust_slower", "fine": "beats_adjust_slower_fine", "text": "BPM −"},
                    {"key": "beats_adjust_faster", "fine": "beats_adjust_faster_fine", "text": "BPM +"},
                    {"key": "beats_translate_curpos", "text": qsTr("SET")},
                    // Ponto vermelho: o compasso (linha vermelha) comeca no cabecote
                    {"key": "beats_set_bar_start", "text": ""},
                    {"key": "beats_translate_match_alignment", "text": qsTr("MATCH")},
                    {"key": "beats_set_halve", "text": "½"},
                    {"key": "beats_set_double", "text": "×2"},
                    {"key": "bpm_tap", "text": qsTr("TAP")},
                    {"key": "beats_undo_adjustment", "text": "↶"},
                    {"key": "bpmlock", "text": qsTr("LOCK"), "toggle": true}
                ]

                anchors.verticalCenter: parent.verticalCenter
                anchors.left: label.right
                anchors.leftMargin: Math.round(10 * root.s)
                anchors.right: parent.right
                anchors.rightMargin: Math.round(6 * root.s)
                spacing: Math.round(4 * root.s)

                Repeater {
                    model: keys.model

                    AuraButton {
                        required property var modelData

                        // Botoes com palavra ganham mais espaco que os simbolos
                        readonly property real weight: modelData.text.length > 2 ? 1.5 : 1

                        width: Math.floor((keys.width - keys.spacing * (keys.model.length - 1))
                                * weight / 15)
                        height: unit.h
                        group: unit.group
                        key: modelData.key
                        rightClickKey: modelData.fine ?? ""
                        toggle: modelData.toggle ?? false
                        text: modelData.text
                        accent: unit.accent
                        fontSize: root.fs(10)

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
            }
        }
    }

    Loader {
        sourceComponent: unitComponent
        x: 0
        width: Math.round((root.width - Math.round(8 * root.s)) / 2)
        height: root.height
        onLoaded: item.deckNumber = 1
    }
    Loader {
        sourceComponent: unitComponent
        width: Math.round((root.width - Math.round(8 * root.s)) / 2)
        x: root.width - width
        height: root.height
        onLoaded: item.deckNumber = 2
    }
}
