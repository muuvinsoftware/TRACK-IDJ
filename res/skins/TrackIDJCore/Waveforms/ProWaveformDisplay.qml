pragma ComponentBehavior: Bound

import QtQuick
import Mixxx 1.0 as Mixxx
import Mixxx.Controls 1.0 as MixxxControls
import "../Theme"

// Scrolling waveform with the classic blue Traktor colors (dark blue lows,
// teal mids, pale cyan highs). Based on the Mixxx QML waveform display.
Item {
    id: root

    enum MouseStatus {
        Normal,
        Bending,
        Scratching
    }

    required property string group
    // Always the three band (RGB) renderer, which shows the Traktor colors
    readonly property int activeWaveformType: Mixxx.WaveformDisplay.Type.RGB
    // Renderer factories are created once by QmlWaveformDisplay. Keep track
    // of the type that was used for the scene-graph stack so a change from
    // the legacy preferences dialog can recreate that stack explicitly.
    property int renderedWaveformType: -1
    readonly property string zoomGroup: Mixxx.Config.waveformZoomSynchronization ? "[Channel1]" : group

    readonly property bool isPrimaryDeck: group === "[Channel1]" || group === "[Channel2]"
    // Fundo grafite, como o modelo do usuario
    readonly property color waveformBgColor: Theme.waveformPresetBackground

    readonly property color cueColor: WaveformTheme.waveformCueColor
    readonly property color loopColor: WaveformTheme.waveformLoopColor
    readonly property color introOutroColor: WaveformTheme.waveformIntroOutroColor
    // Barra e marcas de intro sempre brancas, em qualquer deck
    readonly property color introColor: "#ffffff"
    readonly property color playPosColor: WaveformTheme.waveformPlayPositionColor
    readonly property color beatAxesColor: Theme.waveformGrid
    // Pre-inicio e status em cinza claro, no preto e branco da FLX-B
    readonly property color waveformSignalColor: "#8a8a8a"
    readonly property bool trackLoaded: trackLoadedControl.value > 0
    readonly property bool passthroughEnabled: passthroughControl.value > 0


    Mixxx.ControlProxy {
        id: trackLoadedControl

        group: root.group
        key: "track_loaded"
    }

    Mixxx.ControlProxy {
        id: passthroughControl

        group: root.group
        key: "passthrough"
    }

    Rectangle {
        anchors.fill: parent
        color: root.waveformBgColor
        visible: root.passthroughEnabled
    }

    // Apply a newly selected color preset to the already created renderers
    Connections {
        target: Theme

        function onWaveformPresetIndexChanged() {
            Qt.callLater(function() {
                waveformDisplay.refreshRenderers();
            });
        }
    }

    Connections {
        target: Mixxx.Config

        function onWaveformTypeChanged() {
            // The legacy QWidget preferences page writes UserSettings
            // directly and then emits the proxy notification. Defer until
            // the binding for activeWaveformType has settled, then rebuild
            // the renderer list on the scene-graph thread.
            Qt.callLater(function() {
                if (root.activeWaveformType === root.renderedWaveformType) {
                    return;
                }
                root.renderedWaveformType = root.activeWaveformType;
                waveformDisplay.refreshRenderers();
            });
        }

        function onWaveformDefaultZoomChanged() {
            // Component.onCompleted initializes this value only once. Make
            // changing the default zoom in the legacy page affect existing
            // decks as well, while leaving a shared [Channel1] zoom alone on
            // secondary decks.
            if (zoomControl.group === root.group) {
                zoomControl.value = Mixxx.Config.waveformDefaultZoom;
            }
        }
    }

    MixxxControls.WaveformDisplay {
        id: waveformDisplay

        visible: !root.passthroughEnabled && Mixxx.Config.waveformEnabled
        anchors.fill: parent
        backgroundColor: root.waveformBgColor
        // Minimum rate; QmlWaveformDisplay renders on every refresh of a
        // faster screen (e.g. 120 Hz) by itself.
        frameRate: Mixxx.Config.waveformFrameRate > 0 ? Mixxx.Config.waveformFrameRate : 60
        group: root.group
        options: Mixxx.Config.waveformOptions
        zoom: zoomControl.value

        Behavior on zoom {
            SmoothedAnimation {
                duration: 500
                velocity: -1
            }
        }

        Mixxx.WaveformRendererEndOfTrack {
            color: WaveformTheme.waveformEndOfTrackWarningColor
            // The waveform starts to flash discreetly in the last 60 seconds
            endOfTrackWarningTime: 60
        }
        Mixxx.WaveformRendererPreroll {
            color: Theme.waveformPreroll
        }
        Mixxx.WaveformRendererMarkRange {
            // Flat presets (Serato RGB) keep the waveform clean on black
            showSections: Theme.waveformPreset.flat !== true
            // Loop
            Mixxx.WaveformMarkRange {
                color: root.loopColor
                disabledColor: WaveformTheme.waveformDisabledMarkColor
                disabledOpacity: Theme.waveformSavedLoopOpacity
                enabledControl: "loop_enabled"
                endControl: "loop_end_position"
                opacity: Theme.waveformLoopOpacity
                startControl: "loop_start_position"
            }
            // Intro
            Mixxx.WaveformMarkRange {
                color: root.introColor
                durationTextColor: WaveformTheme.waveformMarkerTextColor
                durationTextLocation: 'after'
                endControl: "intro_end_position"
                // Flat presets keep the background black under intro/outro
                opacity: Theme.waveformPreset.flat === true ? 0.0 : 0.1
                startControl: "intro_start_position"
                visibilityControl: "[Skin],show_intro_outro_cues"
            }
            // Outro
            Mixxx.WaveformMarkRange {
                color: root.introOutroColor
                durationTextColor: WaveformTheme.waveformMarkerTextColor
                durationTextLocation: 'before'
                endControl: "outro_end_position"
                // Flat presets keep the background black under intro/outro
                opacity: Theme.waveformPreset.flat === true ? 0.0 : 0.1
                startControl: "outro_start_position"
                visibilityControl: "[Skin],show_intro_outro_cues"
            }
        }
        // 3 Band: the three solid layers
        Mixxx.WaveformRendererFiltered {
            axesColor: "transparent"
            enabled: Theme.waveformLayered
            gainAll: Mixxx.Config.waveformVisualGainAll
            gainHigh: Mixxx.Config.waveformVisualGainHigh
            gainLow: Mixxx.Config.waveformVisualGainLow
            gainMid: Mixxx.Config.waveformVisualGainMedium
            highColor: Theme.waveformHigh
            layered: true
            lowColor: Theme.waveformLow
            midColor: Theme.waveformMid
        }
        // The beats in front of the signal, so the grid is always visible
        Mixxx.WaveformRendererBeat {
            color: Theme.waveformPreset.beat !== undefined ? Theme.waveformPreset.beat : "transparent"
            enabled: Theme.waveformLayered
            skipBars: true
            thin: true
        }
        Mixxx.WaveformRendererBeat {
            color: Theme.waveformPreset.bar !== undefined ? Theme.waveformPreset.bar : "transparent"
            enabled: Theme.waveformLayered
            barsOnly: true
            thin: true
        }
        Mixxx.WaveformRendererFiltered {
            axesColor: root.beatAxesColor
            enabled: root.activeWaveformType === Mixxx.WaveformDisplay.Type.Filtered
            gainAll: Mixxx.Config.waveformVisualGainAll
            gainHigh: Mixxx.Config.waveformVisualGainHigh
            gainLow: Mixxx.Config.waveformVisualGainLow
            gainMid: Mixxx.Config.waveformVisualGainMedium
            highColor: Theme.waveformHigh
            lowColor: Theme.waveformLow
            midColor: Theme.waveformMid
        }
        Mixxx.WaveformRendererFiltered {
            axesColor: root.beatAxesColor
            enabled: root.activeWaveformType === Mixxx.WaveformDisplay.Type.Stacked
            gainAll: Mixxx.Config.waveformVisualGainAll
            gainHigh: Mixxx.Config.waveformVisualGainHigh
            gainLow: Mixxx.Config.waveformVisualGainLow
            gainMid: Mixxx.Config.waveformVisualGainMedium
            highColor: Theme.waveformHigh
            lowColor: Theme.waveformLow
            midColor: Theme.waveformMid
            stacked: true
        }
        Mixxx.WaveformRendererSimple {
            axesColor: root.beatAxesColor
            color: Theme.waveformHigh
            enabled: root.activeWaveformType === Mixxx.WaveformDisplay.Type.Simple
            gain: Mixxx.Config.waveformVisualGainAll
        }
        Mixxx.WaveformRendererHSV {
            axesColor: root.beatAxesColor
            color: Theme.waveformHigh
            enabled: root.activeWaveformType === Mixxx.WaveformDisplay.Type.HSV
            gainAll: Mixxx.Config.waveformVisualGainAll
            gainHigh: Mixxx.Config.waveformVisualGainHigh
            gainLow: Mixxx.Config.waveformVisualGainLow
            gainMid: Mixxx.Config.waveformVisualGainMedium
        }
        Mixxx.WaveformRendererRGB {
            // Flat presets draw no center line
            axesColor: Theme.waveformPreset.flat === true ? "transparent" : root.beatAxesColor
            additiveColors: Theme.waveformPreset.additive === true
            // From each hot cue to the next one the waveform takes the cue color
            // Prism RGB: o espectro puro (as cores dos cues ficam nas marcas e
            // na faixa de secoes); nos outros presets cada trecho pega a cor
            // do seu hot cue
            cueColoredSections: Theme.waveformCueSections
            enabled: root.activeWaveformType === Mixxx.WaveformDisplay.Type.RGB && !Theme.waveformLayered
            // A bit fuller than the visual gain of the preferences, so the
            // waveforms read well in the low band
            gainAll: Mixxx.Config.waveformVisualGainAll * 1.35
            gainHigh: Mixxx.Config.waveformVisualGainHigh
            gainLow: Mixxx.Config.waveformVisualGainLow
            gainMid: Mixxx.Config.waveformVisualGainMedium
            highColor: Theme.waveformHigh
            lowColor: Theme.waveformLow
            midColor: Theme.waveformMid
        }
        // Beat grid lines: solid and bright so they stand out on the signal
        Mixxx.WaveformRendererBeat {
            // Same beatgrid color in every TRACK IDJ skin
            color: "#ffffff"
            enabled: !Theme.waveformLayered
        }
        Mixxx.WaveformRendererMark {
            // A linha de tempo vermelha e desenhada pela CoreWaves
            playMarkerBackground: "transparent"
            playMarkerColor: "transparent"
            playMarkerPosition: Mixxx.Config.waveformPlayMarkerPosition
            // Only the hot cue number on the waveform, no label below it
            hotcueLabels: false
            untilMark.align: Mixxx.Config.waveformUntilMarkAlign === 0 ? Qt.AlignTop : Mixxx.Config.waveformUntilMarkAlign === 2 ? Qt.AlignBottom : Qt.AlignVCenter
            untilMark.showBeats: Mixxx.Config.waveformUntilMarkShowBeats
            untilMark.showTime: Mixxx.Config.waveformUntilMarkShowTime
            untilMark.textHeightLimit: Mixxx.Config.waveformUntilMarkTextHeightLimit
            untilMark.textSize: Mixxx.Config.waveformUntilMarkTextPointSize

            defaultMark: Mixxx.WaveformMark {
                align: "bottom|right"
                color: WaveformTheme.waveformDefaultMarkColor
                disabledOpacity: 0.25
                endIcon: Qt.resolvedUrl("../images/marks/mark_jump_%1.svg")
                text: " %1 "
                textColor: WaveformTheme.waveformMarkerTextColor
            }

            // Linha azul no inicio da musica (track_start_position)
            Mixxx.WaveformMark {
                align: 'top|right'
                color: "#1e90ff"
                control: "track_start_position"
                text: ""
                textColor: "#1e90ff"
            }
            Mixxx.WaveformMark {
                align: 'top|right'
                color: root.cueColor
                control: "cue_point"
                text: 'CUE'
                textColor: WaveformTheme.waveformMarkerTextColor
            }
            Mixxx.WaveformMark {
                align: 'top|right'
                color: root.loopColor
                control: "loop_start_position"
                // Shown as soon as LOOP IN is pressed
                text: ' IN '
                textColor: WaveformTheme.waveformMarkerTextColor
            }
            Mixxx.WaveformMark {
                align: 'top|left'
                color: root.loopColor
                control: "loop_end_position"
                // Shown as soon as LOOP OUT closes the loop
                text: ' OUT '
                textColor: WaveformTheme.waveformMarkerTextColor
            }
            Mixxx.WaveformMark {
                align: 'top|right'
                color: root.introColor
                control: "intro_start_position"
                icon: Qt.resolvedUrl("../images/marks/mark_intro.svg")
                text: '◢'
                textColor: "#000000"
                visibilityControl: "[Skin],show_intro_outro_cues"
            }
            Mixxx.WaveformMark {
                align: 'top|left'
                color: root.introColor
                control: "intro_end_position"
                icon: Qt.resolvedUrl("../images/marks/mark_intro.svg")
                text: '◢'
                textColor: "#000000"
                visibilityControl: "[Skin],show_intro_outro_cues"
            }
            Mixxx.WaveformMark {
                align: 'top|right'
                color: root.introOutroColor
                control: "outro_start_position"
                icon: Qt.resolvedUrl("../images/marks/mark_outro.svg")
                text: '◣'
                textColor: WaveformTheme.waveformMarkerTextColor
                visibilityControl: "[Skin],show_intro_outro_cues"
            }
            Mixxx.WaveformMark {
                align: 'top|left'
                color: root.introOutroColor
                control: "outro_end_position"
                icon: Qt.resolvedUrl("../images/marks/mark_outro.svg")
                text: '◣'
                visibilityControl: "[Skin],show_intro_outro_cues"
            }
        }
    }
    // Relevo 3D da waveform: o sinal parece um tubo de luz, com brilho na
    // linha do centro e sombra suave nas bordas de cima e de baixo
    Item {
        anchors.fill: waveformDisplay
        // Flat 2D presets (Serato RGB) have no light tube
        visible: waveformDisplay.visible && root.trackLoaded && Theme.waveformPreset.flat !== true
        enabled: false

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop {
                    position: 0.0
                    color: Qt.rgba(0, 0, 0, 0.55)
                }
                GradientStop {
                    position: 0.22
                    color: Qt.rgba(0, 0, 0, 0.12)
                }
                GradientStop {
                    position: 0.47
                    color: Qt.rgba(1, 1, 1, 0.07)
                }
                GradientStop {
                    position: 0.53
                    color: Qt.rgba(1, 1, 1, 0.07)
                }
                GradientStop {
                    position: 0.78
                    color: Qt.rgba(0, 0, 0, 0.12)
                }
                GradientStop {
                    position: 1.0
                    color: Qt.rgba(0, 0, 0, 0.55)
                }
            }
        }
        // Linha fina de luz no centro (o eixo)
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: 1
            color: "#ffffff"
            opacity: 0.10
        }
    }
    // Deck letter (A / B) in the deck color, so each moving waveform shows
    // its deck
    Rectangle {
        id: deckLetterBadge

        readonly property int deckNumber: parseInt(root.group.replace(/[^0-9]/g, "")) || 1

        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 4
        width: Math.round(Math.max(14, Math.min(24, Math.min(root.width, root.height) * 0.3)))
        height: width
        radius: 3
        z: 2
        visible: root.isPrimaryDeck
        // Deck 1 azul e deck 2 vermelho, as mesmas cores das agulhas dos discos
        color: Theme.deckMarkColor(deckLetterBadge.deckNumber)
        opacity: 0.95

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            // Numero do deck (1 / 2), igual ao dos decks
            text: deckLetterBadge.deckNumber
            color: "#ffffff"
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(parent.height * 0.72)
            font.bold: true
        }
    }
    Item {
        id: passthroughLayer

        anchors.fill: parent
        enabled: false
        visible: root.passthroughEnabled
        z: 1

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            color: WaveformTheme.passthroughLabelColor
            font.bold: true
            font.family: "Open Sans"
            font.pixelSize: Math.max(1, Math.min(25, Math.floor(parent.height * 0.8)))
            text: qsTr("Passthrough")
        }
    }

    Mixxx.ControlProxy {
        id: scratchPositionEnableControl

        group: root.group
        key: "scratch_position_enable"
    }
    Mixxx.ControlProxy {
        id: scratchPositionControl

        group: root.group
        key: "scratch_position"
    }
    Mixxx.ControlProxy {
        id: wheelControl

        group: root.group
        key: "wheel"
    }
    Mixxx.ControlProxy {
        id: rateRatioControl

        group: root.group
        key: "rate_ratio"
    }
    Mixxx.ControlProxy {
        id: zoomControl

        group: root.zoomGroup
        key: "waveform_zoom"

        Component.onCompleted: {
            if (zoomControl.group === root.group) {
                zoomControl.value = Mixxx.Config.waveformDefaultZoom;
            }
        }
    }
    // Bar counter of the deck, counted by the engine from the first beat of
    // the grid: bar being played . beat in it / bars of the track. Over the
    // bottom left corner of the waveform, so it takes no room in the layout.
    Rectangle {
        id: barCounter

        readonly property int bar: Math.round(barCurrentProxy.value)
        readonly property int total: Math.round(barsTotalProxy.value)

        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 4
        width: barCounterText.implicitWidth + 10
        height: barCounterText.implicitHeight + 2
        radius: 3
        color: "#99000000"
        visible: root.trackLoaded && barCounter.total > 0

        Text {
            renderType: Text.NativeRendering
            id: barCounterText

            anchors.centerIn: parent
            text: "BAR" + " " + (barCounter.bar > 0
                    ? barCounter.bar + "." + Math.round(barBeatProxy.value) : "-")
                    + " / " + barCounter.total
            color: "#e6e6e6"
            font.family: Theme.fontFamily
            font.bold: true
            font.pixelSize: Math.max(9, Math.min(12, Math.round(root.height * 0.12)))
        }
        Mixxx.ControlProxy {
            id: barCurrentProxy

            group: root.group
            key: "bar_current"
        }
        Mixxx.ControlProxy {
            id: barBeatProxy

            group: root.group
            key: "bar_beat"
        }
        Mixxx.ControlProxy {
            id: barsTotalProxy

            group: root.group
            key: "bars_total"
        }
    }

    MouseArea {
        property point mouseAnchor: Qt.point(0, 0)
        property int mouseStatus: ProWaveformDisplay.MouseStatus.Normal

        acceptedButtons: Qt.LeftButton | Qt.RightButton
        anchors.fill: parent

        onPositionChanged: function (mouse) {
            const diff = mouse.x - mouseAnchor.x;
            switch (mouseStatus) {
            case ProWaveformDisplay.MouseStatus.Bending:
                {
                    const v = 0.5 + (diff / root.width);
                    wheelControl.parameter = Math.max(Math.min(v, 1), 0);
                    break;
                }
            case ProWaveformDisplay.MouseStatus.Scratching:
                scratchPositionControl.value = -mouse.x * waveformDisplay.audioSamplePerPixel * 2;
                break;
            }
        }
        onPressed: function (mouse) {
            mouseAnchor = Qt.point(mouse.x, mouse.y);
            if (mouse.button === Qt.LeftButton) {
                if (mouseStatus === ProWaveformDisplay.MouseStatus.Bending)
                    wheelControl.parameter = 0.5;

                mouseStatus = ProWaveformDisplay.MouseStatus.Scratching;
                scratchPositionControl.value = -mouse.x * waveformDisplay.audioSamplePerPixel * 2;
                scratchPositionEnableControl.value = 1;
            } else {
                if (mouseStatus === ProWaveformDisplay.MouseStatus.Scratching)
                    scratchPositionEnableControl.value = 0;

                wheelControl.parameter = 0.5;
                mouseStatus = ProWaveformDisplay.MouseStatus.Bending;
            }
        }
        onReleased: function (mouse) {
            switch (mouseStatus) {
            case ProWaveformDisplay.MouseStatus.Bending:
                wheelControl.parameter = 0.5;
                break;
            case ProWaveformDisplay.MouseStatus.Scratching:
                scratchPositionEnableControl.value = 0;
                scratchPositionControl.value = 0;
                break;
            }
            mouseStatus = ProWaveformDisplay.MouseStatus.Normal;
        }
        // A press taken away (focus lost, system dialog) must not leave the
        // track scratched or bent
        onCanceled: {
            if (mouseStatus === ProWaveformDisplay.MouseStatus.Scratching) {
                scratchPositionEnableControl.value = 0;
                scratchPositionControl.value = 0;
            }
            wheelControl.parameter = 0.5;
            mouseStatus = ProWaveformDisplay.MouseStatus.Normal;
        }
        onWheel: function (mouse) {
            if (mouse.angleDelta.y < 0 && zoomControl.value > 1) {
                zoomControl.value -= 1;
            } else if (mouse.angleDelta.y > 0 && zoomControl.value < 10.0) {
                zoomControl.value += 1;
            }
            // Remember the zoom for the next start
            Mixxx.Config.waveformDefaultZoom = zoomControl.value;
        }
    }

    // INTRO tool: moves the intro marker (the blue flag where the mix in
    // starts) a little (5 ms) or a beat earlier or later, keeping its
    // length. Shown over the top of the waveform while the track has an
    // intro marker, faint until the mouse comes near: nothing is added to
    // the deck layout.
    HoverHandler {
        id: markerHover
    }
    Mixxx.ControlProxy {
        id: markerTargetControl

        group: root.group
        key: "marker_nudge_target"
        // The tool moves the intro marker
        Component.onCompleted: markerTargetControl.value = 2
    }
    Mixxx.ControlProxy {
        id: introStartControl

        group: root.group
        key: "intro_start_position"
    }
    Row {
        id: markerTool

        readonly property real unit: Math.max(14, Math.min(20, root.height * 0.2))

        // Top left, next to the deck number: never on the play marker
        anchors.top: parent.top
        anchors.topMargin: 4
        anchors.left: parent.left
        anchors.leftMargin: Math.round(Math.max(14, Math.min(24, Math.min(root.width, root.height) * 0.3))) + 14
        spacing: 2
        // Also with the intro outside the track (moved too far), to bring it back
        visible: root.trackLoaded && introStartControl.value !== -1
        opacity: markerHover.hovered ? 1 : 0.45
        z: 10

        Repeater {
            model: [
                {"text": "«", "key": "marker_nudge_beat_earlier"},
                {"text": "‹", "key": "marker_nudge_earlier"},
                {"text": "INTRO", "key": ""},
                {"text": "›", "key": "marker_nudge_later"},
                {"text": "»", "key": "marker_nudge_beat_later"}
            ]

            delegate: Rectangle {
                id: markerButton

                required property var modelData

                readonly property bool isLabel: modelData.key === ""

                width: isLabel ? markerLabel.implicitWidth + 12 : markerTool.unit * 1.3
                height: markerTool.unit
                radius: 3
                color: isLabel ? Qt.rgba(0.17, 0.36, 0.6, 0.85)
                        : markerButtonArea.pressed ? Qt.rgba(0.2, 0.45, 1, 0.95)
                        : markerButtonArea.containsMouse ? Qt.rgba(0.25, 0.25, 0.3, 0.95)
                        : Qt.rgba(0, 0, 0, 0.7)
                border.color: Qt.rgba(1, 1, 1, 0.25)
                border.width: 1

                Text {
                    renderType: Text.NativeRendering
                    id: markerLabel

                    anchors.centerIn: parent
                    text: markerButton.modelData.text
                    color: "white"
                    font.bold: true
                    font.pixelSize: Math.round(markerTool.unit * (markerButton.isLabel ? 0.5 : 0.75))
                }
                Mixxx.ControlProxy {
                    id: markerNudgeControl

                    group: root.group
                    key: markerButton.isLabel ? "marker_nudge_target" : markerButton.modelData.key
                }
                MouseArea {
                    id: markerButtonArea

                    anchors.fill: parent
                    enabled: !markerButton.isLabel
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    // Held down: it keeps moving
                    onPressed: {
                        markerTargetControl.value = 2;
                        markerNudgeControl.value = 1;
                        markerNudgeControl.value = 0;
                        markerRepeat.restart();
                    }
                    onReleased: markerRepeat.stop()
                    onCanceled: markerRepeat.stop()
                }
                Timer {
                    id: markerRepeat

                    interval: 120
                    repeat: true
                    onTriggered: {
                        markerNudgeControl.value = 1;
                        markerNudgeControl.value = 0;
                    }
                }
            }
        }
    }
}
