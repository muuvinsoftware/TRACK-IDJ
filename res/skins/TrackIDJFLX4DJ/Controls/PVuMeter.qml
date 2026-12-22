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

    // Color of a segment, segment 0 is the lowest one
    function segmentColor(segment) {
        if (deckNumber > 0 && !classicColors) {
            const deckColor = Theme.deckAccent(deckNumber);
            return segment >= segments - 5 ? Qt.lighter(deckColor, 1.35) : deckColor;
        }
        if (segment >= segments - 2) {
            return Theme.warning;
        }
        return segment >= segments - 5 ? Theme.vuYellow : Theme.vuGreen;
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
            color: Theme.warning
        }
    }
}
