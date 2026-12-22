pragma Singleton
import QtQuick

// Cores e medidas da TRACK IDJ FLX-I (chrome em chumbo escuro): o desenho da FLX-S em preto e branco,
// como o Serato (fundo preto, teclas grafite, acesos em branco com texto
// preto). As cores dos hot cues e dos medidores continuam coloridas.
QtObject {
    // Chrome
    readonly property color background: "#1e2023"
    readonly property color chrome: "#2a2d31"
    readonly property color chromeLight: "#33363b"
    readonly property color chromeDark: "#191b1e"
    readonly property color topBar: "#191b1e"
    readonly property color display: "#131416"
    readonly property color deckBody: "#24262a"
    readonly property color padEmpty: "#33363b"
    readonly property color padBorder: "#45484d"
    readonly property color border: "#3c3f45"
    readonly property color separator: "#2e3135"

    // Buttons
    readonly property color button: "#34373c"
    readonly property color buttonHover: "#3e4147"
    readonly property color buttonBorder: "#46494e"
    readonly property color buttonText: "#d6d6d6"
    readonly property color buttonActive: "#ffffff"
    readonly property color buttonActiveText: "#0a0a0a"
    // Darker keys of the loop grid and the pad mode column
    readonly property color keyDark: "#2a2d31"

    // Text
    readonly property color text: "#f0f0f0"
    readonly property color textDim: "#a0a0a0"
    readonly property color textFaint: "#6a6a6a"

    // Deck accents
    readonly property color deck1Accent: "#ffffff"
    readonly property color deck2Accent: "#ffffff"
    readonly property color deckLetterText: "#0a0a0a"
    // Letter badge of deck B on its waveform
    readonly property color deckBBadge: "#ffffff"
    readonly property color keyBadge: "#ffffff"
    readonly property color keyBadgeText: "#0a0a0a"

    // Accents
    readonly property color gold: "#ffffff"
    readonly property color deck1Title: text
    readonly property color deck2Title: text
    readonly property color accent: "#ffffff"
    readonly property color accentLight: "#ffffff"
    readonly property color syncOn: "#ffffff"
    readonly property color playOn: "#ffffff"
    readonly property color cueOn: "#ffffff"
    readonly property color loopOn: "#ffffff"
    readonly property color warning: "#ffffff"
    readonly property color playedGreen: "#8a8a8a"

    // Controller body
    readonly property color flxBody: "#24262a"
    readonly property color flxPanel: "#24262a"
    readonly property color flxOrange: "#ffffff"
    readonly property color flxOrangeDark: "#4a4d53"
    readonly property color flxKey: "#34373c"
    readonly property color flxKeyBorder: "#46494e"
    readonly property color flxLabel: "#d6d6d6"
    readonly property color flxShiftLabel: "#6a6a6a"
    readonly property color flxJogRing: "#2e3135"

    // Library
    readonly property color libraryBackground: "#1b1d20"
    readonly property color rowBase: "#1b1d20"
    readonly property color rowAlternate: "#212327"
    readonly property color rowText: "#ececec"
    readonly property color rowSelected: "#4a4d53"
    readonly property color rowSelectedText: "#ffffff"
    readonly property color gridLine: "#26282c"
    readonly property color headerBackground: "#26282c"
    readonly property color headerText: "#c0c0c0"
    readonly property color headerBorder: "#34373c"
    readonly property color sidebarBackground: "#1e2023"
    readonly property color sidebarText: "#e0e0e0"
    readonly property color sidebarSelected: "#3c3f45"
    readonly property color searchBackground: "#131416"
    readonly property color searchText: "#f0f0f0"
    readonly property color searchBorder: "#3c3f45"

    // Menus of the top bar
    readonly property color menuBackground: "#26282c"
    readonly property color menuHighlight: "#4a4d53"

    // Controls
    readonly property color faderTrack: "#3c3f45"
    readonly property color faderHandle: "#f0f0f0"
    readonly property color knobBody: "#383b40"
    readonly property color vuOff: "#2a2d31"
    readonly property color vuGreen: "#9a9a9a"
    readonly property color vuYellow: "#e6e6e6"
    readonly property color greenActiveBg: "#4a4d53"
    readonly property color blueActiveBg: "#4a4d53"
    readonly property color samplerPlaying: "#ffffff"
    readonly property color platterPin: "#a0a0a0"
    readonly property color platterPinBorder: "#a0a0a0"

    // Waveform area
    readonly property color waveformBackground: "#0f1012"
    readonly property color beatGrid: "#ffffff"
    readonly property color zoomButton: "#d91c1c1f"
    readonly property color beatTick: "#a0a0a0"
    readonly property color playedOverlay: "#80000000"

    // Cover placeholder when a track has no cover art
    readonly property color coverPlaceholderTop: "#44474d"
    readonly property color coverPlaceholderBottom: "#26282c"

    // Waveform color presets (low / mid / high frequencies), chosen in the
    // top bar (CORES); MainWindow binds the index to [Skin] djpros_waveform_colors
    readonly property var waveformPresets: [
        {
            // TRACK IDJ Prism: espectro RGB aditivo, graves em vermelho, medios
            // em verde e agudos em azul; onde tudo toca junto fica branco
            "name": "Prism RGB",
            "low": "#ff2a2a",
            "mid": "#22ff5a",
            "high": "#2a7bff"
        },
        {
            "name": "Azul gelo",
            "low": Qt.rgba(24 / 255, 56 / 255, 96 / 255, 1),
            "mid": Qt.rgba(80 / 255, 160 / 255, 160 / 255, 1),
            "high": Qt.rgba(208 / 255, 255 / 255, 248 / 255, 1)
        },
        {
            // Serato DJ Pro look, like the library overviews: bass in
            // pink/magenta, mids in peach/yellow and highs in white
            "name": "Magenta e âmbar",
            "low": "#ff2d7a",
            "mid": "#ffcf6e",
            "high": "#ffffff"
        },
        {
            "name": "Azul e laranja",
            "low": "#1d4bd6",
            "mid": "#e8892a",
            "high": "#f2f2f2"
        },
        {
            "name": "Ultravioleta",
            "low": "#3d1a78",
            "mid": "#9b4fe0",
            "high": "#f0d8ff"
        },
        {
            "name": "Verde neon",
            "low": "#0f6b3a",
            "mid": "#3ddc84",
            "high": "#e9ffe9"
        },
        {
            "name": "Fogo",
            "low": "#b3170f",
            "mid": "#ff8a1f",
            "high": "#fff3c4"
        },
        {
            "name": "Mono",
            "low": "#6e6e6e",
            "mid": "#b4b4b4",
            "high": "#ffffff"
        }
    ]
    property int waveformPresetIndex: 0
    readonly property var waveformPreset: waveformPresets[Math.max(0, Math.min(waveformPresets.length - 1, waveformPresetIndex))]
    readonly property color waveformLow: waveformPreset.low
    readonly property color waveformMid: waveformPreset.mid
    readonly property color waveformHigh: waveformPreset.high

    // Cor de cada deck: agulha do disco e etiqueta A/B da waveform
    // (deck A azul, deck B vermelho)
    readonly property color deckAColor: "#1d6fd6"
    readonly property color deckBColor: "#e5302f"
    function deckMarkColor(deckNumber) {
        return deckNumber % 2 === 1 ? deckAColor : deckBColor;
    }

    // Platter
    readonly property color platterFace: "#ffffff"
    readonly property color platterRing: "#33363b"
    readonly property color platterProgress: "#ffffff"
    readonly property color platterText: "#111111"

    readonly property string fontFamily: "Segoe UI"
    readonly property int fontTiny: 9
    readonly property int fontSmall: 11
    readonly property int fontNormal: 13
    readonly property int fontLarge: 20
    readonly property int fontHuge: 24

    readonly property int radius: 3
    readonly property int gap: 4

    // Background of a lit button whose text has the given accent color
    function tint(color) {
        // A wash of the accent over the lead gray keys
        return Qt.tint("#1b1b1b", Qt.rgba(color.r, color.g, color.b, 0.30));
    }
    function deckAccent(deckNumber) {
        return deckNumber % 2 === 1 ? deck1Accent : deck2Accent;
    }
    function deckTitleColor(deckNumber) {
        return deckAccent(deckNumber);
    }
    function deckArtistColor(deckNumber) {
        return deckAccent(deckNumber);
    }
}
