import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Window
import "../Theme"

// Jog wheel of the FLX4 - DJ deck: a ring that fills with the track progress,
// each part of it in the color of the hot cue it starts at (the waveform
// color before the first cue; the part still to play dimmed), the current BPM, the KEY lock badge, the key shift in
// semitones and a needle that turns with the record (33 1/3 rpm). Drag to
// scratch, wheel to nudge, like the jog of the FLX4.
Item {
    id: root

    required property string group
    required property color accent
    // IN ADJ / OUT ADJ of the deck: turning the jog moves the loop point
    // instead of scratching, like the jog of the FLX4
    property bool loopAdjusting: false

    // Degrees turned (clockwise positive) while loopAdjusting
    signal loopAdjustTurned(real degrees)

    readonly property real size: Math.min(width, height)
    readonly property real progress: Math.max(0, Math.min(1, playPositionProxy.value))
    readonly property real elapsed: durationProxy.value * root.progress
    readonly property real needleAngle: (root.elapsed * 33.333 / 60 * 360) % 360
    readonly property bool trackLoaded: trackSamplesProxy.value > 0
    // Color before the first hot cue (and of hot cues without a color): the
    // bass color of the waveforms (CORES), lighter when it is too dark to
    // see on the black ring
    readonly property color waveColor: Theme.waveformLow.hslLightness < 0.35
            ? Qt.lighter(Theme.waveformLow, 1.8) : Theme.waveformLow
    // Color of the ring part under the play position (needle and dot)
    readonly property color partColor: {
        let color = root.waveColor;
        for (const part of root.segments) {
            if (part.start <= root.progress) {
                color = part.color;
            }
        }
        return color;
    }

    Mixxx.ControlProxy {
        id: trackSamplesProxy

        group: root.group
        key: "track_samples"
    }
    Mixxx.ControlProxy {
        id: durationProxy

        group: root.group
        key: "duration"
    }
    Mixxx.ControlProxy {
        id: playPositionProxy

        group: root.group
        key: "playposition"
    }
    Mixxx.ControlProxy {
        id: bpmProxy

        group: root.group
        key: "bpm"
    }
    Mixxx.ControlProxy {
        id: keylockProxy

        group: root.group
        key: "keylock"
    }
    Mixxx.ControlProxy {
        id: pitchAdjustProxy

        group: root.group
        key: "pitch_adjust"
    }
    Mixxx.ControlProxy {
        id: trackSamplesForCues

        group: root.group
        key: "track_samples"
    }
    // Hot cue positions and colors for the ring
    Repeater {
        id: hotcues

        model: 36

        Item {
            id: hotcue

            required property int index
            readonly property real position: positionProxy.value
            readonly property real colorValue: colorProxy.value
            // Every change redraws the ring: the parts read the items with
            // itemAt, which does not follow a cue arriving after the deck was
            // made (a track already loaded at start had a gray ring)
            onPositionChanged: root.cueRevision++
            onColorValueChanged: root.cueRevision++
            Component.onCompleted: root.cueRevision++

            Mixxx.ControlProxy {
                id: positionProxy

                group: root.group
                key: "hotcue_" + (hotcue.index + 1) + "_position"
            }
            Mixxx.ControlProxy {
                id: colorProxy

                group: root.group
                key: "hotcue_" + (hotcue.index + 1) + "_color"
            }
        }
    }
    // Ring parts: [{start, color}] sorted by position, as fractions
    // Counts the hot cue changes, so the parts below are made again
    property int cueRevision: 0
    readonly property var segments: {
        const revision = root.cueRevision;
        const samples = trackSamplesForCues.value;
        const list = [{start: 0, color: root.waveColor.toString()}];
        if (samples <= 0) {
            return list;
        }
        const cues = [];
        for (let i = 0; i < hotcues.count; i++) {
            const item = hotcues.itemAt(i);
            if (item && item.position >= 0) {
                const color = item.colorValue >= 0
                        ? "#" + Math.round(item.colorValue).toString(16).padStart(6, "0")
                        : root.waveColor.toString();
                cues.push({start: Math.max(0, Math.min(1, item.position / samples)), color: color});
            }
        }
        cues.sort((a, b) => a.start - b.start);
        return list.concat(cues);
    }

    Mixxx.ControlProxy {
        id: scratchProxy

        group: root.group
        key: "scratch2"
    }
    Mixxx.ControlProxy {
        id: scratchEnableProxy

        group: root.group
        key: "scratch2_enable"
    }
    Mixxx.ControlProxy {
        id: wheelProxy

        group: root.group
        key: "wheel"
    }

    Item {
        id: disc

        anchors.centerIn: parent
        width: root.size
        height: root.size

        // Progress ring (dark track, each hot cue part in its color, dimmed until
        // it plays) and the face with a thin line in the deck color, painted
        // together with one geometry: round, concentric circles
        Canvas {
            id: ring

            // Repaint on whole tenths of a degree only, not on every frame
            property real shown: Math.round(root.progress * 3600) / 3600
            property var parts: root.segments
            property color faceColor: Theme.deckBody
            property color lineColor: root.accent
            property real lineFraction: Math.max(1, Math.round(root.size / 250)) / Math.max(1, root.size)
            // On the pixels of the screen (at most twice the size, light on 4K):
            // a Canvas paints at the size of the item and was scaled up on a scaled
            // screen, the circles had steps
            readonly property real pixelRatio: Math.min(2, Math.max(1, Screen.devicePixelRatio))

            // Two pixels of room around the disc: its edge is never on the last row
            // of the canvas, where it was cut (a flat bottom without its outline)
            readonly property real room: 2

            x: -room
            y: -room
            width: Math.round((parent.width + room * 2) * pixelRatio)
            height: Math.round((parent.height + room * 2) * pixelRatio)
            scale: (parent.width + room * 2) / Math.max(1, width)
            transformOrigin: Item.TopLeft
            smooth: true
            onShownChanged: requestPaint()
            onPartsChanged: requestPaint()
            onFaceColorChanged: requestPaint()
            onLineColorChanged: requestPaint()
            onLineFractionChanged: requestPaint()
            onWidthChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d");
                ctx.reset();
                // The disc, in the middle of the room around it
                const pad = width * room / (parent.width + room * 2);
                const disc = width - pad * 2;
                ctx.translate(pad, pad);
                const c = disc / 2;
                const w = disc * 0.05;
                const r = c - w / 2;
                const top = -Math.PI / 2;
                // Face with its line in the deck color right on the inner edge of the
                // ring, under it: no gap of a fraction of a pixel between them, that
                // came and went round the circle
                ctx.fillStyle = lineColor;
                ctx.beginPath();
                ctx.arc(c, c, c - w + 1, 0, Math.PI * 2);
                ctx.fill();
                ctx.fillStyle = faceColor;
                ctx.beginPath();
                ctx.arc(c, c, c - w - disc * lineFraction, 0, Math.PI * 2);
                ctx.fill();
                // Arc: every part is painted once, in its final color (the parts still to
                // play are the cue color dimmed over the dark track, blended here), each one
                // a pixel over the next: no thin gaps where two parts meet and no dark rim
                // of a part painted under another one
                const seam = 1 / r;
                const arc = function(from, to, color) {
                    ctx.strokeStyle = color;
                    ctx.beginPath();
                    ctx.arc(c, c, r, top + Math.PI * 2 * from, top + Math.PI * 2 * to + (to < 1 ? seam : 0));
                    ctx.stroke();
                };
                ctx.lineWidth = w;
                if (parts.length === 0 || parts[0].start > 0) {
                    arc(0, parts.length > 0 ? parts[0].start : 1, "#33363b");
                }
                for (let i = 0; i < parts.length; i++) {
                    const start = parts[i].start;
                    const end = i + 1 < parts.length ? parts[i + 1].start : 1;
                    if (end <= start) {
                        continue;
                    }
                    const color = Qt.lighter(parts[i].color, 1);
                    const played = Math.max(start, Math.min(end, shown));
                    // Played: the cue color
                    if (played > start) {
                        arc(start, played, color);
                    }
                    // Still to play: the cue color dimmed
                    if (end > played) {
                        arc(played, end, Qt.tint("#33363b", Qt.rgba(color.r, color.g, color.b, 0.28)));
                    }
                }
                // Thin black outline on the edge of the disc
                ctx.lineWidth = disc / Math.max(1, root.size);
                ctx.strokeStyle = "#000000";
                ctx.beginPath();
                ctx.arc(c, c, c - ctx.lineWidth / 2, 0, Math.PI * 2);
                ctx.stroke();
            }
        }
        // Texts above the needle
        Text {
            renderType: Text.NativeRendering
            z: 2
            anchors.horizontalCenter: parent.horizontalCenter
            y: root.size * 0.19
            text: root.trackLoaded && bpmProxy.value > 0 ? bpmProxy.value.toFixed(1) : "0.0"
            color: "#f2f2f2"
            font.family: Theme.fontFamily
            font.bold: true
            font.pixelSize: Math.round(root.size * 0.145)
        }
        // KEY badge: key lock (click toggles it)
        Rectangle {
            z: 2
            x: root.size * 0.145
            y: root.size * 0.46
            width: root.size * 0.234
            height: root.size * 0.097
            color: keylockProxy.value > 0 ? root.accent : "#26292d"

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: qsTr("KEY")
                color: keylockProxy.value > 0 ? "white" : Theme.textFaint
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(root.size * 0.068)
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: keylockProxy.value = keylockProxy.value > 0 ? 0 : 1
            }
        }
        // Key shift in semitones (KEY SHIFT pads of the FLX4)
        Text {
            renderType: Text.NativeRendering
            z: 2
            x: root.size * 0.65
            y: root.size * 0.46
            height: root.size * 0.097
            verticalAlignment: Text.AlignVCenter
            readonly property int semitones: Math.round(pitchAdjustProxy.value)
            text: semitones === 0 ? "±0" : (semitones > 0 ? "+" + semitones : "−" + (-semitones))
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(root.size * 0.077)
        }
        // Needle turning with the record
        Item {
            anchors.centerIn: parent
            width: 0
            height: 0
            rotation: root.needleAngle + 194

            Rectangle {
                x: -width / 2
                y: 0
                width: 2 * Math.round(Math.max(4, root.size * 0.04) / 2)
                height: root.size * 0.42
                radius: width / 2
                color: root.partColor
                antialiasing: true
            }
        }
        Rectangle {
            anchors.centerIn: parent
            width: 2 * Math.round(Math.max(10, root.size * 0.08) / 2)
            height: width
            radius: width / 2
            antialiasing: true
            color: root.partColor
        }

        MouseArea {
            id: jogMouse

            property real lastAngle: 0
            property real lastTime: 0
            property real speed: 0

            function angleAt(x, y) {
                return Math.atan2(y - height / 2, x - width / 2) * 180 / Math.PI;
            }
            function release() {
                scratchStop.stop();
                scratchProxy.value = 0;
                scratchEnableProxy.value = 0;
            }

            anchors.fill: parent
            onPressed: function(mouse) {
                lastAngle = angleAt(mouse.x, mouse.y);
                lastTime = Date.now();
                speed = 0;
                if (root.loopAdjusting) {
                    return;
                }
                scratchProxy.value = 0;
                scratchEnableProxy.value = 1;
            }
            onPositionChanged: function(mouse) {
                const angle = angleAt(mouse.x, mouse.y);
                const now = Date.now();
                let delta = angle - lastAngle;
                if (delta > 180) {
                    delta -= 360;
                } else if (delta < -180) {
                    delta += 360;
                }
                const seconds = Math.max(0.005, (now - lastTime) / 1000);
                lastAngle = angle;
                lastTime = now;
                if (root.loopAdjusting) {
                    root.loopAdjustTurned(delta);
                    return;
                }
                // scratch2 is the playback speed: 1 = one revolution in 1.8 s
                const instant = (delta / 360 / seconds) / (33.333 / 60);
                speed = speed + 0.6 * (instant - speed);
                scratchProxy.value = speed;
                scratchStop.restart();
            }
            onReleased: release()
            onCanceled: release()
            onWheel: function(wheel) {
                if (root.loopAdjusting) {
                    root.loopAdjustTurned(wheel.angleDelta.y / 120 * 10);
                    return;
                }
                wheelProxy.value = wheel.angleDelta.y / 120 * 0.5;
                nudgeReset.restart();
            }
        }
        // The record stops under a still mouse
        Timer {
            id: scratchStop

            interval: 60
            onTriggered: {
                jogMouse.speed = 0;
                scratchProxy.value = 0;
            }
        }
        Timer {
            id: nudgeReset

            interval: 120
            onTriggered: wheelProxy.value = 0
        }
    }
}
