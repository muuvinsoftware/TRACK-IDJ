import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Scrolling waveform of one deck standing up, like the Vertical layout of
// Serato DJ Pro: the track comes from the bottom and runs up past the play
// position, the zoom + / − at the bottom. It is the horizontal waveform
// turned a quarter clockwise, so cues, loops and the beat grid stay the same.
Rectangle {
    id: root

    required property string group
    property real s: 1

    color: Theme.waveformBackground
    clip: true

    Item {
        id: waveformArea

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: zoom.top
        anchors.bottomMargin: Math.round(4 * root.s)
        clip: true

        ProWaveformDisplay {
            anchors.centerIn: parent
            width: waveformArea.height
            height: waveformArea.width
            rotation: 90
            letterRotation: -90
            group: root.group
        }
        Mixxx.PlayerDropArea {
            anchors.fill: parent
            group: root.group
        }
    }

    // Waveform speed (zoom) + / − under the waveform
    ZoomButtons {
        id: zoom

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Math.round(4 * root.s)
        group: root.group
        s: root.s
        horizontal: true
    }
}
