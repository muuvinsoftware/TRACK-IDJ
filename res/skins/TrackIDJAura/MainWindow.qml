import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Window
import "../../qml" as Skin
import "Aura" as Aura
import "Library" as Library
import "Theme"
import "Waveforms" as Waveforms

// Tela da Aura, em preto puro, medida numa janela de 1920 x 1071:
//   barra de cima (0-40)
//   cabecalhos dos decks A e B com a visao geral (44-106)
//   waveforms dos dois decks, coloridas pela frequencia (112-297)
//   FX 1, medidor de fase, FX 2 (303-337)
//   deck 1 | mixer | deck 2, no layout da DDJ-FLX4 (343-628)
//   biblioteca (634 ate embaixo, 40 px a mais)
// Tudo acompanha o tamanho da janela e e arredondado em pixels fisicos, para
// o lado do deck 2 ser o espelho exato do deck 1.
Rectangle {
    id: root

    required property ApplicationWindow applicationWindow

    readonly property real sx: width / 1920
    // Tamanho da interface (barra de cima): decks e waveforms crescem, a
    // biblioteca fica com o resto
    readonly property real uiScale: uiScaleProxy.value > 0 ? uiScaleProxy.value / 100 : 1
    readonly property real sy: height / 1071 * uiScale
    readonly property real s: Math.max(0.6, Math.min(1.8, Math.min(sx * uiScale, sy)))
    readonly property bool libraryMaximized: libraryMaximizedProxy.value > 0
    readonly property bool coverWanted: showCoverProxy.value > 0
    // Mixer central (EXIBIR > Mixer): escondido, os decks ocupam o espaco
    readonly property bool mixerShown: showMixerProxy.value > 0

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

    readonly property real margin: root.px(8)
    readonly property real mixerWidth: root.mixerShown ? root.px(384) : 0
    readonly property real deckWidth: root.mixerShown
            ? root.phys((width - 2 * margin - mixerWidth - 2 * margin) / 2)
            : root.phys((width - 3 * margin) / 2)

    color: "#000000"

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
        id: showMixerProxy

        group: "[Skin]"
        key: "aura_show_mixer"
    }
    Mixxx.ControlProxy {
        id: showCoverProxy

        group: "[Skin]"
        key: "djpros_show_cover"
    }
    // Cores das waveforms escolhidas na barra de cima (CORES)
    Mixxx.ControlProxy {
        id: waveformColorsProxy

        group: "[Skin]"
        key: "aura_waveform_colors"
    }
    Binding {
        target: Theme
        property: "waveformPresetIndex"
        value: Math.round(waveformColorsProxy.value)
    }

    // Atalhos do menu do app (Ctrl+P preferencias, ...)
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
    Rectangle {
        y: topBar.height
        width: parent.width
        height: 1
        color: "#111111"
    }

    Item {
        id: decksArea

        anchors.fill: parent
        visible: !root.libraryMaximized

        // Cabecalhos A e B
        Repeater {
            model: 2

            Aura.AuraHeader {
                required property int index

                deckNumber: index + 1
                width: root.phys((root.width - 3 * root.margin) / 2)
                x: index === 0 ? root.margin : root.width - root.margin - width
                y: topBar.height + root.py(4)
                height: root.py(62)
                s: root.s
            }
        }

        Rectangle {
            id: waveFrame

            x: root.margin
            y: topBar.height + root.py(72)
            width: root.width - 2 * root.margin
            height: root.py(185)
            color: "#000000"
            radius: 6
            border.width: 1
            border.color: "#181818"
            clip: true

            Waveforms.WaveStack {
                anchors.fill: parent
                anchors.margins: 1
                sy: root.sy
            }
        }

        Aura.AuraGridBar {
            id: gridBar

            x: root.margin
            y: waveFrame.y + waveFrame.height + root.py(6)
            width: root.width - 2 * root.margin
            height: root.py(30)
            s: root.s
        }

        Item {
            id: deckRow

            y: gridBar.y + gridBar.height + root.py(6)
            width: root.width
            height: root.py(285)

            Aura.AuraDeck {
                x: root.margin
                width: root.deckWidth
                height: parent.height
                deckNumber: 1
                showMeters: !root.mixerShown
                sx: width / (showMeters ? 800 : 760)
                sy: height / 300
            }
            Aura.AuraMixer {
                visible: root.mixerShown
                x: root.margin + root.deckWidth + root.margin
                width: root.width - 2 * x
                height: parent.height
                sx: width / 400
                sy: height / 300
            }
            Aura.AuraDeck {
                width: root.deckWidth
                x: root.width - root.margin - width
                height: parent.height
                deckNumber: 2
                showMeters: !root.mixerShown
                sx: width / (showMeters ? 800 : 760)
                sy: height / 300
            }
        }
    }

    Library.LibraryPanel {
        x: root.margin
        y: root.libraryMaximized ? topBar.height + root.py(4)
                : topBar.height + root.py(72) + root.py(185) + root.py(6) + root.py(30) + root.py(6) + root.py(285) + root.py(6)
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
