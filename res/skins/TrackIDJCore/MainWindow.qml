import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../../qml" as Skin
import "Deck" as Deck
import "Flx" as Flx
import "Library" as Library
import "Theme"
import "Waveforms" as Waveforms

// TRACK IDJ CORE, medida na imagem aprovada (1002 x 561 px na escala da
// imagem, com a faixa do beatgrid): barra superior, a barra de ajuste do
// beatgrid acima de cada deck, os dois decks nas laterais com os discos,
// trims e medidores no centro, as duas waveforms na largura toda, a
// biblioteca e a barra de status (Autoplay e total da pasta). Tudo
// acompanha o tamanho da janela.
Rectangle {
    id: root

    required property ApplicationWindow applicationWindow

    readonly property real sx: width / 1002
    // Interface size (TAMANHO in the top bar, EXIBIR > Tamanho da interface):
    // the deck row and the waveforms grow taller, the library keeps the rest
    readonly property real uiScale: uiScaleProxy.value > 0 ? uiScaleProxy.value / 100 : 1
    readonly property real sy: height / 561 * uiScale
    readonly property real s: Math.max(0.6, Math.min(1.8, Math.min(sx * uiScale, sy) / 1.92))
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
        key: "core_show_grid_bar"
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
        key: "core_waveform_colors"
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
        height: root.py(25)
        s: Math.min(root.s, root.sx / 1.92)
        menuCommands: applicationMenuCommands
    }

    // Barra de ajuste do beatgrid do TRACK IDJ acima de cada deck (some pelo
    // "Edit Grid" do deck), os decks e o centro com os discos
    Item {
        id: deckRow

        readonly property bool showGrid: true

        y: topBar.height
        width: parent.width
        height: root.py((showGrid ? 13 : 0) + 107)
        visible: !root.libraryMaximized

        Repeater {
            model: [1, 2]

            Deck.GridEditBar {
                required property int modelData

                visible: deckRow.showGrid
                x: modelData === 1 ? root.px(2) : deckRow.width - root.px(2) - width
                y: root.py(1)
                width: root.px(386)
                height: root.py(11)
                group: "[Channel" + modelData + "]"
            }
        }
        Flx.CDeck {
            x: root.px(2)
            y: deckRow.showGrid ? root.py(14) : 0
            width: root.px(386)
            height: root.py(106)
            deckNumber: 1
            sx: root.sx
            sy: root.sy
        }
        Flx.CDeck {
            width: root.px(386)
            x: parent.width - root.px(2) - width
            y: deckRow.showGrid ? root.py(14) : 0
            height: root.py(106)
            deckNumber: 2
            sx: root.sx
            sy: root.sy
        }
        Deck.CoreCenter {
            x: root.px(387)
            y: deckRow.showGrid ? root.py(14) : 0
            width: root.px(228)
            height: root.py(106)
            sx: root.sx
            sy: root.sy
        }
    }

    // Waveforms na largura toda
    Waveforms.CoreWaves {
        id: waves

        y: deckRow.y + deckRow.height + root.py(1)
        width: parent.width
        height: root.py(92)
        sy: root.sy
        visible: !root.libraryMaximized
    }

    Library.LibraryPanel {
        id: library

        x: root.px(1)
        y: root.libraryMaximized ? topBar.height + root.py(2)
                : waves.y + waves.height + root.py(2)
        width: parent.width - root.px(2)
        height: statusBar.y - y - root.py(2)
        s: root.s
        coverVisible: false
    }

    // Barra de status: Autoplay (Auto DJ) e as musicas e o tempo da pasta
    Rectangle {
        id: statusBar

        y: parent.height - height
        width: parent.width
        height: root.py(19)
        color: Theme.background

        Rectangle {
            id: autoplayKey

            visible: false
            x: root.px(1)
            anchors.verticalCenter: parent.verticalCenter
            width: root.px(34)
            height: root.py(15)
            radius: 2
            color: autoDjProxy.value > 0 ? Theme.accent : (autoplayMouse.containsMouse ? "#1a1a1a" : "#000000")

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: qsTr("Autoplay")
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
            x: root.px(4)
            anchors.verticalCenter: parent.verticalCenter
            text: {
                const count = Mixxx.Library.viewTrackCount;
                const minutes = Math.round(Mixxx.Library.viewSeconds / 60);
                const hours = Math.floor(minutes / 60);
                const rest = minutes % 60;
                const length = (hours > 0 ? hours + (hours === 1 ? " hour " : " hours ") : "")
                        + rest + (rest === 1 ? " minute" : " minutes");
                return (count === 1 ? "1 track" : "%1 tracks".arg(count)) + ", " + length;
            }
            color: "#9a9a9a"
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(12 * root.s)
        }
        // A direita: "Analyzing" com a barra, enquanto procura musicas novas
        Rectangle {
            visible: Mixxx.Library.libraryScanActive
            anchors.right: parent.right
            anchors.rightMargin: root.px(3)
            anchors.verticalCenter: parent.verticalCenter
            width: root.px(152)
            height: root.py(11)
            color: "#000000"

            Rectangle {
                id: scanBar

                width: parent.width * 0.3
                height: parent.height
                color: "#2a2a2a"

                SequentialAnimation on x {
                    running: Mixxx.Library.libraryScanActive
                    loops: Animation.Infinite
                    NumberAnimation {
                        from: 0
                        to: scanBar.parent.width * 0.7
                        duration: 1400
                    }
                    NumberAnimation {
                        from: scanBar.parent.width * 0.7
                        to: 0
                        duration: 1400
                    }
                }
            }
            Text {
                renderType: Text.NativeRendering
                x: root.px(4)
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Analyzing")
                color: "#9a9a9a"
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(10 * root.s)
            }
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
