import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Disco da TRACK IDJ CORE, como no layout aprovado: aro preto com o arco cinza
// do quanto ja tocou (de cima, no sentido do relogio), centro branco e a
// agulha preta que gira com a musica (33 1/3 rpm), com o ponto cinza no
// meio. Sem textos dentro. Arrastar o disco faz scratch; a roda do mouse
// da o nudge. O jog da DDJ-FLX4 move a mesma musica pelo script dela.
Item {
    id: root

    required property string group

    // Bordas lisas: o disco inteiro e desenhado com multiamostragem, os
    // circulos ficam perfeitamente redondos
    layer.enabled: true
    layer.samples: 8
    layer.smooth: true

    readonly property real size: Math.floor(Math.min(width, height) / 2) * 2
    readonly property real ring: size * 0.075
    readonly property real played: trackLoadedProxy.value > 0 ? Math.max(0, Math.min(1, playPositionProxy.value)) : 0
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
        antialiasing: true
        color: "#000000"
    }
    // Arco cinza: o quanto da musica ja tocou
    Canvas {
        id: progressArc

        anchors.centerIn: parent
        width: root.size
        height: root.size
        renderStrategy: Canvas.Immediate
        onWidthChanged: requestPaint()
        Connections {
            target: root
            function onPlayedChanged() {
                progressArc.requestPaint();
            }
        }
        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            if (root.played <= 0) {
                return;
            }
            ctx.lineWidth = root.ring * 0.62;
            ctx.lineCap = "round";
            ctx.strokeStyle = "#ffffff";
            ctx.beginPath();
            ctx.arc(width / 2, height / 2, width / 2 - root.ring / 2, -Math.PI / 2,
                    -Math.PI / 2 + 2 * Math.PI * root.played);
            ctx.stroke();
        }
    }
    // Centro branco (sem musica o disco fica todo preto)
    Rectangle {
        anchors.centerIn: parent
        width: Math.round((root.size - 2 * root.ring) / 2) * 2
        height: width
        radius: width / 2
        antialiasing: true
        color: trackLoadedProxy.value > 0 ? "#ffffff" : "#000000"
    }
    // Agulha: do centro ate o aro, gira com a musica
    Item {
        anchors.centerIn: parent
        width: root.size
        height: root.size
        rotation: root.angle
        // Sem musica, sem agulha
        visible: trackLoadedProxy.value > 0

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: root.ring
            width: Math.max(3, Math.round(root.size * 0.05))
            height: root.size / 2 - y
            color: "#000000"
            antialiasing: true
        }
    }
    // Ponto do meio: cinza com musica, branco com o deck vazio
    Rectangle {
        anchors.centerIn: parent
        width: Math.round(root.size * 0.045) * 2
        height: width
        radius: width / 2
        antialiasing: true
        color: trackLoadedProxy.value > 0 ? "#b3b3b3" : "#ffffff"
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
    // Musica arrastada da biblioteca carrega ao soltar em cima do disco
    Mixxx.PlayerDropArea {
        anchors.centerIn: parent
        width: root.size
        height: root.size
        group: root.group
    }
    Timer {
        id: nudgeReset

        interval: 80
        onTriggered: wheelProxy.value = 0
    }
}
