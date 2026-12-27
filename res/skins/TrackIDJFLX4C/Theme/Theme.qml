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
    // "id" is the number saved in the settings: it never changes
    readonly property var waveformPresets: [
        {
            // Three solid layers like the picture of the user: the kick and
            // the bass in blue at the back, the mids in orange, the highs in
            // white in front along the whole center line, on black. The beat
            // grid is in front of the signal, light, with the 1 of the bar red
            "id": 0,
            "name": "3 Band",
            "low": "#1f5dfc",
            "mid": "#ee9a40",
            "high": "#eff0f5",
            "background": "#000000",
            "layered": true,
            "beat": "#b9b9be",
            "bar": "#ff4b4b",
            "playhead": "#e6e6e6",
            "preroll": "#00000000",
            "loopOpacity": 0.8,
            "flat": true,
            "savedLoopOpacity": 0.0,
            "cueSections": false
        },
        {
            // PRISM: drawn by src/waveform/renderers/wavelook.h, the same in the
            // decks, in the whole track and in the library
            "id": 10,
            "name": "PRISM",
            "look": "prism",
            "low": "#ff2929",
            "mid": "#29ff29",
            "high": "#2929ff",
            "background": "#000000",
            "layered": true,
            "beat": "#8c8c8c",
            "bar": "#ff3b3b",
            "playhead": "#ffffff",
            "preroll": "#00000000",
            "loopOpacity": 0.8,
            "flat": true,
            "savedLoopOpacity": 0.0,
            "cueSections": false
        },
        {
            // HORIZON: drawn by src/waveform/renderers/wavelook.h, the same in the
            // decks, in the whole track and in the library
            "id": 11,
            "name": "HORIZON",
            "look": "horizon",
            "low": "#ff2d55",
            "mid": "#16d6a0",
            "high": "#3f7bff",
            "background": "#000000",
            "layered": true,
            "beat": "#8c8c8c",
            "bar": "#ff3b3b",
            "playhead": "#ffffff",
            "preroll": "#00000000",
            "loopOpacity": 0.8,
            "flat": true,
            "savedLoopOpacity": 0.0,
            "cueSections": false
        },
        {
            // COMET: drawn by src/waveform/renderers/wavelook.h, the same in the
            // decks, in the whole track and in the library
            "id": 12,
            "name": "COMET",
            "look": "comet",
            "low": "#b0209b",
            "mid": "#ffa12e",
            "high": "#6fd8ff",
            "background": "#000000",
            "layered": true,
            "beat": "#8c8c8c",
            "bar": "#ff3b3b",
            "playhead": "#ffffff",
            "preroll": "#00000000",
            "loopOpacity": 0.8,
            "flat": true,
            "savedLoopOpacity": 0.0,
            "cueSections": false
        }
    ]
    property int waveformPresetIndex: 0
    readonly property var waveformPreset: waveformPresets.find(preset => preset.id === waveformPresetIndex) || waveformPresets[0]
    readonly property bool waveformLayered: waveformPreset.layered === true
    readonly property string waveformLook: waveformPreset.look !== undefined ? waveformPreset.look : ""
    readonly property color waveformLow: waveformPreset.low
    readonly property color waveformMid: waveformPreset.mid
    readonly property color waveformHigh: waveformPreset.high
    // Background of the scrolling waveforms and whether each stretch between
    // hot cues takes the cue color
    readonly property color waveformPresetBackground: waveformPreset.background !== undefined ? waveformPreset.background : "#000000"
    readonly property bool waveformCueSections: waveformPreset.cueSections !== false
    readonly property color waveformGrid: waveformPreset.grid !== undefined ? waveformPreset.grid : beatGrid
    readonly property color waveformPreroll: waveformPreset.preroll !== undefined ? waveformPreset.preroll : "#8a8a8a"
    readonly property real waveformLoopOpacity: waveformPreset.loopOpacity !== undefined ? waveformPreset.loopOpacity : 0.8
    readonly property real waveformSavedLoopOpacity: waveformPreset.savedLoopOpacity !== undefined ? waveformPreset.savedLoopOpacity : 0.6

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
