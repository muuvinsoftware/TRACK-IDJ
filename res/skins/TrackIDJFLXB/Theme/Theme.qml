pragma Singleton
import QtQuick

// Cores e medidas da TRACK IDJ FLX-B: o desenho da FLX-S em preto e branco,
// como o Serato (fundo preto, teclas grafite, acesos em branco com texto
// preto). As cores dos hot cues e dos medidores continuam coloridas.
QtObject {
    // Chrome
    readonly property color background: "#000000"
    readonly property color chrome: "#111111"
    readonly property color chromeLight: "#1a1a1a"
    readonly property color chromeDark: "#0a0a0a"
    readonly property color topBar: "#0a0a0a"
    readonly property color display: "#000000"
    readonly property color deckBody: "#000000"
    readonly property color padEmpty: "#1a1a1a"
    readonly property color padBorder: "#2c2c2c"
    readonly property color border: "#2c2c2c"
    readonly property color separator: "#1c1c1c"

    // Buttons
    readonly property color button: "#1b1b1b"
    readonly property color buttonHover: "#262626"
    readonly property color buttonBorder: "#2d2d2d"
    readonly property color buttonText: "#d6d6d6"
    readonly property color buttonActive: "#ffffff"
    readonly property color buttonActiveText: "#0a0a0a"
    // Darker keys of the loop grid and the pad mode column
    readonly property color keyDark: "#121212"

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
    readonly property color flxBody: "#000000"
    readonly property color flxPanel: "#000000"
    readonly property color flxOrange: "#ffffff"
    readonly property color flxOrangeDark: "#3a3a3a"
    readonly property color flxKey: "#1b1b1b"
    readonly property color flxKeyBorder: "#2d2d2d"
    readonly property color flxLabel: "#d6d6d6"
    readonly property color flxShiftLabel: "#6a6a6a"
    readonly property color flxJogRing: "#222222"

    // Library
    readonly property color libraryBackground: "#0b0b0b"
    readonly property color rowBase: "#0b0b0b"
    readonly property color rowAlternate: "#121212"
    readonly property color rowText: "#ececec"
    readonly property color rowSelected: "#3a3a3a"
    readonly property color rowSelectedText: "#ffffff"
    readonly property color gridLine: "#191919"
    readonly property color headerBackground: "#121212"
    readonly property color headerText: "#c0c0c0"
    readonly property color headerBorder: "#262626"
    readonly property color sidebarBackground: "#0d0d0d"
    readonly property color sidebarText: "#e0e0e0"
    readonly property color sidebarSelected: "#2c2c2c"
    readonly property color searchBackground: "#000000"
    readonly property color searchText: "#f0f0f0"
    readonly property color searchBorder: "#2c2c2c"

    // Menus of the top bar
    readonly property color menuBackground: "#121212"
    readonly property color menuHighlight: "#3a3a3a"

    // Controls
    readonly property color faderTrack: "#2c2c2c"
    readonly property color faderHandle: "#f0f0f0"
    readonly property color knobBody: "#1e1e1e"
    readonly property color vuOff: "#1c1c1c"
    readonly property color vuGreen: "#9a9a9a"
    readonly property color vuYellow: "#e6e6e6"
    readonly property color greenActiveBg: "#3a3a3a"
    readonly property color blueActiveBg: "#3a3a3a"
    readonly property color samplerPlaying: "#ffffff"
    readonly property color platterPin: "#a0a0a0"
    readonly property color platterPinBorder: "#a0a0a0"

    // Waveform area
    readonly property color waveformBackground: "#000000"
    readonly property color beatGrid: "#ffffff"
    readonly property color zoomButton: "#d91c1c1f"
    readonly property color beatTick: "#a0a0a0"
    readonly property color playedOverlay: "#80000000"

    // Cover placeholder when a track has no cover art
    readonly property color coverPlaceholderTop: "#3a3a3a"
    readonly property color coverPlaceholderBottom: "#1a1a1a"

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
    readonly property color platterRing: "#262626"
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
