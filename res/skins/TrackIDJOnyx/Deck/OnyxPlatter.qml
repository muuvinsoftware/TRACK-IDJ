import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Disco da TRACK IDJ ONYX, desenhado como na referencia: aro preto, centro
// branco, agulha preta que gira com a musica (33 1/3 rpm) e ponto cinza no
// meio. Dentro: tempo (+0.0%), faixa do pitch (±8), tempo decorrido e
// restante. Arrastar o disco faz scratch; a roda do mouse da o nudge. O jog
// da DDJ-FLX4 move a mesma musica pelo script da controladora.
Item {
    id: root

    required property string group

    readonly property real size: Math.min(width, height)
    readonly property real ring: size * 0.06
    readonly property real duration: durationProxy.value
    readonly property real elapsed: duration * playPositionProxy.value
    readonly property real remaining: Math.max(0, duration - elapsed)
    readonly property real tempoPercent: (rateRatioProxy.value - 1) * 100
    readonly property real angle: trackLoadedProxy.value > 0 ? (elapsed * 33.333 / 60 * 360) % 360 : 0

    function formatTime(seconds) {
        const total = Math.max(0, seconds);
        const minutes = Math.floor(total / 60);
        const rest = total - minutes * 60;
        return minutes.toString().padStart(2, "0") + ":" + rest.toFixed(1).padStart(4, "0");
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

    // Aro preto
    Rectangle {
        anchors.centerIn: parent
        width: root.size
        height: root.size
        radius: width / 2
        color: "#000000"
    }
    // Centro branco
    Rectangle {
        anchors.centerIn: parent
        width: root.size - 2 * root.ring
        height: width
        radius: width / 2
        color: "#ffffff"
    }
    // Agulha: do centro ate o aro, gira com a musica
    Item {
        anchors.centerIn: parent
        width: root.size
        height: root.size
        rotation: root.angle

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: root.ring * 0.5
            width: Math.max(4, Math.round(root.size * 0.06))
            height: root.size / 2 - y
            color: "#000000"
            antialiasing: true
        }
    }
    // Ponto cinza no meio
    Rectangle {
        anchors.centerIn: parent
        width: Math.round(root.size * 0.12)
        height: width
        radius: width / 2
        color: "#b3b3b3"
    }
    // BPM da musica (com o pitch), em cima do disco
    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height / 2 - root.size * 0.33
        spacing: -Math.round(root.size * 0.015)

        Text {
            renderType: Text.NativeRendering
            anchors.horizontalCenter: parent.horizontalCenter
            text: trackLoadedProxy.value > 0 && bpmProxy.value > 0 ? bpmProxy.value.toFixed(1) : "--"
            color: "#0167ab"
            font.family: Theme.fontFamily
            font.pixelSize: Math.max(10, Math.round(root.size * 0.12))
            font.bold: true
        }
        Text {
            renderType: Text.NativeRendering
            anchors.horizontalCenter: parent.horizontalCenter
            text: "BPM"
            color: "#0167ab"
            font.family: Theme.fontFamily
            font.pixelSize: Math.max(7, Math.round(root.size * 0.055))
            font.bold: true
        }
    }
    Text {
        renderType: Text.NativeRendering
        x: parent.width / 2 - root.size * 0.37
        y: parent.height / 2 - root.size * 0.1
        text: (root.tempoPercent >= 0 ? "+" : "") + root.tempoPercent.toFixed(1) + "%"
        color: "#000000"
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(9, Math.round(root.size * 0.088))
    }
    Text {
        renderType: Text.NativeRendering
        x: parent.width / 2 + root.size * 0.2
        y: parent.height / 2 - root.size * 0.1
        text: "±" + Math.round(rateRangeProxy.value * 100)
        color: "#000000"
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(9, Math.round(root.size * 0.088))
    }
    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height / 2 + root.size * 0.07
        spacing: -Math.round(root.size * 0.02)

        Text {
            renderType: Text.NativeRendering
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.formatTime(root.elapsed)
            color: "#000000"
            font.family: Theme.fontFamily
            font.pixelSize: Math.max(10, Math.round(root.size * 0.13))
        }
        Text {
            renderType: Text.NativeRendering
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.formatTime(root.remaining)
            color: "#000000"
            font.family: Theme.fontFamily
            font.pixelSize: Math.max(10, Math.round(root.size * 0.13))
        }
    }

    MouseArea {
        id: platterMouse

        property real lastAngle: 0
        property real lastTime: 0
        property real speed: 0

        anchors.centerIn: parent
        width: root.size
        height: root.size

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
