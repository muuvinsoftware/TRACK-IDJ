import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// The scrolling waveforms of both decks across the top of the window: deck 1
// above, deck 2 below, with the zoom strip on the left. Left of the play
// position each lane shows the bars to the next hot cue and a counter in the
// deck color (whole bars, the ring fills with the beats of the bar). A track
// dropped on a lane loads on its deck.
Rectangle {
    id: root

    property real sx: 1
    property real sy: 1
    readonly property real s: Math.min(sx, sy)
    readonly property int stripWidth: Math.round(33 * root.sx)
    readonly property int laneX: root.stripWidth + Math.round(7 * root.sx)
    readonly property int laneHeight: Math.floor((height - 6) / 2)

    color: Theme.waveformBackground

    // Traco branco suave que separa a waveform do deck 1 da do deck 2
    Rectangle {
        x: root.laneX
        y: Math.round(3 * root.sy) + root.laneHeight
        z: 5
        width: root.width - root.laneX - Math.round(4 * root.sx)
        height: 1
        color: "#ffffff"
        opacity: 0.35
    }

    Mixxx.ControlProxy {
        id: zoom1Proxy

        group: "[Channel1]"
        key: "waveform_zoom"
    }
    Mixxx.ControlProxy {
        id: zoom2Proxy

        group: "[Channel2]"
        key: "waveform_zoom"
    }

    // Zoom strip: drag the light block (top = far, bottom = near), wheel
    // zooms too. Both decks follow it.
    Rectangle {
        id: zoomStrip

        readonly property real zoom: zoom1Proxy.value > 0 ? zoom1Proxy.value : Mixxx.Config.waveformDefaultZoom
        // waveform_zoom 1 (near) .. 10 (far)
        readonly property real fraction: Math.max(0, Math.min(1, (10 - zoom) / 9))

        function setZoom(value) {
            const zoom = Math.max(1, Math.min(10, value));
            zoom1Proxy.value = zoom;
            zoom2Proxy.value = zoom;
            Mixxx.Config.waveformDefaultZoom = Math.round(zoom);
        }

        x: Math.round(5 * root.sx)
        y: Math.round(6 * root.sy)
        width: root.stripWidth
        height: root.height - Math.round(10 * root.sy)
        color: "#141516"
        border.width: 1
        border.color: Theme.border

        Rectangle {
            x: 4
            width: parent.width - 8
            y: 1
            height: zoomBlock.y - 1
            color: Theme.chrome
        }
        Rectangle {
            id: zoomBlock

            x: 4
            width: parent.width - 8
            height: Math.round(20 * root.sy)
            y: Math.round(zoomStrip.fraction * (zoomStrip.height - height))
            color: "#cfd1d4"
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.SizeVerCursor
            onPositionChanged: function(mouse) {
                if (pressed) {
                    const fraction = Math.max(0, Math.min(1, mouse.y / height));
                    zoomStrip.setZoom(10 - fraction * 9);
                }
            }
            onPressed: mouse => zoomStrip.setZoom(10 - Math.max(0, Math.min(1, mouse.y / height)) * 9)
            onWheel: wheel => zoomStrip.setZoom(zoomStrip.zoom - wheel.angleDelta.y / 120)
        }
    }

    Repeater {
        model: 2

        Item {
            id: lane

            required property int index
            readonly property string group: "[Channel" + (index + 1) + "]"
            readonly property color accent: Theme.deckAccent(index + 1)

            // Bars to the next hot cue, from the file BPM
            readonly property real playSamples: playPositionProxy.value * trackSamplesProxy.value
            readonly property real barsToCue: {
                const _ = hotcues.count;
                let next = -1;
                for (let i = 0; i < hotcues.count; i++) {
                    const item = hotcues.itemAt(i);
                    if (item && item.position > lane.playSamples + 100 && (next < 0 || item.position < next)) {
                        next = item.position;
                    }
                }
                if (next < 0 || sampleRateProxy.value <= 0 || fileBpmProxy.value <= 0) {
                    return -1;
                }
                const seconds = (next - lane.playSamples) / (2 * sampleRateProxy.value);
                return seconds * fileBpmProxy.value / 60 / 4;
            }

            x: root.laneX
            y: Math.round(3 * root.sy) + index * (root.laneHeight + 1)
            width: root.width - root.laneX - Math.round(4 * root.sx)
            height: root.laneHeight

            Mixxx.ControlProxy {
                id: trackSamplesProxy

                group: lane.group
                key: "track_samples"
            }
            Mixxx.ControlProxy {
                id: sampleRateProxy

                group: lane.group
                key: "track_samplerate"
            }
            Mixxx.ControlProxy {
                id: playPositionProxy

                group: lane.group
                key: "playposition"
            }
            Mixxx.ControlProxy {
                id: fileBpmProxy

                group: lane.group
                key: "file_bpm"
            }
            Mixxx.ControlProxy {
                id: beatDistanceProxy

                group: lane.group
                key: "beat_distance"
            }
            Repeater {
                id: hotcues

                model: 8

                Item {
                    required property int index
                    readonly property real position: positionProxy.value

                    Mixxx.ControlProxy {
                        id: positionProxy

                        group: lane.group
                        key: "hotcue_" + (parent.index + 1) + "_position"
                    }
                }
            }

            ProWaveformDisplay {
                anchors.fill: parent
                group: lane.group
            }
            Mixxx.PlayerDropArea {
                anchors.fill: parent
                group: lane.group
            }

            // Counter and "x bars" left of the play position
            Row {
                anchors.right: parent.horizontalCenter
                anchors.rightMargin: Math.round(36 * root.sx)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Math.round(6 * root.sx)
                visible: lane.barsToCue >= 0

                Canvas {
                    id: counter

                    readonly property real fill: beatDistanceProxy.value
                    readonly property color ringColor: lane.accent

                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(22 * root.s)
                    height: width
                    onFillChanged: requestPaint()
                    onRingColorChanged: requestPaint()
                    onPaint: {
                        const ctx = getContext("2d");
                        ctx.reset();
                        const c = width / 2;
                        ctx.lineWidth = width * 0.14;
                        ctx.strokeStyle = "#3a3d42";
                        ctx.beginPath();
                        ctx.arc(c, c, c - ctx.lineWidth / 2, 0, Math.PI * 2);
                        ctx.stroke();
                        ctx.strokeStyle = ringColor;
                        ctx.beginPath();
                        ctx.arc(c, c, c - ctx.lineWidth / 2, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * fill);
                        ctx.stroke();
                    }

                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width * 0.72
                        height: width
                        radius: width / 2
                        color: "black"
                    }
                    Text {
                        renderType: Text.NativeRendering
                        anchors.centerIn: parent
                        text: Math.floor(Math.max(0, lane.barsToCue))
                        color: "white"
                        font.family: Theme.fontFamily
                        font.bold: true
                        font.pixelSize: Math.round(10 * root.s)
                    }
                }
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: barsText.implicitWidth + 6
                    height: barsText.implicitHeight
                    color: "#8c000000"

                    Text {
                        renderType: Text.NativeRendering
                        id: barsText

                        anchors.centerIn: parent
                        text: lane.barsToCue.toFixed(1) + " " + qsTr("bars")
                        color: "white"
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(12 * root.s)
                    }
                }
            }
        }
    }
}
