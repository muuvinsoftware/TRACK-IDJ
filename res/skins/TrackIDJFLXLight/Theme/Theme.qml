pragma Singleton
import QtQuick

// Colors and sizes of the TRACK IDJ LIGHT FLX skin: the FLX TRACK IDJ layout in
// a soft light theme that is easy on the eyes: warm light grays instead
// of white, graphite text, muted deck accents and the waveforms on a
// soft graphite band for contrast.
QtObject {
    // Chrome
    readonly property color background: "#e3e1dc"
    readonly property color chrome: "#ebe9e5"
    readonly property color chromeLight: "#f2f1ed"
    readonly property color chromeDark: "#dcdad5"
    readonly property color topBar: "#ecebe7"
    readonly property color display: "#f2f1ed"
    readonly property color deckBody: "#ebe9e5"
    readonly property color padEmpty: "#e2e0db"
    readonly property color padBorder: "#cbc8c2"
    readonly property color border: "#cbc8c2"
    readonly property color separator: "#d8d6d1"

    // Buttons
    readonly property color button: "#f2f1ed"
    readonly property color buttonHover: "#e7e5e0"
    readonly property color buttonBorder: "#c5c2bc"
    readonly property color buttonText: "#33363b"
    readonly property color buttonActive: "#34373d"
    readonly property color buttonActiveText: "#f2f1ed"

    // Text
    readonly property color text: "#24272c"
    readonly property color textDim: "#5f646b"
    readonly property color textFaint: "#9b9d9f"

    // Deck accents
    readonly property color deck1Accent: "#d03a3a"
    readonly property color deck2Accent: "#1f7fc4"
    readonly property color deckLetterText: "#ffffff"
    readonly property color keyBadge: "#3a9a5c"
    readonly property color keyBadgeText: "#f2f1ed"

    // Accents
    readonly property color gold: "#c08a1a"
    readonly property color deck1Title: deck1Accent
    readonly property color deck2Title: deck2Accent
    readonly property color accent: "#1f7fc4"
    readonly property color syncOn: "#d03a3a"
    readonly property color playOn: "#2f9248"
    readonly property color cueOn: "#e07f2e"
    readonly property color loopOn: "#2f9248"
    readonly property color warning: "#d03a3a"
    readonly property color playedGreen: "#2f9248"

    // DDJ-FLX4 body: black panel, orange buttons and pad outlines
    readonly property color flxBody: "#e6e4df"
    readonly property color flxPanel: "#dedcd6"
    readonly property color flxOrange: "#e07f2e"
    readonly property color flxOrangeDark: "#f1d2b4"
    readonly property color flxKey: "#f1efeb"
    readonly property color flxKeyBorder: "#c4c0b9"
    readonly property color flxLabel: "#34373c"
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
    readonly property color menuHighlight: "#e2e7ee"

    // Controls
    readonly property color faderTrack: "#cfccc6"
    readonly property color faderHandle: "#3a3d42"
    readonly property color knobBody: "#f2f1ed"
    readonly property color vuOff: "#d6d4cf"
    readonly property color vuGreen: "#3aa64c"
    readonly property color vuYellow: "#e0a91a"
    // Background of lit "on" buttons (play/loop, key lock/effect on)
    readonly property color greenActiveBg: "#d5e8d9"
    readonly property color blueActiveBg: "#d3e2f1"
    readonly property color samplerPlaying: "#2f9248"
    readonly property color platterPin: "#cfccc6"
    readonly property color platterPinBorder: "#8f8c86"

    // Waveform area
    readonly property color waveformBackground: "#26292e"
    // Beat grid lines on the scrolling waveforms
    readonly property color beatGrid: "#ffffff"
    // + / − waveform zoom buttons on top of the waveform
    readonly property color zoomButton: "#d9f2f1ed"
    readonly property color beatTick: "#8f8c86"
    // Shade over the already played part of the overview
    readonly property color playedOverlay: "#80202327"

    // Cover placeholder when a track has no cover art
    readonly property color coverPlaceholderTop: "#d9dee5"
    readonly property color coverPlaceholderBottom: "#a9b8ca"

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
    readonly property color platterFace: "#f1efeb"
    readonly property color platterRing: "#3a3d42"
    readonly property color platterProgress: "#3a3d42"
    readonly property color platterText: "#24272c"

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
        // A soft wash of the accent over the light keys
        return Qt.tint("#f2f1ed", Qt.rgba(color.r, color.g, color.b, 0.22));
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
