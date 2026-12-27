pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Mixxx 1.0 as Mixxx
import "../Theme"
import "../../../qml/Mixxx/Controls" as MixxxControls

// Track overview in Traktor colors. Based on the LateNight QML overview row
// without its deck settings panel.
Item {
    id: root

    required property string group
    // Exactly one pixel of the screen for the border lines: with Windows
    // scaling (125%, 150%) a line of 1 would cover one or two pixels
    // depending on where it falls, so deck A and B would differ
    readonly property real hairline: 1 / Math.max(1, Screen.devicePixelRatio)
    readonly property bool useSecondaryDeckColors: root.group === "[Channel3]" || root.group === "[Channel4]"
    readonly property color overviewBackgroundColor: Theme.waveformBackground
    readonly property color waveformSignalColor: "#8a8a8a"
    readonly property bool passthroughEnabled: passthroughControl.value > 0
    readonly property bool trackLoaded: trackLoadedProxy.value > 0
    readonly property int waveformOverviewType: Mixxx.Config.waveformOverviewType
    readonly property bool useFilteredOverview: waveformOverviewType === 0
    readonly property bool useHsvOverview: waveformOverviewType === 1

    Mixxx.ControlProxy {
        id: passthroughControl
        group: root.group
        key: "passthrough"
    }

    Mixxx.ControlProxy {
        id: trackLoadedProxy
        group: root.group
        key: "track_loaded"
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        // FLX-S: nothing of the overview draws outside it, over the header
        // texts, and only the hot cue numbers are written on it
        clip: true

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: root.overviewBackgroundColor

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: root.hairline
                color: WaveformTheme.overviewBorderTopColor
            }

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: root.hairline
                color: WaveformTheme.overviewBorderLeftColor
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: root.hairline
                color: WaveformTheme.overviewBorderBottomColor
            }

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: root.hairline
                color: WaveformTheme.overviewBorderRightColor
            }

            MixxxControls.WaveformOverview {
                id: waveformOverview

                anchors.fill: parent
                anchors.margins: 1
                group: root.group
                // From each hot cue to the next one the waveform takes the cue color
                cueColoredSections: Theme.waveformCueSections
                colorLow: Theme.waveformLow
                colorMid: Theme.waveformMid
                colorHigh: Theme.waveformHigh
                interactive: !root.passthroughEnabled
                layered: Theme.waveformLayered
                look: Theme.waveformLook
                // Loud parts up to the edges, sharp on the pixels
                fillHeight: true
                renderer: root.useFilteredOverview || Theme.waveformLayered
                        ? Mixxx.WaveformOverview.Renderer.Filtered
                        : root.useHsvOverview
                        ? Mixxx.WaveformOverview.Renderer.HSV
                        : Mixxx.WaveformOverview.Renderer.RGB
                analyzerStatusColor: root.waveformSignalColor
                // No "Ready to play, analyzing..." text when a track loads
                showAnalyzerStatus: false
                // Only the hot cue numbers on the overview, no "C"
                cueMarkerText: ""
            }

            // How sure the beat grid is, bar by bar, along the bottom edge:
            // green where the kicks sit on the grid lines, amber where only
            // some do and orange where the grid is estimated (breaks,
            // ambiences: no kicks to measure). Measured by the analysis,
            // the grid itself is not changed.
            Item {
                id: gridConfidence

                property var bars: []
                property string loadedKey: ""

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 1
                height: Math.max(3, Math.round(parent.height * 0.12))
                // Over the waveform and the cue sections
                z: 5
                visible: root.trackLoaded && bars.length > 0

                function reload() {
                    // The track is read each time: the player gives no signal
                    // a binding could follow when another track loads
                    const player = Mixxx.PlayerManager.getPlayer(root.group);
                    const track = root.trackLoaded && player ? player.currentTrack : null;
                    const text = track ? track.gridConfidence() : "";
                    if (text === loadedKey) {
                        return;
                    }
                    loadedKey = text;
                    const list = [];
                    const lines = text.split(/\r?\n/);
                    for (let i = 0; i < lines.length; i++) {
                        const parts = lines[i].trim().split(" ");
                        if (parts.length === 2) {
                            list.push({start: Number(parts[0]), level: Number(parts[1])});
                        }
                    }
                    // Next bars of the same level are one block
                    const blocks = [];
                    for (let i = 0; i < list.length; i++) {
                        const end = i + 1 < list.length ? list[i + 1].start : 1;
                        const kind = list[i].level >= 3 ? 2 : (list[i].level >= 1 ? 1 : 0);
                        if (blocks.length > 0 && blocks[blocks.length - 1].kind === kind) {
                            blocks[blocks.length - 1].end = end;
                        } else {
                            blocks.push({start: list[i].start, end: end, kind: kind});
                        }
                    }
                    bars = blocks;
                }

                Repeater {
                    model: gridConfidence.bars

                    Rectangle {
                        required property var modelData

                        x: Math.floor(modelData.start * gridConfidence.width)
                        width: Math.max(1, Math.ceil(modelData.end * gridConfidence.width) - x)
                        height: gridConfidence.height
                        // Green: kicks on the lines; amber: some; orange:
                        // estimated (no kicks to measure)
                        color: modelData.kind === 2 ? "#2ecc71" : (modelData.kind === 1 ? "#f5c518" : "#ff8c1a")
                        opacity: 0.95
                    }
                }

                // The analysis writes the measure a moment after the track
                // loads: read again until it is there
                Timer {
                    interval: 2000
                    repeat: true
                    running: root.trackLoaded
                    triggeredOnStart: true
                    onTriggered: gridConfidence.reload()
                }
            }

            // Darkens the part of the track that has already played
            Rectangle {
                anchors.left: parent.left
                anchors.leftMargin: 1
                anchors.top: parent.top
                anchors.topMargin: 1
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 1
                width: Math.max(0, (parent.width - 2) * Math.min(1, playPositionProxy.value))
                visible: root.trackLoaded && playPositionProxy.value > 0
                color: Theme.playedOverlay

                Mixxx.ControlProxy {
                    id: playPositionProxy

                    group: root.group
                    key: "playposition"
                }
            }

            // End of track warning: in the last 60 seconds of a playing track
            // the whole bar pulses gently in red
            Rectangle {
                id: endWarning

                readonly property real remaining: durationProxy.value * (1 - playPositionProxy.value)
                readonly property bool active: root.trackLoaded && playProxy.value > 0 &&
                        durationProxy.value > 0 && remaining > 0 && remaining <= 60

                anchors.fill: parent
                anchors.margins: 1
                color: Theme.warning
                opacity: 0
                visible: active

                SequentialAnimation on opacity {
                    running: endWarning.active
                    loops: Animation.Infinite
                    onStopped: endWarning.opacity = 0

                    NumberAnimation {
                        to: 0.55
                        duration: 600
                        easing.type: Easing.InOutSine
                    }
                    NumberAnimation {
                        to: 0
                        duration: 600
                        easing.type: Easing.InOutSine
                    }
                }

                Mixxx.ControlProxy {
                    id: durationProxy

                    group: root.group
                    key: "duration"
                }
                Mixxx.ControlProxy {
                    id: playProxy

                    group: root.group
                    key: "play"
                }
            }

            Item {
                id: overviewOverlay

                anchors.fill: parent
                anchors.margins: 1

                Mixxx.ControlProxy {
                    id: trackSamplesProxy
                    group: root.group
                    key: "track_samples"
                }

                Mixxx.ControlProxy {
                    id: cuePointProxy
                    group: root.group
                    key: "cue_point"
                }

                Mixxx.ControlProxy {
                    id: loopStartProxy
                    group: root.group
                    key: "loop_start_position"
                }

                Mixxx.ControlProxy {
                    id: loopEndProxy
                    group: root.group
                    key: "loop_end_position"
                }

                Mixxx.ControlProxy {
                    id: loopEnabledProxy
                    group: root.group
                    key: "loop_enabled"
                }

                Mixxx.ControlProxy {
                    id: introStartProxy
                    group: root.group
                    key: "intro_start_position"
                }

                Mixxx.ControlProxy {
                    id: introEndProxy
                    group: root.group
                    key: "intro_end_position"
                }

                Mixxx.ControlProxy {
                    id: outroStartProxy
                    group: root.group
                    key: "outro_start_position"
                }

                Mixxx.ControlProxy {
                    id: outroEndProxy
                    group: root.group
                    key: "outro_end_position"
                }

                Mixxx.ControlProxy {
                    id: showIntroOutroCuesProxy
                    group: "[Skin]"
                    key: "show_intro_outro_cues"
                }

                readonly property color cueColor: WaveformTheme.waveformCueColor
                readonly property color loopColor: WaveformTheme.waveformLoopColor
                readonly property color introOutroColor: WaveformTheme.waveformIntroOutroColor
                // Barra e marcas de intro sempre brancas, em qualquer deck
                readonly property color introColor: "#ffffff"

                function mapX(pos) {
                    if (trackSamplesProxy.value <= 0 || pos < 0) {
                        return -9999;
                    }
                    return (overviewOverlay.width * pos) / trackSamplesProxy.value;
                }

                Repeater {
                    model: 8

                    delegate: Item {
                        id: hotcueMarker

                        required property int index
                        readonly property int hotcueNumber: index + 1
                        readonly property real markerX: overviewOverlay.mapX(positionProxy.value)
                        readonly property color markerColor: colorProxy.value >= 0
                                ? "#" + Math.round(colorProxy.value).toString(16).padStart(6, "0")
                                : overviewOverlay.cueColor

                        anchors.fill: parent
                        visible: statusProxy.value > 0 && positionProxy.value >= 0
                        z: 1

                        // Line in the pad color, without outline
                        Rectangle {
                            x: Math.max(1, Math.min(parent.width - width - 1, hotcueMarker.markerX - 1))
                            y: 0
                            width: 3
                            height: parent.height
                            color: hotcueMarker.markerColor
                        }

                        // Number of the cue on a tag in the pad color
                        Rectangle {
                            x: Math.max(0, Math.min(parent.width - width, hotcueMarker.markerX + 1))
                            y: 1
                            width: Math.max(13, cueNumber.implicitWidth + 6)
                            height: Math.min(15, Math.max(11, parent.height * 0.42))
                            radius: 2
                            color: hotcueMarker.markerColor
                            border.color: "#a0000000"

                            Text {
                                renderType: Text.NativeRendering
                                id: cueNumber

                                anchors.centerIn: parent
                                text: hotcueMarker.hotcueNumber
                                color: WaveformTheme.overviewHotcueTextColor(hotcueMarker.markerColor)
                                font.family: "Open Sans"
                                font.pixelSize: Math.round(parent.height * 0.8)
                                font.bold: true
                            }
                        }

                        Mixxx.ControlProxy {
                            id: statusProxy

                            group: root.group
                            key: "hotcue_" + hotcueMarker.hotcueNumber + "_status"
                        }

                        Mixxx.ControlProxy {
                            id: positionProxy

                            group: root.group
                            key: "hotcue_" + hotcueMarker.hotcueNumber + "_position"
                        }

                        Mixxx.ControlProxy {
                            id: colorProxy

                            group: root.group
                            key: "hotcue_" + hotcueMarker.hotcueNumber + "_color"
                        }
                    }
                }

                // --- Loop Range and Marks ---
                readonly property real loopStartX: mapX(loopStartProxy.value)
                readonly property real loopEndX: mapX(loopEndProxy.value)
                readonly property bool loopValid: loopStartProxy.value >= 0 && loopEndProxy.value >= 0 && loopEnabledProxy.value > 0

                Rectangle {
                    x: Math.min(overviewOverlay.loopStartX, overviewOverlay.loopEndX)
                    y: 0
                    width: Math.max(1, Math.abs(overviewOverlay.loopEndX - overviewOverlay.loopStartX))
                    height: parent.height
                    color: overviewOverlay.loopColor
                    opacity: 0.7
                    visible: overviewOverlay.loopValid
                }

                Rectangle {
                    x: overviewOverlay.loopStartX
                    y: 0
                    width: 1
                    height: parent.height
                    color: overviewOverlay.loopColor
                    visible: loopStartProxy.value >= 0
                }

                Text {
                    renderType: Text.NativeRendering
                    anchors.left: parent.left
                    anchors.leftMargin: overviewOverlay.loopStartX + 2
                    anchors.top: parent.top
                    anchors.topMargin: 2
                    text: "↻"
                    color: WaveformTheme.overviewMarkerTextColor
                    font.family: "Open Sans"
                    font.pixelSize: 10
                    font.bold: true
                    visible: false
                }

                Rectangle {
                    x: overviewOverlay.loopEndX
                    y: 0
                    width: 1
                    height: parent.height
                    color: overviewOverlay.loopColor
                    visible: loopEndProxy.value >= 0
                }

                // --- Cue Mark ---
                readonly property real cueX: mapX(cuePointProxy.value)

                Rectangle {
                    x: overviewOverlay.cueX
                    y: 0
                    width: 1
                    height: parent.height
                    color: overviewOverlay.cueColor
                    visible: cuePointProxy.value >= 0
                }

                Text {
                    renderType: Text.NativeRendering
                    anchors.right: parent.left
                    anchors.rightMargin: -overviewOverlay.cueX + 2
                    anchors.top: parent.top
                    anchors.topMargin: 2
                    text: "C"
                    color: WaveformTheme.overviewMarkerTextColor
                    font.family: "Open Sans"
                    font.pixelSize: 10
                    font.bold: true
                    visible: false
                }

                // --- Intro Range and Marks ---
                readonly property real introStartX: mapX(introStartProxy.value)
                readonly property real introEndX: mapX(introEndProxy.value)
                readonly property bool introValid: introStartProxy.value >= 0 && introEndProxy.value >= 0 && showIntroOutroCuesProxy.value > 0

                Rectangle {
                    x: Math.min(overviewOverlay.introStartX, overviewOverlay.introEndX)
                    y: 0
                    width: Math.max(1, Math.abs(overviewOverlay.introEndX - overviewOverlay.introStartX))
                    height: parent.height
                    color: overviewOverlay.introColor
                    opacity: 0.6
                    visible: overviewOverlay.introValid
                }

                Rectangle {
                    x: overviewOverlay.introStartX
                    y: 0
                    width: 1
                    height: parent.height
                    color: overviewOverlay.introColor
                    visible: introStartProxy.value >= 0 && showIntroOutroCuesProxy.value > 0
                }

                Rectangle {
                    x: overviewOverlay.introEndX
                    y: 0
                    width: 1
                    height: parent.height
                    color: overviewOverlay.introColor
                    visible: introEndProxy.value >= 0 && showIntroOutroCuesProxy.value > 0
                }

                Text {
                    renderType: Text.NativeRendering
                    anchors.left: parent.left
                    anchors.leftMargin: overviewOverlay.introEndX + 2
                    anchors.top: parent.top
                    anchors.topMargin: 2
                    text: "◢"
                    color: WaveformTheme.overviewMarkerTextColor
                    font.family: "Open Sans"
                    font.pixelSize: 10
                    font.bold: true
                    visible: false
                }

                // --- Outro Range and Marks ---
                readonly property real outroStartX: mapX(outroStartProxy.value)
                readonly property real outroEndX: mapX(outroEndProxy.value)
                readonly property bool outroValid: outroStartProxy.value >= 0 && outroEndProxy.value >= 0 && showIntroOutroCuesProxy.value > 0

                Rectangle {
                    x: Math.min(overviewOverlay.outroStartX, overviewOverlay.outroEndX)
                    y: 0
                    width: Math.max(1, Math.abs(overviewOverlay.outroEndX - overviewOverlay.outroStartX))
                    height: parent.height
                    color: overviewOverlay.introOutroColor
                    opacity: 0.6
                    visible: overviewOverlay.outroValid
                }

                Rectangle {
                    x: overviewOverlay.outroStartX
                    y: 0
                    width: 1
                    height: parent.height
                    color: overviewOverlay.introOutroColor
                    visible: outroStartProxy.value >= 0 && showIntroOutroCuesProxy.value > 0
                }

                Rectangle {
                    x: overviewOverlay.outroEndX
                    y: 0
                    width: 1
                    height: parent.height
                    color: overviewOverlay.introOutroColor
                    visible: outroEndProxy.value >= 0 && showIntroOutroCuesProxy.value > 0
                }

                Text {
                    renderType: Text.NativeRendering
                    anchors.right: parent.left
                    anchors.rightMargin: -overviewOverlay.outroStartX + 2
                    anchors.top: parent.top
                    anchors.topMargin: 2
                    text: "◣"
                    color: WaveformTheme.overviewMarkerTextColor
                    font.family: "Open Sans"
                    font.pixelSize: 10
                    font.bold: true
                    visible: false
                }
            }

            Item {
                id: passthroughOverlay

                anchors.fill: parent
                anchors.margins: 1
                enabled: false
                visible: root.passthroughEnabled
                z: 2

                Rectangle {
                    anchors.fill: parent
                    color: WaveformTheme.passthroughOverlayColor
                    visible: root.trackLoaded
                }

                Text {
                    renderType: Text.NativeRendering
                    anchors.left: parent.left
                    anchors.leftMargin: parent.height <= 24 ? 11 : 13
                    anchors.right: parent.right
                    anchors.rightMargin: 2
                    anchors.verticalCenter: parent.verticalCenter
                    color: WaveformTheme.passthroughLabelColor
                    elide: Text.ElideRight
                    font.bold: true
                    font.family: "Open Sans"
                    font.pixelSize: Math.max(1, Math.min(19, parent.height - 4))
                    text: qsTr("Passthrough")
                }
            }
        }
    }
}
