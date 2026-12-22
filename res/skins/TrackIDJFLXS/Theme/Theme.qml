pragma Singleton
import QtQuick

// Colors and sizes of the TRACK IDJ FLX 4 C skin: the layout of TRACK IDJ LIGHT FLX
// in a dark lead gray (chumbo escuro) theme: deep graphite panels, light text, the
// orange of the DDJ-FLX4 keys and the waveforms on a darker band.
QtObject {
    // Chrome
    readonly property color background: "#0a0a0b"
    readonly property color chrome: "#141416"
    readonly property color chromeLight: "#1c1c1f"
    readonly property color chromeDark: "#0d0d0f"
    readonly property color topBar: "#0d0d0f"
    readonly property color display: "#000000"
    readonly property color deckBody: "#0a0a0b"
    readonly property color padEmpty: "#1c1c1f"
    readonly property color padBorder: "#2e2e31"
    readonly property color border: "#2a2a2d"
    readonly property color separator: "#1e1e21"

    // Buttons
    readonly property color button: "#1c1c1f"
    readonly property color buttonHover: "#26262a"
    readonly property color buttonBorder: "#2e2e31"
    readonly property color buttonText: "#cfcfd2"
    readonly property color buttonActive: "#1d6fd6"
    readonly property color buttonActiveText: "#ffffff"
    // Darker keys of the loop grid and the pad mode column
    readonly property color keyDark: "#141416"

    // Text
    readonly property color text: "#e8e8ea"
    readonly property color textDim: "#9b9ba1"
    readonly property color textFaint: "#6c6c72"

    // Deck accents
    readonly property color deck1Accent: "#1d6fd6"
    readonly property color deck2Accent: "#1d6fd6"
    readonly property color deckLetterText: "#ffffff"
    // Letter badge of deck B on its waveform
    readonly property color deckBBadge: "#e5484d"
    readonly property color keyBadge: "#ff6b35"
    readonly property color keyBadgeText: "#ffffff"

    // Accents
    readonly property color gold: "#f3c63f"
    readonly property color deck1Title: text
    readonly property color deck2Title: text
    readonly property color accent: "#1d6fd6"
    readonly property color accentLight: "#2b86ff"
    readonly property color syncOn: "#1d6fd6"
    readonly property color playOn: "#1d6fd6"
    readonly property color cueOn: "#f08a3a"
    readonly property color loopOn: "#2b86ff"
    readonly property color warning: "#e5484d"
    readonly property color playedGreen: "#36c24a"

    // Controller body
    readonly property color flxBody: "#0a0a0b"
    readonly property color flxPanel: "#0a0a0b"
    readonly property color flxOrange: "#1d6fd6"
    readonly property color flxOrangeDark: "#14365f"
    readonly property color flxKey: "#1c1c1f"
    readonly property color flxKeyBorder: "#2e2e31"
    readonly property color flxLabel: "#cfcfd2"
    readonly property color flxShiftLabel: "#6c6c72"
    readonly property color flxJogRing: "#262628"

    // Library
    readonly property color libraryBackground: "#0e0e10"
    readonly property color rowBase: "#0e0e10"
    readonly property color rowAlternate: "#141416"
    readonly property color rowText: "#e8e8ea"
    readonly property color rowSelected: "#0b4f93"
    readonly property color rowSelectedText: "#ffffff"
    readonly property color gridLine: "#1a1a1d"
    readonly property color headerBackground: "#141416"
    readonly property color headerText: "#bdbdc2"
    readonly property color headerBorder: "#262629"
    readonly property color sidebarBackground: "#0f0f11"
    readonly property color sidebarText: "#dddddf"
    readonly property color sidebarSelected: "#2a2a2e"
    readonly property color searchBackground: "#000000"
    readonly property color searchText: "#e8e8ea"
    readonly property color searchBorder: "#2a2a2d"

    // Menus of the top bar
    readonly property color menuBackground: "#141416"
    readonly property color menuHighlight: "#0b4f93"

    // Controls
    readonly property color faderTrack: "#2a2a2d"
    readonly property color faderHandle: "#e8e8ea"
    readonly property color knobBody: "#202024"
    readonly property color vuOff: "#1f1f21"
    readonly property color vuGreen: "#38cc4c"
    readonly property color vuYellow: "#c6ec61"
    readonly property color greenActiveBg: "#14365f"
    readonly property color blueActiveBg: "#14365f"
    readonly property color samplerPlaying: "#36c24a"
    readonly property color platterPin: "#9a9aa0"
    readonly property color platterPinBorder: "#9a9aa0"

    // Waveform area
    readonly property color waveformBackground: "#000000"
    readonly property color beatGrid: "#ffffff"
    readonly property color zoomButton: "#d91c1c1f"
    readonly property color beatTick: "#9b9ba1"
    readonly property color playedOverlay: "#80000000"

    // Cover placeholder when a track has no cover art
    readonly property color coverPlaceholderTop: "#4a5260"
    readonly property color coverPlaceholderBottom: "#2c3440"

    // Waveform color presets (low / mid / high frequencies), chosen in the
    // top bar (CORES); MainWindow binds the index to [Skin] djpros_waveform_colors
    readonly property var waveformPresets: [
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
    property int waveformPresetIndex: 1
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
        return Qt.tint("#1c1c1f", Qt.rgba(color.r, color.g, color.b, 0.30));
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
