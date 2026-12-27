import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// A batida do compasso de cada deck, uma fileira para cada: o primeiro bloco e
// o 1 (a linha vermelha do beatgrid). Acesas juntas, os dois decks estao na
// mesma batida.
Rectangle {
    id: root

    property real s: 1

    color: "#151515"

    Column {
        anchors.centerIn: parent
        spacing: Math.round(6 * root.s)

        Repeater {
            model: 2

            Row {
                id: lane

                required property int index

                spacing: Math.round(4 * root.s)

                Mixxx.ControlProxy { id: beat; group: "[Channel" + (lane.index + 1) + "]"; key: "bar_beat" }

                Repeater {
                    model: 4

                    Rectangle {
                        required property int index

                        width: Math.round((root.width - 32 * root.s) / 4)
                        height: Math.round(13 * root.s)
                        color: Math.round(beat.value) !== index + 1 ? "#2b2b2b" : (index === 0 ? "#ff4b40" : Theme.accent)
                    }
                }
            }
        }
    }
}
