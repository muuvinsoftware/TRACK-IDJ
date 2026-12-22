import Mixxx 1.0 as Mixxx
import QtQuick
import "../Controls"
import "../Theme"

// Centro da TRACK IDJ CORE, entre os dois decks, medido na imagem aprovada
// (228 x 92 px na escala da imagem). Para cada deck: o disco
// (jog da FLX4), ▾ (CUE de fone da FLX4) e o ejetar. No meio, os trims dos
// dois canais (TRIM da FLX4) com o medidor de cada canal embaixo.
Item {
    id: root

    property real sx: 1
    property real sy: 1
    readonly property real s: Math.min(sx, sy)

    function px(x) {
        return Math.round(x * root.sx);
    }
    function py(y) {
        return Math.round(y * root.sy);
    }

    // Pecas de cada deck: disco, ▾ e ejetar
    Repeater {
        model: [
            {"group": "[Channel1]", "note": 5, "disc": 5, "cue": 72, "eject": 74},
            {"group": "[Channel2]", "note": 144, "disc": 144, "cue": 214, "eject": 214}
        ]

        Item {
            id: deckParts

            required property var modelData

            anchors.fill: parent

            // Disco
            CorePlatter {
                x: root.px(deckParts.modelData.disc)
                y: root.py(7)
                width: Math.min(root.px(82), root.py(82))
                height: width
                group: deckParts.modelData.group
            }
            // ▾ CUE de fone (pfl)
            OnyxKey {
                x: root.px(deckParts.modelData.cue)
                y: root.py(3)
                width: root.px(10)
                height: root.py(8)
                group: deckParts.modelData.group
                key: "pfl"
                toggle: true
                icon: "caret"
                iconScale: 0.8
                baseColor: Theme.button
                textColor: "#8a8a8a"
            }
            // Ejetar
            OnyxKey {
                x: root.px(deckParts.modelData.eject)
                y: root.py(82)
                width: root.px(9)
                height: root.py(9)
                group: deckParts.modelData.group
                key: "eject"
                icon: "eject"
                iconScale: 0.75
                baseColor: Theme.button
                textColor: "#d0d0d0"
            }
        }
    }

    // Trims e medidores dos dois canais
    Repeater {
        model: [
            {"group": "[Channel1]", "x": 89},
            {"group": "[Channel2]", "x": 119}
        ]

        Item {
            id: channel

            required property var modelData

            x: root.px(modelData.x)
            width: root.px(17)
            height: parent.height

            Mixxx.ControlProxy {
                id: pregainProxy

                group: channel.modelData.group
                key: "pregain"
            }
            Mixxx.ControlProxy {
                id: vuLeftProxy

                group: channel.modelData.group
                key: "vu_meter_left"
            }
            Mixxx.ControlProxy {
                id: vuRightProxy

                group: channel.modelData.group
                key: "vu_meter_right"
            }

            // TRIM: arco branco; arraste para cima/baixo, duplo clique volta
            // ao meio
            Canvas {
                id: trimArc

                readonly property real p: Math.max(0, Math.min(1, pregainProxy.parameter))

                x: (parent.width - width) / 2
                y: root.py(4)
                width: Math.min(root.px(16), root.py(16))
                height: width
                onPChanged: requestPaint()
                onWidthChanged: requestPaint()
                renderStrategy: Canvas.Immediate
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.reset();
                    const r = width / 2 - 2;
                    ctx.lineWidth = Math.max(2, width * 0.17);
                    ctx.strokeStyle = "#2e2e2e";
                    ctx.beginPath();
                    ctx.arc(width / 2, height / 2, r, Math.PI * 0.75, Math.PI * 2.25);
                    ctx.stroke();
                    ctx.strokeStyle = "#ffffff";
                    ctx.beginPath();
                    ctx.arc(width / 2, height / 2, r, Math.PI * 0.75, Math.PI * (0.75 + 1.5 * p));
                    ctx.stroke();
                }

                MouseArea {
                    property real startY: 0
                    property real startP: 0

                    anchors.fill: parent
                    cursorShape: Qt.SizeVerCursor
                    onPressed: mouse => {
                        startY = mouse.y;
                        startP = pregainProxy.parameter;
                    }
                    onPositionChanged: mouse => {
                        pregainProxy.parameter = Math.max(0, Math.min(1, startP + (startY - mouse.y) / 150));
                    }
                    onDoubleClicked: pregainProxy.value = 1
                    onWheel: wheel => {
                        pregainProxy.parameter = Math.max(0, Math.min(1, pregainProxy.parameter + wheel.angleDelta.y / 120 * 0.02));
                    }
                }
            }
            // Medidor do canal (esquerdo e direito), em tracos RGB
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                // Logo abaixo do trim e mais alto
                y: root.py(24)
                height: root.py(64)
                spacing: Math.max(1, root.px(1.5))

                Repeater {
                    model: [vuLeftProxy, vuRightProxy]

                    Column {
                        id: meter

                        required property var modelData
                        readonly property int count: 20

                        width: Math.max(3, root.px(4))
                        height: parent.height

                        Repeater {
                            model: meter.count

                            Item {
                                required property int index
                                // De cima (pico) para baixo
                                readonly property real level: (meter.count - index) / meter.count

                                width: meter.width
                                height: meter.height / meter.count

                                Rectangle {
                                    width: parent.width
                                    height: Math.max(1, parent.height - Math.max(1, root.py(0.8)))
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: meter.modelData.value >= parent.level - 0.0001
                                            // RGB: azul embaixo ate vermelho no topo
                                            ? Qt.hsva((1 - parent.level) * 0.66, 0.85, 0.95, 1)
                                            : "#2a2a2a"
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
