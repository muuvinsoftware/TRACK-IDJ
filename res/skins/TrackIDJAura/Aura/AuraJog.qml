import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Window
import "../Theme"

// Disco da Aura: escala de 120 marcas em volta, um sulco escuro, o progresso
// da faixa em um arco fino na cor do deck, os hot cues como pontos coloridos
// na borda (na posicao deles na faixa) e uma agulha que gira a 33 1/3 rpm
// com a musica. No centro: o BPM, o pitch em %, a faixa do pitch e o keylock.
// Um so Canvas em pixels fisicos (nitido com a escala do Windows) desenha a
// parte parada; a agulha e os textos sao itens por cima, entao o Canvas so e
// redesenhado quando o progresso anda ou um hot cue muda. Arrastar = scratch,
// roda do mouse = ajuste fino; a FLX4 gira o mesmo controle.
Item {
    id: root

    required property string group
    property color accent: Theme.accent

    readonly property real size: Math.min(width, height)
    readonly property real elapsed: durationProxy.value * playPositionProxy.value
    readonly property real markAngle: (elapsed * 33.333 / 60 * 360) % 360
    readonly property real tempoPercent: (rateRatioProxy.value - 1) * 100
    readonly property bool loaded: trackSamplesProxy.value > 0
    // Progresso em passos de 1/500: o Canvas nao redesenha a cada quadro
    readonly property real progress: Math.round(playPositionProxy.value * 500) / 500
    property var cueDots: []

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
        id: bpmProxy

        group: root.group
        key: "bpm"
    }
    Mixxx.ControlProxy {
        id: rateRangeProxy

        group: root.group
        key: "rateRange"
    }
    Mixxx.ControlProxy {
        id: keylockProxy

        group: root.group
        key: "keylock"
    }
    Mixxx.ControlProxy {
        id: trackSamplesProxy

        group: root.group
        key: "track_samples"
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

    // Hot cues 1 a 8 (os 8 pads da FLX4)
    Repeater {
        id: hotcues

        model: 8

        Item {
            required property int index
            readonly property real status: statusProxy.value
            readonly property real position: positionProxy.value
            readonly property real color: colorProxy.value

            visible: false
            onStatusChanged: root.updateCues()
            onPositionChanged: root.updateCues()
            onColorChanged: root.updateCues()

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

    function updateCues() {
        const samples = trackSamplesProxy.value;
        const dots = [];
        if (samples > 0) {
            for (let i = 0; i < hotcues.count; i++) {
                const cue = hotcues.itemAt(i);
                if (!cue || cue.status <= 0 || cue.position < 0) {
                    continue;
                }
                dots.push({
                    at: Math.min(1, cue.position / samples),
                    color: cue.color >= 0 ? "#" + Math.round(cue.color).toString(16).padStart(6, "0")
                            : root.accent.toString()
                });
            }
        }
        const text = JSON.stringify(dots);
        if (text !== JSON.stringify(root.cueDots)) {
            root.cueDots = dots;
        }
    }
    onLoadedChanged: updateCues()

    Item {
        id: disc

        anchors.centerIn: parent
        width: root.size
        height: root.size

        Canvas {
            id: canvas

            readonly property real pixelRatio: Math.min(2, Math.max(1, Screen.devicePixelRatio))
            property real shown: root.progress
            property var dots: root.cueDots
            property color accent: root.accent

            width: Math.max(1, Math.round(parent.width * pixelRatio))
            height: width
            scale: parent.width / Math.max(1, width)
            transformOrigin: Item.TopLeft
            smooth: true
            onShownChanged: requestPaint()
            onDotsChanged: requestPaint()
            onAccentChanged: requestPaint()
            onWidthChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d");
                ctx.reset();
                const c = width / 2;
                const top = -Math.PI / 2;
                const unit = width / 160;
                // Anel de cima: cada parte da faixa, de um hot cue ao
                // seguinte, na cor dele, transparente (as marcas por cima)
                const sorted = dots.slice().sort((a, b) => a.at - b.at);
                ctx.lineWidth = 10 * unit;
                ctx.lineCap = "butt";
                for (let i = 0; i < sorted.length; i++) {
                    const from = sorted[i].at;
                    const to = i + 1 < sorted.length ? sorted[i + 1].at : 1;
                    if (to <= from) {
                        continue;
                    }
                    const hex = sorted[i].color.replace("#", "").slice(-6);
                    ctx.strokeStyle = "rgba(" + parseInt(hex.slice(0, 2), 16) + "," + parseInt(hex.slice(2, 4), 16)
                            + "," + parseInt(hex.slice(4, 6), 16) + ",0.3)";
                    ctx.beginPath();
                    ctx.arc(c, c, 72 * unit, top + Math.PI * 2 * from, top + Math.PI * 2 * to);
                    ctx.stroke();
                }
                // Escala: 120 marcas, uma maior a cada 10
                for (let i = 0; i < 120; i++) {
                    const a = i * Math.PI * 2 / 120;
                    const major = i % 10 === 0;
                    const r1 = (major ? 68 : 72.5) * unit;
                    const r2 = 77 * unit;
                    ctx.strokeStyle = major ? "#3a3a3a" : "#1e1e1e";
                    ctx.lineWidth = Math.max(1, unit * 0.8);
                    ctx.beginPath();
                    ctx.moveTo(c + r1 * Math.sin(a), c - r1 * Math.cos(a));
                    ctx.lineTo(c + r2 * Math.sin(a), c - r2 * Math.cos(a));
                    ctx.stroke();
                }
                // Prato e sulco
                ctx.fillStyle = "#030303";
                ctx.beginPath();
                ctx.arc(c, c, 64 * unit, 0, Math.PI * 2);
                ctx.fill();
                ctx.strokeStyle = "#1a1a1a";
                ctx.lineWidth = Math.max(1, unit);
                ctx.stroke();
                ctx.strokeStyle = "#0d0d0d";
                ctx.lineWidth = 8 * unit;
                ctx.beginPath();
                ctx.arc(c, c, 57 * unit, 0, Math.PI * 2);
                ctx.stroke();
                // Progresso da faixa, arco fino na cor do deck
                if (shown > 0) {
                    ctx.strokeStyle = Qt.rgba(accent.r, accent.g, accent.b, 0.55);
                    ctx.lineWidth = 2 * unit;
                    ctx.lineCap = "round";
                    ctx.beginPath();
                    ctx.arc(c, c, 61 * unit, top, top + Math.PI * 2 * shown);
                    ctx.stroke();
                }
                // Hot cues na borda
                for (let i = 0; i < dots.length; i++) {
                    const a = dots[i].at * Math.PI * 2;
                    ctx.fillStyle = dots[i].color;
                    ctx.beginPath();
                    ctx.arc(c + 64 * unit * Math.sin(a), c - 64 * unit * Math.cos(a), 2.8 * unit, 0, Math.PI * 2);
                    ctx.fill();
                }
                // Centro
                ctx.fillStyle = "#000000";
                ctx.beginPath();
                ctx.arc(c, c, 44 * unit, 0, Math.PI * 2);
                ctx.fill();
                ctx.strokeStyle = "#151515";
                ctx.lineWidth = Math.max(1, unit);
                ctx.stroke();
            }
        }

        // Agulha: gira com a posicao da faixa (segue scratch e saltos)
        Item {
            anchors.fill: parent
            rotation: root.markAngle
            visible: root.loaded

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: parent.height * (16 / 160)
                width: Math.max(2, Math.round(root.size * 0.016))
                height: parent.height * (16 / 160)
                radius: width / 2
                antialiasing: true
                color: root.accent
            }
        }

        Column {
            anchors.centerIn: parent
            spacing: Math.round(root.size * 0.01)

            // BPM da musica (com o pitch aplicado)
            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("BPM")
                color: "#6e6e6e"
                font.family: Theme.fontFamily
                font.pixelSize: Math.max(8, Math.round(root.size * 0.058))
                font.letterSpacing: 1
            }
            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.loaded && bpmProxy.value > 0 ? bpmProxy.value.toFixed(1) : "--.-"
                color: "#eaeaea"
                font.family: Theme.fontFamily
                font.pixelSize: Math.max(12, Math.round(root.size * 0.13))
                font.weight: Font.DemiBold
            }
            // Pitch atual e a faixa (range) do pitch
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Math.round(root.size * 0.03)

                Text {
                    renderType: Text.NativeRendering
                    text: root.loaded ? (root.tempoPercent >= 0.005 ? "+" : "") + root.tempoPercent.toFixed(1) + "%" : "--"
                    color: root.loaded && Math.abs(root.tempoPercent) >= 0.005 ? root.accent : "#8a8a8a"
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.max(8, Math.round(root.size * 0.058))
                }
                Text {
                    renderType: Text.NativeRendering
                    text: "±" + Math.round(rateRangeProxy.value * 100) + "%"
                    color: "#8a8a8a"
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.max(8, Math.round(root.size * 0.058))
                }
            }
            Text {
                renderType: Text.NativeRendering
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("KEYLOCK")
                // Some sem mexer nas linhas de cima
                opacity: keylockProxy.value > 0 ? 1 : 0
                color: root.accent
                font.family: Theme.fontFamily
                font.pixelSize: Math.max(8, Math.round(root.size * 0.05))
                font.letterSpacing: 0.6
            }
        }

        MouseArea {
            id: platterMouse

            property real lastAngle: 0
            property real lastTime: 0
            // Velocidade suavizada: os eventos do mouse chegam a cada poucos
            // milissegundos e o scratch tremeria sem isso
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
    }

    // Segurar o disco parado para a musica, como um disco de verdade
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
