import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Theme"

// Waveform speed (zoom) like in Traktor: "+" zooms in, so the waveform
// shows more detail and scrolls faster, "−" zooms out and shows more of the
// track. Shares the zoom group of the waveform (deck 1 when the zoom is
// synchronized between the decks).
Column {
    id: root

    required property string group
    property real s: 1

    readonly property string zoomGroup: Mixxx.Config.waveformZoomSynchronization ? "[Channel1]" : root.group
    readonly property int buttonSize: Math.round(20 * root.s)

    spacing: Math.round(3 * root.s)

    // The chosen zoom also becomes the default zoom, so it is remembered
    // the next time Mixxx starts
    function setZoom(zoom) {
        const clamped = Math.max(1, Math.min(10, zoom));
        zoomProxy.value = clamped;
        Mixxx.Config.waveformDefaultZoom = clamped;
    }

    Mixxx.ControlProxy {
        id: zoomProxy

        group: root.zoomGroup
        key: "waveform_zoom"
    }

    PButton {
        width: root.buttonSize
        height: root.buttonSize
        text: "+"
        inactiveColor: Theme.zoomButton
        fontSize: Math.round(13 * root.s)
        onClicked: root.setZoom(zoomProxy.value - 1)
    }
    PButton {
        width: root.buttonSize
        height: root.buttonSize
        text: "−"
        inactiveColor: Theme.zoomButton
        fontSize: Math.round(13 * root.s)
        onClicked: root.setZoom(zoomProxy.value + 1)
    }
}
