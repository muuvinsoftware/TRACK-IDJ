import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import "../../qml" as Skin
import "Controls"
import "Library" as Library
import "Theme"
import "Titan" as Titan
import "Waveforms" as Waveforms

// TRACK IDJ TITAN main screen, measured on a 1920 x 1071 window: top bar, the
// RGB waveforms of both decks across the window, the deck row (deck A, the
// mixer, deck B) and the
// library. The ✕ on top of the mixer hides the mixer and the crossfader (the
// decks take the room); the slim key between the decks brings them back.
Rectangle {
    id: root

    required property ApplicationWindow applicationWindow

    readonly property real sx: width / 1920
    readonly property real uiScale: uiScaleProxy.value > 0 ? uiScaleProxy.value / 100 : 1
    readonly property real sy: height / 1071 * uiScale
    readonly property real s: Math.max(0.6, Math.min(1.8, Math.min(sx * uiScale, sy)))
    readonly property bool libraryMaximized: libraryMaximizedProxy.value > 0
    readonly property bool coverWanted: showCoverProxy.value > 0
    readonly property bool mixerShown: showMixerProxy.value > 0
    readonly property bool fxShown: showFxProxy.value > 0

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

    readonly property real margin: root.px(10)
    readonly property real gap: root.phys(Math.max(4, 8 * root.s))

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
    Mixxx.ControlProxy {
        id: showMixerProxy

        group: "[Skin]"
        key: "djpros_show_mixer"
    }
    Mixxx.ControlProxy {
        id: showFxProxy

        group: "[Skin]"
        key: "djpros_show_fx"
    }
    // Waveform colors (COLORS in the top bar), RGB by default
    Mixxx.ControlProxy {
        id: waveformColorsProxy

        group: "[Skin]"
        key: "titan_waveform_colors"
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
        s: Math.min(root.s, root.sx)
    }

    // RGB waveforms of both decks across the window
    Rectangle {
        id: waveFrame

        x: root.margin
        y: topBar.height + root.py(4)
        width: parent.width - 2 * root.margin
        height: root.py(150)
        visible: !root.libraryMaximized
        radius: 4
        color: Theme.waveformBackground
        border.color: "#000000"

        Waveforms.WaveStack {
            anchors.fill: parent
            anchors.margins: 1
            sy: root.sy
        }
    }

    // Deck A, mixer, deck B
    Item {
        id: deckRow

        x: root.margin
        y: waveFrame.y + waveFrame.height + root.gap + root.py(2)
        width: parent.width - 2 * root.margin
        height: root.py(300)
        visible: !root.libraryMaximized

        readonly property real mixerW: root.mixerShown ? root.px(214) : root.px(16)
        readonly property real deckW: (width - mixerW - 2 * root.gap) / 2

        Titan.TDeck {
            x: 0
            width: deckRow.deckW
            height: parent.height
            deckNumber: 1
            sx: root.sx
            sy: root.sy
        }
        Titan.TMixer {
            visible: root.mixerShown
            x: deckRow.deckW + root.gap
            width: deckRow.mixerW
            height: parent.height
            sx: root.sx
            sy: root.sy
            onHideRequested: showMixerProxy.value = 0
        }
        // Mixer hidden: a slim handle between the decks brings it back
        Titan.Key3D {
            visible: !root.mixerShown
            x: deckRow.deckW + root.gap
            width: deckRow.mixerW
            height: parent.height
            litColor: Theme.deckAColor
            text: "‹›"
            fontSize: Math.round(11 * root.s)
            onClicked: showMixerProxy.value = 1
        }
        Titan.TDeck {
            x: parent.width - width
            width: deckRow.deckW
            height: parent.height
            deckNumber: 2
            sx: root.sx
            sy: root.sy
        }
    }

    Library.LibraryPanel {
        x: root.margin
        y: root.libraryMaximized ? topBar.height + root.py(4)
                : deckRow.y + deckRow.height + root.gap + root.py(2)
        width: parent.width - 2 * root.margin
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
