import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"
import "../../../qml/Mixxx/Controls" as MixxxControls

// Beat grid ticks of one deck, used in the strip between the two scrolling
// waveforms to compare the phase of both decks at a glance. It shares the
// zoom of the deck's waveform so the ticks line up with its beat grid.
Item {
    id: root

    required property string group
    property color tickColor: Theme.beatTick

    Mixxx.ControlProxy {
        id: zoomProxy

        group: Mixxx.Config.waveformZoomSynchronization ? "[Channel1]" : root.group
        key: "waveform_zoom"
    }

    MixxxControls.WaveformDisplay {
        anchors.fill: parent
        group: root.group
        backgroundColor: Theme.waveformBackground
        frameRate: Mixxx.Config.waveformFrameRate > 0 ? Mixxx.Config.waveformFrameRate : 60
        zoom: zoomProxy.value > 0 ? zoomProxy.value : Mixxx.Config.waveformDefaultZoom

        Mixxx.WaveformRendererBeat {
            color: root.tickColor
        }
    }
}
