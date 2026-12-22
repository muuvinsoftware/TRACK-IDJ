pragma Singleton
import QtQuick

// Colors and sizes of the TRACK IDJ FLX 4 C skin: the layout of TRACK IDJ LIGHT FLX
// in a dark lead gray (chumbo escuro) theme: deep graphite panels, light text, the
// orange of the DDJ-FLX4 keys and the waveforms on a darker band.
QtObject {
    // Chrome
    readonly property color background: "#e3e1dc"
    readonly property color chrome: "#ebe9e5"
    readonly property color chromeLight: "#f2f1ed"
    readonly property color chromeDark: "#dcdad5"
    readonly property color topBar: "#ecebe7"
    readonly property color display: "#f2f1ed"
    readonly property color deckBody: "#e3e1dc"
    readonly property color padEmpty: "#d9d7d1"
    readonly property color padBorder: "#bfbdb7"
    readonly property color border: "#cbc8c2"
    readonly property color separator: "#d8d6d1"

    // Buttons
    readonly property color button: "#f2f1ed"
    readonly property color buttonHover: "#e7e5e0"
    readonly property color buttonBorder: "#d2cfc9"
    readonly property color buttonText: "#33363b"
    readonly property color buttonActive: "#1d6fd6"
    readonly property color buttonActiveText: "#ffffff"
    // Darker keys of the loop grid and the pad mode column
    readonly property color keyDark: "#e9e7e2"

    // Text
    readonly property color text: "#24272c"
    readonly property color textDim: "#5f646b"
    readonly property color textFaint: "#8d9095"

    // Deck accents
    readonly property color deck1Accent: "#1d6fd6"
    readonly property color deck2Accent: "#1d6fd6"
    readonly property color deckLetterText: "#ffffff"
    // Letter badge of deck B on its waveform
    readonly property color deckBBadge: "#e5484d"
    readonly property color keyBadge: "#e0662c"
    readonly property color keyBadgeText: "#ffffff"

    // Accents
    readonly property color gold: "#c08a1a"
    readonly property color deck1Title: text
    readonly property color deck2Title: text
    readonly property color accent: "#1d6fd6"
    readonly property color accentLight: "#2b86ff"
    readonly property color syncOn: "#1d6fd6"
    readonly property color playOn: "#1d6fd6"
    readonly property color cueOn: "#e07f2e"
    readonly property color loopOn: "#2b86ff"
    readonly property color warning: "#d03a3a"
    readonly property color playedGreen: "#2f9248"

    // Controller body
    readonly property color flxBody: "#e3e1dc"
    readonly property color flxPanel: "#e3e1dc"
    readonly property color flxOrange: "#1d6fd6"
    readonly property color flxOrangeDark: "#c9dcf3"
    readonly property color flxKey: "#f2f1ed"
    readonly property color flxKeyBorder: "#d2cfc9"
    readonly property color flxLabel: "#33363b"
    readonly property color flxShiftLabel: "#85888c"
    readonly property color flxJogRing: "#cfccc6"

    // Library
    readonly property color libraryBackground: "#e7e5e1"
    readonly property color rowBase: "#efeeea"
    readonly property color rowAlternate: "#e8e6e2"
    readonly property color rowText: "#24272c"
    readonly property color rowSelected: "#cfdcea"
    readonly property color rowSelectedText: "#14283f"
    readonly property color gridLine: "#dedcd7"
    readonly property color headerBackground: "#dddbd6"
    readonly property color headerText: "#3a3d42"
    readonly property color headerBorder: "#cdcac4"
    readonly property color sidebarBackground: "#e9e7e3"
    readonly property color sidebarText: "#2a2d32"
    readonly property color sidebarSelected: "#d3dce7"
    readonly property color searchBackground: "#f2f1ed"
    readonly property color searchText: "#24272c"
    readonly property color searchBorder: "#c5c2bc"

    // Menus of the top bar
    readonly property color menuBackground: "#f2f1ed"
    readonly property color menuHighlight: "#dbe6f4"

    // Controls
    readonly property color faderTrack: "#cfccc6"
    readonly property color faderHandle: "#3a3d42"
    readonly property color knobBody: "#f2f1ed"
    readonly property color vuOff: "#d6d4cf"
    readonly property color vuGreen: "#3aa64c"
    readonly property color vuYellow: "#9fcb3a"
    readonly property color greenActiveBg: "#d5e8d9"
    readonly property color blueActiveBg: "#d3e2f1"
    readonly property color samplerPlaying: "#2f9248"
    readonly property color platterPin: "#8f8c86"
    readonly property color platterPinBorder: "#8f8c86"

    // Waveform area
    readonly property color waveformBackground: "#26292e"
    readonly property color beatGrid: "#ffffff"
    readonly property color zoomButton: "#d9f2f1ed"
    readonly property color beatTick: "#8f8c86"
    readonly property color playedOverlay: "#80202327"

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
    readonly property color platterRing: "#cfccc6"
    readonly property color platterProgress: "#3a3d42"
    readonly property color platterText: "#24272c"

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
        return Qt.tint("#f2f1ed", Qt.rgba(color.r, color.g, color.b, 0.30));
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
