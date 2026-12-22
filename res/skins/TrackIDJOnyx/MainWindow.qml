import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../../qml" as Skin
import "Flx" as Flx
import "Library" as Library
import "Theme"
import "Waveforms" as Waveforms

// TRACK IDJ ONYX, medida numa tela de 1920 x 1080 como a referencia: barra
// superior (0-40), a barra de ajuste do beatgrid acima de cada deck, os
// decks nas laterais (567 px cada) com as duas waveforms empilhadas no
// centro, a biblioteca e a barra de status (Autoplay e total da pasta).
// Tudo acompanha o tamanho da janela.
Rectangle {
    id: root

    required property ApplicationWindow applicationWindow

    readonly property real sx: width / 1920
    // Interface size (TAMANHO in the top bar, EXIBIR > Tamanho da interface):
    // the deck row and the waveforms grow taller, the library keeps the rest
    readonly property real uiScale: uiScaleProxy.value > 0 ? uiScaleProxy.value / 100 : 1
    readonly property real sy: height / 1080 * uiScale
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
        id: gridBarProxy

        group: "[Skin]"
        key: "onyx_show_grid_bar"
    }
    Mixxx.ControlProxy {
        id: autoDjProxy

        group: "[AutoDJ]"
        key: "enabled"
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
        key: "onyx_waveform_colors"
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
        menuCommands: applicationMenuCommands
    }

    // Decks nas laterais, com a barra do beatgrid acima de cada um
    Item {
        id: deckRow

        // Barra do beatgrid sempre visivel
        readonly property bool showGrid: true

        y: topBar.height + root.py(2)
        width: parent.width
        height: root.py((showGrid ? 26 : 0) + 315)
        visible: !root.libraryMaximized

        Flx.ODeck {
            x: root.px(5)
            width: root.px(567)
            height: parent.height
            deckNumber: 1
            showGrid: deckRow.showGrid
            sx: root.sx
            sy: root.sy
        }
        Flx.ODeck {
            width: root.px(567)
            x: parent.width - root.px(5) - width
            height: parent.height
            deckNumber: 2
            showGrid: deckRow.showGrid
            sx: root.sx
            sy: root.sy
        }
        // Waveforms no centro, entre os decks, na altura dos paineis
        Waveforms.CenterWaves {
            x: root.px(580)
            width: parent.width - 2 * root.px(580)
            y: (deckRow.showGrid ? root.py(26) : 0) + root.py(3)
            height: root.py(307)
            sy: root.sy
        }
    }

    Library.LibraryPanel {
        id: library

        x: root.px(8)
        y: root.libraryMaximized ? topBar.height + root.py(4)
                : deckRow.y + deckRow.height + root.py(8)
        width: parent.width - root.px(16)
        height: statusBar.y - y - root.py(2)
        s: root.s
        coverVisible: false
    }

    // Barra de status: Autoplay (Auto DJ) e as musicas e o tempo da pasta
    Rectangle {
        id: statusBar

        y: parent.height - height
        width: parent.width
        height: root.py(32)
        color: Theme.background

        Rectangle {
            id: autoplayKey

            x: root.px(8)
            anchors.verticalCenter: parent.verticalCenter
            width: root.px(70)
            height: root.py(26)
            radius: 2
            color: autoDjProxy.value > 0 ? Theme.accent : (autoplayMouse.containsMouse ? "#1a1a1a" : "#000000")

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: "Autoplay"
                color: "#e6e6e6"
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(13 * root.s)
            }
            MouseArea {
                id: autoplayMouse

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: autoDjProxy.value = autoDjProxy.value > 0 ? 0 : 1
            }
        }
        Text {
            renderType: Text.NativeRendering
            x: autoplayKey.x + autoplayKey.width + root.px(10)
            anchors.verticalCenter: parent.verticalCenter
            text: {
                const count = Mixxx.Library.viewTrackCount;
                const minutes = Math.round(Mixxx.Library.viewSeconds / 60);
                const hours = Math.floor(minutes / 60);
                const rest = minutes % 60;
                const length = (hours > 0 ? hours + (hours === 1 ? " hour " : " hours ") : "")
                        + rest + (rest === 1 ? " minute" : " minutes");
                return (count === 1 ? "1 track" : "%1 tracks".arg(count)) + ", " + length
                        + (Mixxx.Library.libraryScanActive ? "  (scanning for new tracks...)" : "");
            }
            color: "#9a9a9a"
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(13 * root.s)
        }
    }

    // REDGRID by Muuvin Software: tab on the top bar and the module over the
    // decks and the library, in the colors of this skin
    Skin.RedgridModule {
        skinTheme: Theme
        topBar: topBar
        s: topBar.s
    }
}
