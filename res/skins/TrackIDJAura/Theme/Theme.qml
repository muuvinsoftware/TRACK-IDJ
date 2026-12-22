pragma Singleton
import QtQuick

// Cores e medidas da skin Aura: preto puro, bordas grafite finas e cor so
// no que esta ativo (deck 1 azul eletrico, deck 2 laranja).
QtObject {
    // Chrome
    readonly property color background: "#000000"
    readonly property color chrome: "#000000"
    readonly property color chromeLight: "#0a0a0a"
    readonly property color chromeDark: "#000000"
    readonly property color topBar: "#000000"
    readonly property color display: "#000000"
    readonly property color deckBody: "#000000"
    readonly property color padEmpty: "#050505"
    readonly property color padBorder: "#202020"
    readonly property color border: "#1c1c1c"
    readonly property color separator: "#141414"

    // Buttons
    readonly property color button: "#232323"
    readonly property color buttonHover: "#101010"
    readonly property color buttonBorder: "#242424"
    readonly property color buttonText: "#a8a8a8"
    readonly property color buttonActive: "#00d1ff"
    readonly property color buttonActiveText: "#ffffff"
    // Darker keys of the loop grid and the pad mode column
    readonly property color keyDark: "#050505"

    // Text
    readonly property color text: "#eaeaea"
    readonly property color textDim: "#8a8a8a"
    readonly property color textFaint: "#5e5e5e"

    // Deck accents
    readonly property color deck1Accent: "#00d1ff"
    readonly property color deck2Accent: "#ff2a2a"
    readonly property color deckLetterText: "#000000"
    // Letter badge of deck B on its waveform
    readonly property color deckBBadge: "#ff2a2a"
    readonly property color keyBadge: "#ff6b35"
    readonly property color keyBadgeText: "#ffffff"

    // Accents
    readonly property color gold: "#f3c63f"
    readonly property color deck1Title: text
    readonly property color deck2Title: text
    readonly property color accent: "#00d1ff"
    readonly property color accentLight: "#3ddcff"
    readonly property color syncOn: "#00d1ff"
    readonly property color playOn: "#00d1ff"
    readonly property color cueOn: "#ff9f1a"
    readonly property color loopOn: "#3ddc84"
    readonly property color warning: "#e5484d"
    readonly property color playedGreen: "#36c24a"

    // Controller body
    readonly property color flxBody: "#000000"
    readonly property color flxPanel: "#000000"
    readonly property color flxOrange: "#00d1ff"
    readonly property color flxOrangeDark: "#00303a"
    readonly property color flxKey: "#050505"
    readonly property color flxKeyBorder: "#202020"
    readonly property color flxLabel: "#cfcfd2"
    readonly property color flxShiftLabel: "#6c6c72"
    readonly property color flxJogRing: "#161616"

    // Library
    readonly property color libraryBackground: "#000000"
    readonly property color rowBase: "#000000"
    readonly property color rowAlternate: "#070707"
    readonly property color rowText: "#e8e8ea"
    readonly property color rowSelected: "#003a47"
    readonly property color rowSelectedText: "#ffffff"
    readonly property color gridLine: "#111111"
    readonly property color headerBackground: "#050505"
    readonly property color headerText: "#bdbdc2"
    readonly property color headerBorder: "#1c1c1c"
    readonly property color sidebarBackground: "#000000"
    readonly property color sidebarText: "#dddddf"
    readonly property color sidebarSelected: "#0f2a31"
    readonly property color searchBackground: "#000000"
    readonly property color searchText: "#e8e8ea"
    readonly property color searchBorder: "#242424"

    // Menus of the top bar
    readonly property color menuBackground: "#050505"
    readonly property color menuHighlight: "#003a47"

    // Controls
    readonly property color faderTrack: "#161616"
    readonly property color faderHandle: "#dcdcdc"
    readonly property color knobBody: "#0a0a0a"
    readonly property color vuOff: "#111111"
    readonly property color vuGreen: "#3ddc84"
    readonly property color vuYellow: "#ffcc00"
    readonly property color greenActiveBg: "#0a2a1a"
    readonly property color blueActiveBg: "#00303a"
    readonly property color samplerPlaying: "#36c24a"
    readonly property color platterPin: "#9a9aa0"
    readonly property color platterPinBorder: "#9a9aa0"

    // Waveform area
    readonly property color waveformBackground: "#000000"
    readonly property color beatGrid: "#ffffff"
    readonly property color zoomButton: "#d91c1c1f"
    readonly property color beatTick: "#5e5e5e"
    readonly property color playedOverlay: "#80000000"

    // Cover placeholder when a track has no cover art
    readonly property color coverPlaceholderTop: "#4a5260"
    readonly property color coverPlaceholderBottom: "#2c3440"

    // Waveform color presets (low / mid / high frequencies), chosen in the
    // top bar (CORES); MainWindow binds the index to [Skin] aura_waveform_colors
    readonly property var waveformPresets: [
        {
            // Cor pela frequencia: graves vermelhos, medios verdes, agudos azuis
            "name": "Espectro",
            "low": "#ff1e3c",
            "mid": "#2dff6e",
            "high": "#2f7bff"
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

    // Platter
    readonly property color platterFace: "#ffffff"
    readonly property color platterRing: "#262628"
    readonly property color platterProgress: "#8a8a8f"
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
        return Qt.tint("#000000", Qt.rgba(color.r, color.g, color.b, 0.22));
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
