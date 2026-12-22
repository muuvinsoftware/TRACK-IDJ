import QtQuick
import QtQuick.Layouts
import "../Controls"
import "../Theme"

// One deck: the track info header, the beat grid alignment bar (always
// visible, like the standard Mixxx skins) and the deck body, with a stereo
// level meter along the whole deck on the side facing the waveforms.
RowLayout {
    id: root

    required property int deckNumber
    property int headerHeight: 72
    property int gridBarHeight: 26
    property real s: 1

    readonly property string group: "[Channel" + root.deckNumber + "]"

    // Deck B has the meter on its left, next to the waveforms
    LayoutMirroring.enabled: root.deckNumber % 2 === 0
    spacing: 0

    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        // The deck body mirrors itself, keep its own reading order
        LayoutMirroring.enabled: false
        spacing: 0

        DeckHeader {
            Layout.fillWidth: true
            Layout.preferredHeight: root.headerHeight
            group: root.group
            deckNumber: root.deckNumber
        }
        GridEditBar {
            Layout.fillWidth: true
            Layout.preferredHeight: root.gridBarHeight
            group: root.group
        }
        DeckPanel {
            Layout.fillWidth: true
            Layout.fillHeight: true
            group: root.group
            deckNumber: root.deckNumber
            mirrored: root.deckNumber % 2 === 0
        }
    }

    // Stereo level meter of the deck
    Rectangle {
        Layout.preferredWidth: Math.round(20 * root.s)
        Layout.fillHeight: true
        color: Theme.deckBody

        // Separator line towards the deck
        Rectangle {
            x: root.deckNumber % 2 === 0 ? parent.width - width : 0
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: 1
            color: Theme.border
        }
        Row {
            anchors.fill: parent
            anchors.leftMargin: Math.round(4.5 * root.s)
            anchors.rightMargin: Math.round(4.5 * root.s)
            anchors.topMargin: Math.round(8 * root.s)
            anchors.bottomMargin: Math.round(8 * root.s)
            spacing: Math.round(2 * root.s)

            PVuMeter {
                width: (parent.width - parent.spacing) / 2
                height: parent.height
                group: root.group
                key: "vu_meter_left"
                peakKey: "peak_indicator_left"
                segments: 30
            }
            PVuMeter {
                width: (parent.width - parent.spacing) / 2
                height: parent.height
                group: root.group
                key: "vu_meter_right"
                peakKey: "peak_indicator_right"
                segments: 30
            }
        }
    }
}
