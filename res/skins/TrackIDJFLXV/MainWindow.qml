import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../../qml" as Skin
import "Controls"
import "Deck" as Deck
import "Flx" as Flx
import "Library" as Library
import "Theme"
import "Waveforms" as Waveforms

// FLX-V main screen, the FLX-S with the waveforms standing up, measured on
// a 1920 x 1071 window: top bar (0-40); below it deck 1 on the left and
// deck 2 on the right, each as its controls, a big jog wheel and the dual
// L/R level meter with the TRIM next to the waveforms; the waveforms of both
// decks standing up in the middle, 200 px wide together; the library at the
// bottom. Deck 2 is the mirror of deck 1. Every part follows the window size.
Rectangle {
    id: root

    required property ApplicationWindow applicationWindow

    readonly property real sx: width / 1920
    // Interface size (TAMANHO in the top bar, EXIBIR > Tamanho da interface):
    // the deck row and the waveforms grow taller, the library keeps the rest
    readonly property real uiScale: uiScaleProxy.value > 0 ? uiScaleProxy.value / 100 : 1
    readonly property real sy: height / 1071 * uiScale
    readonly property real s: Math.max(0.6, Math.min(1.8, Math.min(sx * uiScale, sy)))
    readonly property bool libraryMaximized: libraryMaximizedProxy.value > 0
    readonly property bool coverWanted: showCoverProxy.value > 0

    // Arredonda em pixels fisicos da tela (com a escala do Windows), para
    // o deck 2 ser o espelho exato do deck 1
    function phys(v) {
        const d = Math.max(1, Screen.devicePixelRatio);
        return Math.round(v * d) / d;
    }
    function px(x) {
        return root.phys(x * root.sx);
    }
    function py(y) {
        return root.phys(y * root.sy);
    }

    color: Theme.background

    Mixxx.ControlProxy {
        id: uiScaleProxy

        group: "[Skin]"
        key: "djpros_ui_scale"
    }
    Mixxx.ControlProxy {
        id: libraryMaximizedProxy

        group: "[Skin]"
        key: "djpros_library_maximized"
    }
    Mixxx.ControlProxy {
        id: showCoverProxy

        group: "[Skin]"
        key: "djpros_show_cover"
    }
    // Waveform colors chosen in the top bar (CORES)
    Mixxx.ControlProxy {
        id: waveformColorsProxy

        group: "[Skin]"
        key: "djpros_waveform_colors"
    }
    Binding {
        target: Theme
        property: "waveformPresetIndex"
        value: Math.round(waveformColorsProxy.value)
    }

    // Keyboard shortcuts of the application menu (Ctrl+P preferences, ...)
    Skin.ApplicationMenuCommands {
        id: applicationMenuCommands

        applicationWindow: root.applicationWindow
    }
    Skin.ApplicationMenuActions {
        applicationWindow: root.applicationWindow
        commands: applicationMenuCommands
        numberOfDecks: 2
    }

    TopBar {
        id: topBar

        width: parent.width
        height: Math.round(40 * Math.min(root.sy, 1.6))
        // The top bar keeps its items on one line at any size
        s: Math.min(root.s, root.sx)
    }

    // Waveforms of both decks standing up in the middle, 200 px wide
    // together (deck 1 left, deck 2 right), as tall as the deck area
    readonly property real fieldWidth: root.px(200)
    readonly property real sideGap: root.px(8)
    readonly property real sideWidth: root.phys((width - fieldWidth) / 2 - sideGap)
    readonly property real areaY: topBar.height + root.py(4)
    readonly property real areaHeight: root.py(340)
    readonly property real gap: root.px(10)
    // Big jog wheel, as tall as the deck area
    readonly property real discSize: root.phys(Math.min(root.px(236), root.areaHeight - root.py(16)))
    // Level meters L and R with the TRIM, between the jog and the waveforms
    readonly property real meterWidth: root.px(58)
    // The controls of the FLX-S deck (918 x 252, the controls 678 wide)
    // scaled to the width left, stretched to the height of the area
    readonly property real controlsWidth: root.sideWidth - root.discSize - root.meterWidth - 3 * root.gap
    readonly property real deckScale: root.controlsWidth / Math.max(1, 678 * root.sx)

    Item {
        id: deckArea

        y: root.areaY
        width: parent.width
        height: root.areaHeight
        visible: !root.libraryMaximized

        Repeater {
            model: 2

            Item {
                id: side

                required property int index
                readonly property bool leftSide: index === 0
                readonly property string group: "[Channel" + (index + 1) + "]"

                x: leftSide ? 0 : deckArea.width - width
                width: root.sideWidth
                height: deckArea.height

                // Position of a part measured on deck 1 (from the left edge);
                // deck 2 is the mirror
                function mx(x, w) {
                    return side.leftSide ? x : side.width - x - w;
                }

                Flx.SDeck {
                    // Only the controls: the jog wheel is drawn bigger below
                    x: side.leftSide ? 0 : side.width - width
                    width: root.phys(918 * root.sx * root.deckScale)
                    height: side.height
                    deckNumber: side.index + 1
                    sx: root.sx * root.deckScale
                    // Lower row (pads, CUE, PLAY, loops) at the same scale both
                    // ways, so its keys stay square; the header takes the rest
                    lowerSy: root.sy * root.deckScale
                    sy: Math.max(root.sy * root.deckScale, (side.height - 142 * lowerSy) / 108)
                    showJog: false
                }
                Deck.Platter {
                    x: side.mx(root.controlsWidth + root.gap, root.discSize)
                    y: root.phys((side.height - height) / 2)
                    width: root.discSize
                    height: width
                    group: side.group
                }

                // TRIM and the dual L/R meter, next to the jog wheel
                Rectangle {
                    id: meters

                    x: side.mx(root.controlsWidth + root.discSize + 2 * root.gap, root.meterWidth)
                    y: root.py(4)
                    width: root.meterWidth
                    height: side.height - root.py(8)
                    radius: root.px(6)
                    color: "#101012"
                    border.width: 1
                    border.color: Theme.border

                    PKnob {
                        id: trim

                        anchors.horizontalCenter: parent.horizontalCenter
                        y: root.py(8)
                        width: root.px(40)
                        height: width
                        group: side.group
                        key: "pregain"
                        resetParameter: 0.5
                    }
                    Text {
                        renderType: Text.NativeRendering
                        id: trimLabel

                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: trim.bottom
                        anchors.topMargin: root.py(2)
                        text: qsTr("TRIM")
                        color: Theme.textDim
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.max(9, Math.round(11 * root.s))
                        font.weight: Font.DemiBold
                        font.letterSpacing: 0.6
                    }
                    Row {
                        id: meterBars

                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: trimLabel.bottom
                        anchors.topMargin: root.py(8)
                        anchors.bottom: meterLabels.top
                        anchors.bottomMargin: root.py(4)
                        spacing: root.px(6)

                        Repeater {
                            model: ["left", "right"]

                            PVuMeter {
                                required property string modelData

                                width: root.px(16)
                                height: parent.height
                                group: side.group
                                key: "vu_meter_" + modelData
                                peakKey: "peak_indicator_" + modelData
                                segments: 32
                                classicColors: true
                            }
                        }
                    }
                    Row {
                        id: meterLabels

                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: root.py(6)
                        spacing: root.px(6)

                        Repeater {
                            model: ["L", "R"]

                            Text {
                                renderType: Text.NativeRendering
                                required property string modelData

                                width: root.px(16)
                                horizontalAlignment: Text.AlignHCenter
                                text: modelData
                                color: Theme.textDim
                                font.family: Theme.fontFamily
                                font.pixelSize: Math.max(9, Math.round(11 * root.s))
                                font.weight: Font.DemiBold
                            }
                        }
                    }
                }
            }
        }

        // The two vertical waveforms
        Rectangle {
            id: waveField

            readonly property real middle: root.px(6)
            readonly property real laneWidth: root.phys((width - middle) / 2)

            x: root.phys((deckArea.width - root.fieldWidth) / 2)
            width: root.fieldWidth
            height: deckArea.height
            color: Theme.waveformBackground
            radius: root.px(4)
            clip: true

            Repeater {
                model: 2

                Waveforms.VerticalWaveform {
                    required property int index

                    x: index === 0 ? 0 : waveField.width - width
                    width: waveField.laneWidth
                    height: waveField.height
                    group: "[Channel" + (index + 1) + "]"
                    s: root.s
                }
            }
            // Traco suave entre a waveform do deck 1 e a do deck 2
            Rectangle {
                x: root.phys((waveField.width - width) / 2)
                width: 1
                height: parent.height
                color: "#ffffff"
                opacity: 0.35
            }
        }
    }

    Library.LibraryPanel {
        x: root.px(8)
        y: root.libraryMaximized ? topBar.height + root.py(4)
                : deckArea.y + deckArea.height + root.py(10)
        width: parent.width - root.px(16)
        height: parent.height - y - root.py(4)
        s: root.s
        coverVisible: root.coverWanted
    }

    // REDGRID by Muuvin Software: tab on the top bar and the module over the
    // decks and the library, in the colors of this skin
    Skin.RedgridModule {
        skinTheme: Theme
        topBar: topBar
        s: topBar.s
    }
}
