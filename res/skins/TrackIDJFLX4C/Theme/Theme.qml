pragma Singleton
import QtQuick

// Colors and sizes of the TRACK IDJ FLX 4 C skin: the layout of TRACK IDJ LIGHT FLX
// in a dark lead gray (chumbo escuro) theme: deep graphite panels, light text, the
// orange of the DDJ-FLX4 keys and the waveforms on a darker band.
QtObject {
    // Chrome
    readonly property color background: "#1e2024"
    readonly property color chrome: "#25282c"
    readonly property color chromeLight: "#2e3135"
    readonly property color chromeDark: "#1a1c1f"
    readonly property color topBar: "#222428"
    readonly property color display: "#2e3135"
    readonly property color deckBody: "#25282c"
    readonly property color padEmpty: "#2c2f33"
    readonly property color padBorder: "#42464c"
    readonly property color border: "#3c4046"
    readonly property color separator: "#33363b"

    // Buttons
    readonly property color button: "#303338"
    readonly property color buttonHover: "#383b41"
    readonly property color buttonBorder: "#484c53"
    readonly property color buttonText: "#e4e6e9"
    readonly property color buttonActive: "#e4e6e9"
    readonly property color buttonActiveText: "#1a1c1f"

    // Text
    readonly property color text: "#eceef0"
    readonly property color textDim: "#a9adb3"
    readonly property color textFaint: "#7d8188"

    // Deck accents
    readonly property color deck1Accent: "#e5484d"
    readonly property color deck2Accent: "#3a9be0"
    readonly property color deckLetterText: "#ffffff"
    readonly property color keyBadge: "#3fae66"
    readonly property color keyBadgeText: "#ffffff"

    // Accents
    readonly property color gold: "#d9a43a"
    readonly property color deck1Title: deck1Accent
    readonly property color deck2Title: deck2Accent
    readonly property color accent: "#3a9be0"
    readonly property color syncOn: "#e5484d"
    readonly property color playOn: "#3fb05a"
    readonly property color cueOn: "#f08a3a"
    readonly property color loopOn: "#3fb05a"
    readonly property color warning: "#e5484d"
    readonly property color playedGreen: "#3fb05a"

    // DDJ-FLX4 body: black panel, orange buttons and pad outlines
    readonly property color flxBody: "#222428"
    readonly property color flxPanel: "#1e2024"
    readonly property color flxOrange: "#f08a3a"
    readonly property color flxOrangeDark: "#6a4528"
    readonly property color flxKey: "#303338"
    readonly property color flxKeyBorder: "#484c53"
    readonly property color flxLabel: "#e4e6e9"
    readonly property color flxShiftLabel: "#9a9ea5"
    readonly property color flxJogRing: "#3c4046"

    // Library
    readonly property color libraryBackground: "#1e2024"
    readonly property color rowBase: "#222428"
    readonly property color rowAlternate: "#1f2125"
    readonly property color rowText: "#e4e6e9"
    readonly property color rowSelected: "#2c4a6b"
    readonly property color rowSelectedText: "#ffffff"
    readonly property color gridLine: "#2a2d31"
    readonly property color headerBackground: "#282a2e"
    readonly property color headerText: "#d6d9dd"
    readonly property color headerBorder: "#3c4046"
    readonly property color sidebarBackground: "#202226"
    readonly property color sidebarText: "#dfe2e5"
    readonly property color sidebarSelected: "#2c4a6b"
    readonly property color searchBackground: "#2e3135"
    readonly property color searchText: "#eceef0"
    readonly property color searchBorder: "#484c53"

    // Menus of the top bar
    readonly property color menuBackground: "#282a2e"
    readonly property color menuHighlight: "#2c4a6b"

    // Controls
    readonly property color faderTrack: "#3c4046"
    readonly property color faderHandle: "#e4e6e9"
    readonly property color knobBody: "#303338"
    readonly property color vuOff: "#303338"
    readonly property color vuGreen: "#3fb05a"
    readonly property color vuYellow: "#e0a91a"
    // Background of lit "on" buttons (play/loop, key lock/effect on)
    readonly property color greenActiveBg: "#2c4a35"
    readonly property color blueActiveBg: "#2c4a6b"
    readonly property color samplerPlaying: "#3fb05a"
    readonly property color platterPin: "#484c53"
    readonly property color platterPinBorder: "#8a8e95"

    // Waveform area
    readonly property color waveformBackground: "#141518"
    // Beat grid lines on the scrolling waveforms
    readonly property color beatGrid: "#ffffff"
    // + / − waveform zoom buttons on top of the waveform
    readonly property color zoomButton: "#d9303338"
    readonly property color beatTick: "#8a8e95"
    // Shade over the already played part of the overview
    readonly property color playedOverlay: "#800c0d0e"

    // Cover placeholder when a track has no cover art
    readonly property color coverPlaceholderTop: "#4a5260"
    readonly property color coverPlaceholderBottom: "#2c3440"

    // Waveform color presets (low / mid / high frequencies). The waveforms
    // always use the Serato DJ Pro colors (index 1).
    readonly property var waveformPresets: [
        {
            "name": "Traktor",
            "low": Qt.rgba(24 / 255, 56 / 255, 96 / 255, 1),
            "mid": Qt.rgba(80 / 255, 160 / 255, 160 / 255, 1),
            "high": Qt.rgba(208 / 255, 255 / 255, 248 / 255, 1)
        },
        {
            // Serato DJ Pro look, like the library overviews: bass in
            // pink/magenta, mids in peach/yellow and highs in white
            "name": "Serato",
            "low": "#ff2d7a",
            "mid": "#ffcf6e",
            "high": "#ffffff"
        },
        {
            "name": "Rekordbox",
            "low": "#1d4bd6",
            "mid": "#e8892a",
            "high": "#f2f2f2"
        },
        {
            "name": "Ultraviolet",
            "low": "#3d1a78",
            "mid": "#9b4fe0",
            "high": "#f0d8ff"
        },
        {
            "name": "Mono",
            "low": "#6e6e6e",
            "mid": "#b4b4b4",
            "high": "#ffffff"
        }
    ]
    readonly property int waveformPresetIndex: 1
    readonly property var waveformPreset: waveformPresets[Math.max(0, Math.min(waveformPresets.length - 1, waveformPresetIndex))]
    readonly property color waveformLow: waveformPreset.low
    readonly property color waveformMid: waveformPreset.mid
    readonly property color waveformHigh: waveformPreset.high

    // Platter
    readonly property color platterFace: "#2e3135"
    readonly property color platterRing: "#141518"
    readonly property color platterProgress: "#e4e6e9"
    readonly property color platterText: "#eceef0"

    readonly property string fontFamily: "Segoe UI"
    readonly property int fontTiny: 9
    readonly property int fontSmall: 11
    readonly property int fontNormal: 13
    readonly property int fontLarge: 20
    readonly property int fontHuge: 24

    readonly property int radius: 2
    readonly property int gap: 4

    // Background of a lit button whose text has the given accent color
    function tint(color) {
        // A wash of the accent over the lead gray keys
        return Qt.tint("#303338", Qt.rgba(color.r, color.g, color.b, 0.30));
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
