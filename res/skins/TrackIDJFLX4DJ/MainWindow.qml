import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../../qml" as Skin
import "Flx" as Flx
import "Library" as Library
import "Theme"
import "Waveforms" as Waveforms

// FLX4 - DJ main screen: the TRACK IDJ top bar, the scrolling waveforms of both
// decks, the two decks (800 x 470 reference each) and the library below
// them, like the other skins. The decks keep their proportions: one scale
// for width and height, as large as the width allows but at most 40 % of the
// window height, so the library keeps most of the room. The full mixer between the decks is
// optional (EXIBIR > Mixer completo, off by default). TAMANHO makes the decks
// and the waveforms larger or smaller; the library takes the rest.
Rectangle {
    id: root

    required property ApplicationWindow applicationWindow

    readonly property real sx: width / 1600
    readonly property real uiScale: uiScaleProxy.value > 0 ? uiScaleProxy.value / 100 : 1
    readonly property real sy: height / 900
    readonly property real s: Math.max(0.6, Math.min(1.8, Math.min(sx, sy) * uiScale))
    readonly property bool libraryMaximized: libraryMaximizedProxy.value > 0
    readonly property bool coverWanted: showCoverProxy.value > 0
    readonly property bool mixerShown: showMixerProxy.value > 0

    function px(x) {
        return Math.round(x * root.sx);
    }
    function py(y) {
        return Math.round(y * root.sy);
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
    Mixxx.ControlProxy {
        id: showMixerProxy

        group: "[Skin]"
        key: "flx4dj_show_mixer"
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
        height: Math.round(36 * Math.min(root.sy, 1.6))
        // The top bar keeps its items on one line at any size
        s: Math.min(root.s, root.sx)
    }

    Waveforms.TopWaves {
        id: topWaves

        visible: !root.libraryMaximized
        y: topBar.height + 1
        width: parent.width
        height: Math.round(96 * root.sy * Math.max(0.8, Math.min(1.5, root.uiScale)))
        sx: root.sx
        sy: root.sy
    }

    Item {
        id: deckRow

        // Reference width of the row: two decks (800) with gaps (4) and the
        // optional mixer (536)
        readonly property real referenceWidth: root.mixerShown ? 2144 : 1604
        readonly property real widthScale: (root.width - root.px(10)) / referenceWidth
        // The decks take at most 40 % of the window height
        readonly property real heightScale: root.height * 0.40 / 470
        readonly property real k: Math.max(0.35, Math.min(widthScale, heightScale * root.uiScale))

        // The decks fill the width: what is left beside the mixer goes to
        // the stretchable parts of the decks
        readonly property real deckWidth: Math.round((width - (root.mixerShown ? Math.round(536 * k) + Math.round(8 * k) : Math.round(4 * k))) / 2)

        x: root.px(5)
        y: topWaves.y + topWaves.height + root.py(6)
        width: root.width - root.px(10)
        height: Math.round(470 * k)
        visible: !root.libraryMaximized

        Flx.DJDeck {
            x: 0
            width: deckRow.deckWidth
            height: parent.height
            deckNumber: 1
            s: deckRow.k
        }
        Flx.DJMixer {
            x: deckRow.deckWidth + Math.round(4 * deckRow.k)
            width: Math.round(536 * deckRow.k)
            height: parent.height
            visible: root.mixerShown
            // The mixer is drawn 456 x 400: scaled to the deck height
            s: deckRow.k * 470 / 400
        }
        Flx.DJDeck {
            x: parent.width - width
            width: deckRow.deckWidth
            height: parent.height
            deckNumber: 2
            s: deckRow.k
        }
    }

    // Library below the decks (BIBLIOTECA > Biblioteca em tela cheia: the
    // whole window below the top bar)
    Library.LibraryPanel {
        x: root.px(5)
        y: root.libraryMaximized ? topBar.height + root.py(4) : deckRow.y + deckRow.height + root.py(6)
        width: parent.width - root.px(10)
        height: parent.height - y - root.py(3)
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
