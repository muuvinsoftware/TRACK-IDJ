import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Waveforms da TRACK IDJ CORE na largura toda da janela, no modelo que o
// usuario mandou: deck 1 em cima e deck 2 embaixo, separados por uma linha
// escura no meio do campo. Em cada deck: fundo grafite e a linha de
// tempo vermelha com o
// marcador vermelho em cima e os triangulos verde e amarelo embaixo. A
// visao geral de cada musica fica no cabecalho do deck. Uma faixa solta
// numa waveform carrega no deck dela.
Rectangle {
    id: root

    property real sy: 1
    readonly property int dividerHeight: Math.max(2, Math.round(2 * root.sy))
    readonly property int waveHeight: Math.floor((height - dividerHeight) / 2)
    readonly property int stripWidth: Math.max(18, Math.round(22 * root.sy))
    // O numero do deck na ponta esquerda, da largura do zoom: a linha de
    // tempo fica no meio da tela
    readonly property real playX: stripWidth + Math.round((width - 2 * stripWidth) * Mixxx.Config.waveformPlayMarkerPosition)

    color: "#0b0b0b"

    Repeater {
        model: 2

        Item {
            id: lane

            required property int index
            readonly property string group: "[Channel" + (index + 1) + "]"

            y: index === 0 ? 0 : root.waveHeight + root.dividerHeight
            width: root.width
            height: index === 0 ? root.waveHeight : root.height - y

            Rectangle {
                width: root.stripWidth
                height: lane.height
                color: "#151515"

                Text {
                    anchors.centerIn: parent
                    renderType: Text.NativeRendering
                    text: lane.index + 1
                    color: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(9 * root.sy)
                    font.bold: true
                }
            }
            ProWaveformDisplay {
                x: root.stripWidth
                width: lane.width - 2 * root.stripWidth
                height: lane.height
                group: lane.group
            }

            // Linha de tempo: clara e lisa no 3 Band, como no modelo; vermelha
            // com os marcadores nos outros desenhos
            Rectangle {
                x: root.playX - width / 2
                width: Math.max(1, Math.round(1.2 * root.sy))
                height: lane.height
                color: Theme.waveformPreset.playhead !== undefined ? Theme.waveformPreset.playhead : "#e53030"
            }
            // Marcador vermelho em cima
            Canvas {
                id: topPin

                visible: !Theme.waveformLayered

                x: root.playX - width / 2
                y: 0
                width: Math.max(8, Math.round(9 * root.sy))
                height: Math.round(width * 1.1)
                onWidthChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.reset();
                    const w = width;
                    const h = height;
                    ctx.fillStyle = "#e53030";
                    ctx.beginPath();
                    ctx.moveTo(0, 0);
                    ctx.lineTo(w, 0);
                    ctx.lineTo(w, h * 0.45);
                    ctx.lineTo(w / 2, h);
                    ctx.lineTo(0, h * 0.45);
                    ctx.closePath();
                    ctx.fill();
                }
            }
            // Triangulos verde e amarelo embaixo
            Canvas {
                visible: !Theme.waveformLayered
                x: root.playX - width / 2
                y: lane.height - height
                width: Math.max(10, Math.round(14 * root.sy))
                height: Math.round(width * 0.8)
                onWidthChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.reset();
                    const w = width;
                    const h = height;
                    ctx.fillStyle = "#7cc63a";
                    ctx.beginPath();
                    ctx.moveTo(0, h);
                    ctx.lineTo(w / 2, 0);
                    ctx.lineTo(w / 2, h);
                    ctx.closePath();
                    ctx.fill();
                    ctx.fillStyle = "#c9d54a";
                    ctx.beginPath();
                    ctx.moveTo(w / 2, h);
                    ctx.lineTo(w / 2, 0);
                    ctx.lineTo(w, h);
                    ctx.closePath();
                    ctx.fill();
                }
            }

            Mixxx.PlayerDropArea {
                width: lane.width
                height: lane.height
                group: lane.group
            }

            // Coluna de zoom/velocidade, fora do sinal, na borda direita:
            // lupa + em cima, regua de 10 niveis no meio (clique escolhe a
            // velocidade: mais alto = mais perto e mais rapido), lupa - embaixo
            Mixxx.ControlProxy {
                id: laneZoom

                group: Mixxx.Config.waveformZoomSynchronization ? "[Channel1]" : lane.group
                key: "waveform_zoom"
            }
            Rectangle {
                id: zoomStrip

                // Nivel 1 (longe, lento) a 10 (perto, rapido)
                readonly property int level: Math.max(1, Math.min(10, 11 - Math.round(laneZoom.value)))
                function setLevel(v) {
                    laneZoom.value = 11 - Math.max(1, Math.min(10, v));
                }

                x: lane.width - width
                width: root.stripWidth
                height: lane.height
                color: "#0e0e0e"

                Rectangle {
                    width: 1
                    height: parent.height
                    color: "#151515"
                }

                Repeater {
                    model: [1, -1]

                    Item {
                        id: lens

                        required property int modelData
                        readonly property int box: Math.min(zoomStrip.width - 6, Math.round(lane.height * 0.2))

                        x: Math.round((zoomStrip.width - box) / 2) + 1
                        y: modelData > 0 ? Math.round(lane.height * 0.06) : lane.height - box - Math.round(lane.height * 0.06)
                        width: box
                        height: box

                        Canvas {
                            id: lensIcon

                            anchors.fill: parent
                            onWidthChanged: requestPaint()
                            onPaint: {
                                const ctx = getContext("2d");
                                ctx.reset();
                                const c = lensMouse.pressed ? "#ffffff" : lensMouse.containsMouse ? "#e0e0e0" : "#8c8c8c";
                                const r = width * 0.3;
                                const cx = width * 0.42;
                                const cy = height * 0.42;
                                ctx.strokeStyle = c;
                                ctx.lineWidth = Math.max(1.2, width * 0.09);
                                ctx.lineCap = "round";
                                ctx.beginPath();
                                ctx.arc(cx, cy, r, 0, 2 * Math.PI);
                                ctx.stroke();
                                ctx.beginPath();
                                ctx.moveTo(cx + r * 0.72, cy + r * 0.72);
                                ctx.lineTo(width * 0.9, height * 0.9);
                                ctx.stroke();
                                ctx.lineWidth = Math.max(1, width * 0.07);
                                ctx.beginPath();
                                ctx.moveTo(cx - r * 0.5, cy);
                                ctx.lineTo(cx + r * 0.5, cy);
                                if (lens.modelData > 0) {
                                    ctx.moveTo(cx, cy - r * 0.5);
                                    ctx.lineTo(cx, cy + r * 0.5);
                                }
                                ctx.stroke();
                            }
                        }
                        MouseArea {
                            id: lensMouse

                            anchors.fill: parent
                            anchors.margins: -2
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onContainsMouseChanged: lensIcon.requestPaint()
                            onPressedChanged: lensIcon.requestPaint()
                            onClicked: zoomStrip.setLevel(zoomStrip.level + lens.modelData)
                        }
                    }
                }

                // Regua de niveis: 10 tracos finos, acesos ate o nivel atual
                Column {
                    id: levelRuler

                    readonly property int topGap: Math.round(lane.height * 0.06) + Math.round(lane.height * 0.2) + Math.round(lane.height * 0.06)
                    readonly property real step: (lane.height - 2 * topGap) / 10

                    x: 1
                    y: topGap
                    width: zoomStrip.width - 1

                    Repeater {
                        model: 10

                        Item {
                            required property int index
                            readonly property int lv: 10 - index

                            width: levelRuler.width
                            height: levelRuler.step

                            Rectangle {
                                anchors.centerIn: parent
                                width: Math.round(parent.width * (parent.lv === zoomStrip.level ? 0.62 : 0.42))
                                height: Math.max(1, Math.round(parent.height * 0.34))
                                radius: height / 2
                                antialiasing: true
                                color: parent.lv === zoomStrip.level ? "#ffffff"
                                     : parent.lv < zoomStrip.level ? "#6a6a6a" : "#2c2c2c"
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: zoomStrip.setLevel(parent.lv)
                            }
                        }
                    }
                }
                // A roda do mouse na coluna tambem muda o nivel
                WheelHandler {
                    onWheel: function(event) {
                        zoomStrip.setLevel(zoomStrip.level + (event.angleDelta.y > 0 ? 1 : -1));
                    }
                }
            }
        }
    }

    // As setas da linha de tempo, nas duas pontas
    Repeater {
        model: 2

        Canvas {
            required property int index

            visible: Theme.waveformLayered
            x: root.playX - width / 2
            y: index === 0 ? 0 : root.height - height
            width: Math.max(10, Math.round(6.5 * root.sy))
            height: Math.round(width / 2)
            onWidthChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d");
                ctx.reset();
                ctx.fillStyle = "#ffffff";
                ctx.beginPath();
                ctx.moveTo(0, index === 0 ? 0 : height);
                ctx.lineTo(width, index === 0 ? 0 : height);
                ctx.lineTo(width / 2, index === 0 ? height : 0);
                ctx.closePath();
                ctx.fill();
            }
        }
    }
}
