import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Window
import "../Theme"

// Segmented level meter (vertical or horizontal) for a vu_meter control.
//
// The segments are drawn twice with static colors (dark and lit) and the lit
// copy is clipped to the current level, so a level change only resizes one
// item instead of re-evaluating every segment. This keeps the meters cheap
// while the waveforms are rendering.
//
// Every segment and every gap is on whole screen pixels: the gaps are all
// exactly one pixel and the segments differ by one pixel at most, spread
// evenly over the meter. Fractional sizes made gaps of zero to two pixels and
// segments of uneven sizes while the meter moved.
Item {
    id: root

    required property string group
    property string key: "vu_meter"
    property string peakKey: "peak_indicator"
    property bool horizontal: false
    property int segments: 16
    // Green, yellow and red at the top (peaks) even for a deck meter
    property bool classicColors: false
    readonly property real level: proxy.parameter
    // Level in whole segments, like a hardware meter
    readonly property int litCount: Math.round(Math.max(0, Math.min(1, level)) * segments)

    // Layout in screen pixels
    readonly property real dpr: Screen.devicePixelRatio > 0 ? Screen.devicePixelRatio : 1
    readonly property int gapPx: Math.max(1, Math.round(dpr))
    readonly property int lengthPx: Math.floor((horizontal ? width : height) * dpr)
    // Length of a segment and its gap, in pixels with the fraction
    readonly property real pitchPx: (lengthPx + gapPx) / segments
    readonly property real gap: gapPx / dpr
    readonly property real thickness: Math.max(1, Math.round((horizontal ? height : width) * dpr)) / dpr
    readonly property real usedLength: lengthPx / dpr

    // Meters of a deck light up in the color of the deck (A red, B blue)
    readonly property int deckNumber: {
        const match = /^\[Channel(\d+)\]$/.exec(group);
        return match ? parseInt(match[1]) : 0;
    }

    // FLX-B: VU moderno em degrade, verde no som baixo, passando por lima,
    // amarelo e laranja, ate o vermelho de aviso no topo (igual em todos)
    // RGB: espectro do azul ao vermelho (o VU do TRACK IDJ LIMITER)
    property bool rgb: false
    readonly property var rgbStops: [
        {at: 0.0, color: Qt.rgba(40 / 255, 90 / 255, 255 / 255, 1)},
        {at: 0.32, color: Qt.rgba(0 / 255, 229 / 255, 255 / 255, 1)},
        {at: 0.58, color: Qt.rgba(19 / 255, 217 / 255, 107 / 255, 1)},
        {at: 0.76, color: Qt.rgba(255 / 255, 226 / 255, 31 / 255, 1)},
        {at: 0.88, color: Qt.rgba(255 / 255, 122 / 255, 26 / 255, 1)},
        {at: 1.0, color: Qt.rgba(255 / 255, 45 / 255, 61 / 255, 1)}
    ]
    readonly property var colorStops: root.rgb ? root.rgbStops : root.classicStops
    readonly property var classicStops: [
        {at: 0.0, color: Qt.rgba(19 / 255, 217 / 255, 107 / 255, 1)},
        {at: 0.55, color: Qt.rgba(168 / 255, 239 / 255, 47 / 255, 1)},
        {at: 0.74, color: Qt.rgba(255 / 255, 210 / 255, 31 / 255, 1)},
        {at: 0.87, color: Qt.rgba(255 / 255, 122 / 255, 26 / 255, 1)},
        {at: 1.0, color: Qt.rgba(255 / 255, 45 / 255, 61 / 255, 1)}
    ]
    // Color of a segment, segment 0 is the lowest one
    function segmentColor(segment) {
        const f = segments > 1 ? segment / (segments - 1) : 0;
        for (let i = 1; i < colorStops.length; i++) {
            const a = colorStops[i - 1];
            const b = colorStops[i];
            if (f <= b.at) {
                const t = (f - a.at) / (b.at - a.at);
                const ca = a.color;
                const cb = b.color;
                return Qt.rgba(ca.r + (cb.r - ca.r) * t, ca.g + (cb.g - ca.g) * t,
                        ca.b + (cb.b - ca.b) * t, 1);
            }
        }
        return colorStops[colorStops.length - 1].color;
    }
    // Start of a segment along the meter from the bottom or the left, in
    // whole pixels (item units)
    function segmentStart(segment) {
        return Math.round(segment * pitchPx) / dpr;
    }
    function segmentLength(segment) {
        return (Math.round((segment + 1) * pitchPx) - Math.round(segment * pitchPx) - gapPx) / dpr;
    }
    // Offset of a segment from the top or the left
    function segmentOffset(segment) {
        return horizontal ? segmentStart(segment) : usedLength - segmentStart(segment) - segmentLength(segment);
    }

    implicitWidth: horizontal ? 80 : 6
    implicitHeight: horizontal ? 8 : 80

    Mixxx.ControlProxy {
        id: proxy

        group: root.group
        key: root.key
    }
    Mixxx.ControlProxy {
        id: peakProxy

        group: root.group
        key: root.peakKey
    }

    // The segments, on whole pixels
    Item {
        id: bar

        x: 0
        y: 0
        width: root.horizontal ? root.usedLength : root.thickness
        height: root.horizontal ? root.thickness : root.usedLength

        // Dark segments
        Repeater {
            model: root.segments

            Rectangle {
                required property int index

                x: root.horizontal ? root.segmentOffset(index) : 0
                y: root.horizontal ? 0 : root.segmentOffset(index)
                width: root.horizontal ? root.segmentLength(index) : root.thickness
                height: root.horizontal ? root.thickness : root.segmentLength(index)
                color: Theme.vuOff
            }
        }

        // Lit segments, clipped to the level (from the bottom or the left);
        // the edge of the clip is always on a gap
        Item {
            id: litClip

            readonly property real length: root.litCount > 0 ? root.segmentStart(root.litCount) - root.gap : 0

            clip: true
            x: 0
            y: root.horizontal ? 0 : bar.height - length
            width: root.horizontal ? length : bar.width
            height: root.horizontal ? bar.height : length

            Item {
                x: 0
                y: -litClip.y
                width: bar.width
                height: bar.height

                Repeater {
                    model: root.segments

                    Rectangle {
                        required property int index

                        x: root.horizontal ? root.segmentOffset(index) : 0
                        y: root.horizontal ? 0 : root.segmentOffset(index)
                        width: root.horizontal ? root.segmentLength(index) : root.thickness
                        height: root.horizontal ? root.thickness : root.segmentLength(index)
                        color: root.segmentColor(index)
                    }
                }
            }
        }

        // Peak indicator on the last segment
        Rectangle {
            visible: peakProxy.value > 0
            x: root.horizontal ? root.segmentOffset(root.segments - 1) : 0
            y: root.horizontal ? 0 : root.segmentOffset(root.segments - 1)
            width: root.horizontal ? root.segmentLength(root.segments - 1) : root.thickness
            height: root.horizontal ? root.thickness : root.segmentLength(root.segments - 1)
            color: "#ff2d3d"
        }
    }
}
