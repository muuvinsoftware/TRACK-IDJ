import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Layouts
import "../Theme"

// Middle of the deck area, top to bottom: overview of deck 1 with its hot
// cues, scrolling waveform of deck 1, beat ticks of both decks, scrolling
// waveform of deck 2 and the overview of deck 2.
Rectangle {
    id: root

    // Both overviews have the same height and both scrolling waveforms
    // share the rest equally, so the two decks look the same
    property int overviewHeight: 36
    // Whole pixels for every part, so the lines between them are all sharp
    // and the same thickness (a part on half a pixel blurs its line)
    readonly property int ticksHeight: Math.round(root.height * 0.1)
    readonly property int waveformHeight: Math.max(0, Math.floor(
            (root.height - 2 * root.overviewHeight - root.ticksHeight - 4 * 2) / 2))

    color: Theme.waveformBackground

    ColumnLayout {
        anchors.fill: parent
        spacing: 2

        ProOverview {
            Layout.fillWidth: true
            Layout.preferredHeight: root.overviewHeight
            group: "[Channel1]"
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: root.waveformHeight
            Layout.maximumHeight: root.waveformHeight
            spacing: 2

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ProWaveformDisplay {
                    anchors.fill: parent
                    group: "[Channel1]"
                }
                Mixxx.PlayerDropArea {
                    anchors.fill: parent
                    group: "[Channel1]"
                }
            }
            // Waveform speed (zoom) + / − beside the waveform
            Item {
                Layout.preferredWidth: 26
                Layout.fillHeight: true

                ZoomButtons {
                    anchors.centerIn: parent
                    group: "[Channel1]"
                }
            }
        }

        // Beat ticks: deck 1 on top, deck 2 below
        Column {
            Layout.fillWidth: true
            // Same width as the scrolling waveforms (their zoom buttons take
            // 26 px and the spacing 2 px on the right), so the ticks line up
            // with the beat grid lines
            Layout.rightMargin: 28
            Layout.preferredHeight: root.ticksHeight
            Layout.maximumHeight: root.ticksHeight
            spacing: 1

            BeatTicks {
                width: parent.width
                height: (parent.height - 3) / 2
                group: "[Channel1]"
                tickColor: Theme.beatTick
            }
            // Subtle line in the middle that parts deck A from deck B, from
            // edge to edge (also under the zoom buttons column), below the
            // play position line
            // (in an Item of the Column width: a wider child would widen the
            // Column and loop its layout)
            Item {
                width: parent.width
                height: 1
                z: -1

                Rectangle {
                    width: parent.width + 28
                    // Traco branco suave que separa a waveform do deck 1 da do deck 2
                    height: 1
                    color: "#ffffff"
                    opacity: 0.35
                }
            }
            BeatTicks {
                width: parent.width
                height: (parent.height - 3) / 2
                group: "[Channel2]"
                tickColor: Theme.beatTick
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: root.waveformHeight
            Layout.maximumHeight: root.waveformHeight
            spacing: 2

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ProWaveformDisplay {
                    anchors.fill: parent
                    group: "[Channel2]"
                }
                Mixxx.PlayerDropArea {
                    anchors.fill: parent
                    group: "[Channel2]"
                }
            }
            // Waveform speed (zoom) + / − beside the waveform
            Item {
                Layout.preferredWidth: 26
                Layout.fillHeight: true

                ZoomButtons {
                    anchors.centerIn: parent
                    group: "[Channel2]"
                }
            }
        }

        ProOverview {
            Layout.fillWidth: true
            Layout.preferredHeight: root.overviewHeight
            group: "[Channel2]"
        }
    }
}
