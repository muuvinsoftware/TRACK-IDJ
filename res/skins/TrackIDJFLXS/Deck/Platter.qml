import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Window
import QtQuick.Shapes
import "../Theme"

// Virtual deck: white platter face inside a black ring whose gray arc shows
// the track progress, BPM, tempo change, tempo range and
// elapsed/remaining time. Drag to scratch, wheel to nudge.
Item {
    id: root

    required property string group
    readonly property color deckAccent: {
        const match = root.group.match(/\[Channel(\d+)\]/);
        return Theme.deckAccent(match ? Number(match[1]) : 1);
    }

    // Tempo of tracks whose tempo varies (live recordings, disco, edits): the
    // BPM follows the part that is playing, an arrow shows whether that part
    // is faster or slower than the main tempo and the range is shown below
    readonly property var deckTrack: {
        const player = Mixxx.PlayerManager.getPlayer(root.group);
        return player ? player.currentTrack : null;
    }
    readonly property bool variableTempo: root.deckTrack ? root.deckTrack.variableTempo : false
    readonly property real tempoDeviation: fileBpmProxy.value > 0 && localBpmProxy.value > 0
            ? localBpmProxy.value / fileBpmProxy.value - 1 : 0
    // Blue BPM like the Serato virtual deck
    // The same color as the other numbers of the platter (time, pitch)
    readonly property color bpmColor: Theme.accent

    readonly property real elapsed: durationProxy.value * playPositionProxy.value
    readonly property real remaining: Math.max(0, durationProxy.value - elapsed)
    readonly property real tempoPercent: (rateRatioProxy.value - 1) * 100
    // Reading mark of the platter, like Serato: turns at 33 1/3 RPM with
    // the track position, so it also follows scratching and jumps.
    readonly property real markAngle: (elapsed * 33.333 / 60 * 360) % 360
    // 33 1/3 rpm
    readonly property real size: Math.min(width, height)
    readonly property real ringWidth: size * 0.09

    function formatTime(seconds) {
        if (!Number.isFinite(seconds) || seconds < 0) {
            seconds = 0;
        }
        const minutes = Math.floor(seconds / 60);
        return minutes.toString().padStart(2, "0") + ":" + (seconds - minutes * 60).toFixed(1).padStart(4, "0");
    }

    implicitWidth: 170
    implicitHeight: 170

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
        id: localBpmProxy

        group: root.group
        key: "local_bpm"
    }
    Mixxx.ControlProxy {
        id: fileBpmProxy

        group: root.group
        key: "file_bpm"
    }
    Mixxx.ControlProxy {
        id: rateRatioProxy

        group: root.group
        key: "rate_ratio"
    }
    Mixxx.ControlProxy {
        id: rateRangeProxy

        group: root.group
        key: "rateRange"
    }
    Mixxx.ControlProxy {
        id: bpmProxy

        group: root.group
        key: "bpm"
    }
    Mixxx.ControlProxy {
        id: trackLoadedProxy

        group: root.group
        key: "track_loaded"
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

        // Sombra projetada do disco no painel (relevo 3D)
        Rectangle {
            x: 0
            y: Math.max(2, root.size * 0.018)
            width: parent.width
            height: parent.height
            radius: width / 2
            color: "#000000"
            opacity: 0.6
        }

        // The platter: black ring, progress arc on its outer edge (each hot cue
        // section in its color, dimmed until it plays, the deck color before the
        // first hot cue) and the white face, painted together with one geometry:
        // round, concentric circles without a seam where two of them meet
        Canvas {
            // Repaint on whole tenths of a degree only, not on every frame
            property real shown: Math.round(root.progressShown * 3600) / 3600
            property var parts: trackLoadedProxy.value > 0 ? root.ringSections : []
            property color ringColor: Theme.platterRing
            property color faceColor: Theme.platterFace
            property real ringFraction: root.ringWidth / Math.max(1, root.size)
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
            onRingColorChanged: requestPaint()
            onFaceColorChanged: requestPaint()
            onRingFractionChanged: requestPaint()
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
                // Black ring, under the inner half of the track only: its edge is never on
                // the outer edge of the track
                ctx.fillStyle = ringColor;
                ctx.beginPath();
                ctx.arc(c, c, c - w / 2, 0, Math.PI * 2);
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
                // White face
                const faceR = c - disc * ringFraction;
                ctx.fillStyle = faceColor;
                ctx.beginPath();
                ctx.arc(c, c, faceR, 0, Math.PI * 2);
                ctx.fill();
                // Relevo 3D do anel: luz em cima, sombra embaixo
                const ringLight = ctx.createLinearGradient(0, 0, 0, disc);
                ringLight.addColorStop(0, "rgba(255,255,255,0.16)");
                ringLight.addColorStop(0.5, "rgba(255,255,255,0.0)");
                ringLight.addColorStop(1, "rgba(0,0,0,0.30)");
                ctx.fillStyle = ringLight;
                ctx.beginPath();
                ctx.arc(c, c, c, 0, Math.PI * 2, false);
                ctx.arc(c, c, faceR, 0, Math.PI * 2, true);
                ctx.fill();
                // Relevo 3D da face: luz suave do alto, sombra na borda de baixo
                const faceShade = ctx.createLinearGradient(0, c - faceR, 0, c + faceR);
                faceShade.addColorStop(0, "rgba(255,255,255,0.0)");
                faceShade.addColorStop(0.55, "rgba(0,0,0,0.0)");
                faceShade.addColorStop(1, "rgba(0,0,0,0.16)");
                ctx.fillStyle = faceShade;
                ctx.beginPath();
                ctx.arc(c, c, faceR, 0, Math.PI * 2);
                ctx.fill();
                const faceEdge = ctx.createRadialGradient(c, c, faceR * 0.82, c, c, faceR);
                faceEdge.addColorStop(0, "rgba(0,0,0,0.0)");
                faceEdge.addColorStop(1, "rgba(0,0,0,0.20)");
                ctx.fillStyle = faceEdge;
                ctx.beginPath();
                ctx.arc(c, c, faceR, 0, Math.PI * 2);
                ctx.fill();
                // Aresta clara no topo da face (luz batendo na borda)
                ctx.lineWidth = Math.max(1, disc * 0.006);
                const rim = ctx.createLinearGradient(0, c - faceR, 0, c + faceR);
                rim.addColorStop(0, "rgba(255,255,255,0.9)");
                rim.addColorStop(0.5, "rgba(255,255,255,0.0)");
                rim.addColorStop(1, "rgba(0,0,0,0.25)");
                ctx.strokeStyle = rim;
                ctx.beginPath();
                ctx.arc(c, c, faceR - ctx.lineWidth / 2, 0, Math.PI * 2);
                ctx.stroke();
                // Thin black outline on the edge of the disc
                ctx.lineWidth = disc / Math.max(1, root.size);
                ctx.strokeStyle = "#000000";
                ctx.beginPath();
                ctx.arc(c, c, c - ctx.lineWidth / 2, 0, Math.PI * 2);
                ctx.stroke();
            }
        }

        // Reading mark like Serato: one stripe from the middle of the platter
        // to its outer edge (across the ring), under the pin and the texts, in
        // the color of the hot cue section that is playing (the deck color
        // before the first hot cue), like the progress arc
        Item {
            anchors.centerIn: parent
            width: disc.width
            height: disc.height
            rotation: root.markAngle
            visible: durationProxy.value > 0

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 0
                width: 2 * Math.round(Math.max(8, root.size * 0.045) / 2)
                height: parent.height / 2
                radius: width / 2
                antialiasing: true
                // No outline around the mark
                color: root.markColor
            }
        }

        // Platter pin in the middle, gray like on Serato, over the mark
        Rectangle {
            anchors.centerIn: parent
            width: 2 * Math.round(Math.max(10, root.size * 0.1) / 2)
            height: width
            radius: width / 2
            antialiasing: true
            color: "#8a8e95"
        }

        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            y: disc.height * 0.13
            spacing: 0

            Row {
                anchors.horizontalCenter: parent.horizontalCenter

                Text {
                    renderType: Text.NativeRendering
                    id: bpmInteger

                    text: bpmProxy.value > 0 ? Math.floor(bpmProxy.value) : "--"
                    color: root.bpmColor
                    font.family: Theme.fontFamily
                    font.bold: true
                    font.pixelSize: Math.max(14, root.size * 0.17)
                }
                Text {
                    renderType: Text.NativeRendering
                    // Align the decimal to the baseline of the integer part
                    y: bpmInteger.baselineOffset - baselineOffset
                    visible: bpmProxy.value > 0
                    text: "." + Math.floor((bpmProxy.value % 1) * 10)
                    color: root.bpmColor
                    font.family: Theme.fontFamily
                    font.bold: true
                    font.pixelSize: Math.max(10, root.size * 0.1)
                }
                // Live: the part playing now is faster or slower than the
                // main tempo of the track
                Text {
                    renderType: Text.NativeRendering
                    y: bpmInteger.baselineOffset - baselineOffset
                    visible: root.variableTempo && Math.abs(root.tempoDeviation) > 0.003
                    text: root.tempoDeviation > 0 ? " ▲" : " ▼"
                    color: root.bpmColor
                    font.family: Theme.fontFamily
                    font.bold: true
                    font.pixelSize: Math.max(8, root.size * 0.07)
                }
            }
            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                // Tempo range of a variable tempo track, with the pitch
                text: root.variableTempo && root.deckTrack
                        ? "VAR " + (root.deckTrack.bpmMin * rateRatioProxy.value).toFixed(1) +
                          "–" + (root.deckTrack.bpmMax * rateRatioProxy.value).toFixed(1)
                        : "BPM"
                color: root.bpmColor
                font.family: Theme.fontFamily
                font.bold: true
                font.pixelSize: Math.max(7, root.size * 0.045)
            }
        }
        // Tempo change left of the platter pin, tempo range right of it, both
        // with the same distance to the pin so they never touch it
        Text {
            renderType: Text.NativeRendering
            anchors.right: parent.horizontalCenter
            anchors.rightMargin: root.size * 0.07
            anchors.verticalCenter: parent.verticalCenter
            text: (root.tempoPercent >= 0 ? "+" : "") + root.tempoPercent.toFixed(1) + "%"
            color: Theme.platterText
            font.family: Theme.fontFamily
            font.pixelSize: Math.max(8, root.size * 0.075)
        }
        Text {
            renderType: Text.NativeRendering
            anchors.left: parent.horizontalCenter
            anchors.leftMargin: root.size * 0.07
            anchors.verticalCenter: parent.verticalCenter
            text: "±" + Math.round(rateRangeProxy.value * 100)
            color: Theme.platterText
            font.family: Theme.fontFamily
            font.pixelSize: Math.max(8, root.size * 0.075)
        }
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            y: disc.height * 0.565
            spacing: -2

            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.formatTime(root.elapsed)
                color: Theme.platterText
                font.family: Theme.fontFamily
                font.bold: true
                font.pixelSize: Math.max(10, root.size * 0.11)
            }
            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.formatTime(root.remaining)
                color: Theme.platterText
                font.family: Theme.fontFamily
                font.bold: true
                font.pixelSize: Math.max(10, root.size * 0.11)
            }
        }

        MouseArea {
            id: platterMouse

            property real lastAngle: 0
            property real lastTime: 0
            // Smoothed speed: the mouse events come every few milliseconds
            // and a millisecond clock alone makes the scratch tremble
            property real speed: 0

            anchors.fill: parent

            function angleAt(x, y) {
                return Math.atan2(y - height / 2, x - width / 2) * 180 / Math.PI;
            }

            onPressed: function(mouse) {
                lastAngle = angleAt(mouse.x, mouse.y);
                lastTime = Date.now();
                speed = 0;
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
                // scratch2 is the playback speed: 1 = one revolution in 1.8 s
                const instant = (delta / 360 / seconds) / (33.333 / 60);
                speed = speed + 0.6 * (instant - speed);
                scratchProxy.value = speed;
                scratchStop.restart();
            }
            onReleased: {
                scratchStop.stop();
                scratchProxy.value = 0;
                scratchEnableProxy.value = 0;
            }
            // A press taken away (focus lost, system dialog) must not leave
            // the record held
            onCanceled: {
                scratchStop.stop();
                scratchProxy.value = 0;
                scratchEnableProxy.value = 0;
            }
            onWheel: function(wheel) {
                wheelProxy.value = wheel.angleDelta.y / 120 * 0.5;
                nudgeReset.restart();
            }
        }
    }

    // The progress arc is a vector shape that is re-tessellated on every
    // change. Updating it a few times per second is plenty for a progress
    // indicator and keeps the GUI thread free for the waveforms.
    property real progressShown: 0
    // Parts of the progress arc, {start, end, color} as track fractions
    property var progressSegments: []
    // All hot cue sections [{start, color}] for the progress arc
    property var ringSections: []
    property string ringSectionsKey: ""
    // The same parts over the whole track
    property var cueSegments: []
    property string cueSegmentsKey: ""
    property string progressSegmentsKey: ""
    // Color of the hot cue section under the play position
    readonly property color markColor: {
        let color = root.deckAccent;
        for (const segment of root.cueSegments) {
            if (segment.start <= root.progressShown) {
                color = segment.color;
            }
        }
        return color;
    }
    Timer {
        interval: 250
        repeat: true
        running: true
        triggeredOnStart: true
        onTriggered: {
            const progress = Math.round(playPositionProxy.value * 500) / 500;
            if (progress !== root.progressShown) {
                root.progressShown = progress;
            }
            root.updateProgressSegments();
        }
    }

    // Splits the progress arc at the hot cues: from each hot cue to the next
    // one the arc takes the color of that cue
    function updateProgressSegments() {
        const samples = trackSamplesProxy.value;
        const sections = [];
        if (samples > 0) {
            for (let i = 0; i < hotcues.count; i++) {
                const hotcue = hotcues.itemAt(i);
                if (!hotcue || hotcue.status <= 0 || hotcue.position < 0) {
                    continue;
                }
                sections.push({
                    start: Math.min(1, hotcue.position / samples),
                    color: hotcue.color >= 0
                            ? "#" + Math.round(hotcue.color).toString(16).padStart(6, "0")
                            : root.deckAccent.toString()
                });
            }
        }
        sections.sort((a, b) => a.start - b.start);
        sections.unshift({start: 0, color: root.deckAccent.toString()});
        const sectionsKey = JSON.stringify(sections);
        if (sectionsKey !== root.ringSectionsKey) {
            root.ringSectionsKey = sectionsKey;
            root.ringSections = sections;
        }
        const whole = [];
        for (let i = 0; i < sections.length; i++) {
            const end = i + 1 < sections.length ? sections[i + 1].start : 1;
            if (end > sections[i].start) {
                whole.push({start: sections[i].start, end: end, color: sections[i].color});
            }
        }
        const wholeKey = JSON.stringify(whole);
        if (wholeKey !== root.cueSegmentsKey) {
            root.cueSegmentsKey = wholeKey;
            root.cueSegments = whole;
        }
        const segments = [];
        for (let i = 0; i < sections.length; i++) {
            const start = sections[i].start;
            const end = Math.min(i + 1 < sections.length ? sections[i + 1].start : 1,
                    root.progressShown);
            if (end > start) {
                segments.push({start: start, end: end, color: sections[i].color});
            }
        }
        // Only rebuild the arcs when something changed
        const key = JSON.stringify(segments);
        if (key !== root.progressSegmentsKey) {
            root.progressSegmentsKey = key;
            root.progressSegments = segments;
        }
    }

    Mixxx.ControlProxy {
        id: trackSamplesProxy

        group: root.group
        key: "track_samples"
    }

    // All hot cues of the deck (the waveforms use all of them too)
    Repeater {
        id: hotcues

        model: 36

        Item {
            required property int index
            readonly property real status: statusProxy.value
            readonly property real position: positionProxy.value
            readonly property real color: colorProxy.value

            visible: false

            Mixxx.ControlProxy {
                id: statusProxy

                group: root.group
                key: "hotcue_" + (index + 1) + "_status"
            }
            Mixxx.ControlProxy {
                id: positionProxy

                group: root.group
                key: "hotcue_" + (index + 1) + "_position"
            }
            Mixxx.ControlProxy {
                id: colorProxy

                group: root.group
                key: "hotcue_" + (index + 1) + "_color"
            }
        }
    }

    // Holding the platter still stops the playback like a real record
    Timer {
        id: scratchStop

        interval: 50
        onTriggered: {
            platterMouse.speed = 0;
            scratchProxy.value = 0;
        }
    }
    Timer {
        id: nudgeReset

        interval: 80
        onTriggered: wheelProxy.value = 0
    }
}
