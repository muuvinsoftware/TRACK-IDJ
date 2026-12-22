import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../../qml" as Skin
import "Flx" as Flx
import "Library" as Library
import "Theme"
import "Waveforms" as Waveforms

// FLX-S main screen, the classic two deck layout measured on a 1920 x 1071
// window: top bar (0-40), the deck row with deck 1, the channel meters and
// deck 2 (44-216), the waveforms of both decks across the window (222-450)
// and the library (460 to the bottom). Every part follows the window size.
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
        key: "flxb_waveform_colors"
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

    Item {
        id: deckRow

        // FLX-I: os decks ficam embaixo das waveforms, depois da linha
        y: waveSeparator.y + waveSeparator.height + root.py(6)
        width: parent.width
        height: root.py(252)
        visible: !root.libraryMaximized

        Flx.SDeck {
            x: 0
            width: root.px(918)
            height: parent.height
            deckNumber: 1
            sx: root.sx
            sy: root.sy
        }
        Flx.SMixer {
            // Ocupa exatamente o espaco entre os decks (centro da tela)
            x: root.px(918)
            width: parent.width - 2 * root.px(918)
            height: parent.height
            sx: root.sx
            sy: root.sy
        }
        Flx.SDeck {
            // Espelho do deck 1, rente a borda direita
            width: root.px(918)
            x: parent.width - width
            height: parent.height
            deckNumber: 2
            sx: root.sx
            sy: root.sy
        }
    }

    Waveforms.WaveStack {
        id: waveStack

        x: root.px(8)
        // FLX-I: waveforms no alto, logo abaixo da barra superior
        y: topBar.height + root.py(4)
        width: parent.width - root.px(16)
        height: root.py(196)
        visible: !root.libraryMaximized
        sy: root.sy
    }

    // FLX-I: linha que separa a waveform 2 dos decks abaixo, com aresta
    // clara em cima e escura embaixo (relevo)
    Rectangle {
        id: waveSeparator

        x: root.px(8)
        y: waveStack.y + waveStack.height + root.py(6)
        width: parent.width - root.px(16)
        height: 2
        visible: !root.libraryMaximized
        color: Theme.border

        Rectangle {
            width: parent.width
            height: 1
            color: "#3a3a3a"
        }
    }

    Library.LibraryPanel {
        x: root.px(8)
        y: root.libraryMaximized ? topBar.height + root.py(4)
                : deckRow.y + deckRow.height + root.py(10)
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
