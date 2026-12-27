pragma Singleton
import QtQuick

// Colors and sizes of the FLX4 - DJ skin (graphite panels, deck 1 blue,
// deck 2 red). Based on the TRACK IDJ FLX 4 C skin: the layout of TRACK IDJ LIGHT FLX
// in a dark lead gray (chumbo escuro) theme: deep graphite panels, light text, the
// orange of the DDJ-FLX4 keys and the waveforms on a darker band.
QtObject {
    // Chrome
    readonly property color background: "#1b1d20"
    readonly property color chrome: "#1f2124"
    readonly property color chromeLight: "#26292d"
    readonly property color chromeDark: "#16181a"
    readonly property color topBar: "#121315"
    readonly property color display: "#16181a"
    readonly property color deckBody: "#1f2124"
    readonly property color padEmpty: "#16181a"
    // Bar at the bottom of an empty pad
    readonly property color padBar: "#2b2e32"
    readonly property color padBorder: "#282a2c"
    readonly property color border: "#2a2c30"
    readonly property color separator: "#2a2c30"

    // Buttons
    readonly property color button: "#26292d"
    readonly property color buttonHover: "#30343a"
    readonly property color buttonBorder: "#383b3f"
    readonly property color buttonText: "#c9cbce"
    readonly property color buttonActive: "#26a3c9"
    readonly property color buttonActiveText: "#ffffff"
    // Darker keys of the loop grid and the pad mode column
    readonly property color keyDark: "#16181a"

    // Text
    readonly property color text: "#e6e6e6"
    readonly property color textDim: "#7d8187"
    readonly property color textFaint: "#5d6168"

    // Deck accents
    readonly property color deck1Accent: "#26a3c9"
    readonly property color deck2Accent: "#d32a37"
    readonly property color deckLetterText: "#ffffff"
    // Letter badge of deck B on its waveform
    readonly property color deckBBadge: "#d32a37"
    readonly property color keyBadge: "#ff6b35"
    readonly property color keyBadgeText: "#ffffff"

    // Accents
    readonly property color gold: "#f3c63f"
    readonly property color deck1Title: text
    readonly property color deck2Title: text
    readonly property color accent: "#26a3c9"
    readonly property color accentLight: "#4fb7e3"
    readonly property color syncOn: "#26a3c9"
    readonly property color playOn: "#26a3c9"
    readonly property color cueOn: "#f08a3a"
    readonly property color loopOn: "#4fb7e3"
    readonly property color warning: "#e5484d"
    readonly property color playedGreen: "#36c24a"

    // Controller body
    readonly property color flxBody: "#0a0a0b"
    readonly property color flxPanel: "#0a0a0b"
    readonly property color flxOrange: "#26a3c9"
    readonly property color flxOrangeDark: "#16465a"
    readonly property color flxKey: "#1c1c1f"
    readonly property color flxKeyBorder: "#2e2e31"
    readonly property color flxLabel: "#cfcfd2"
    readonly property color flxShiftLabel: "#6c6c72"
    readonly property color flxJogRing: "#262628"

    // Library
    readonly property color libraryBackground: "#16181a"
    readonly property color rowBase: "#16181a"
    readonly property color rowAlternate: "#1b1d20"
    readonly property color rowText: "#e8e8ea"
    readonly property color rowSelected: "#16465a"
    readonly property color rowSelectedText: "#ffffff"
    readonly property color gridLine: "#1a1a1d"
    readonly property color headerBackground: "#1f2124"
    readonly property color headerText: "#bdbdc2"
    readonly property color headerBorder: "#262629"
    readonly property color sidebarBackground: "#0f0f11"
    readonly property color sidebarText: "#dddddf"
    readonly property color sidebarSelected: "#26292d"
    readonly property color searchBackground: "#000000"
    readonly property color searchText: "#e8e8ea"
    readonly property color searchBorder: "#2a2a2d"

    // Menus of the top bar
    readonly property color menuBackground: "#141416"
    readonly property color menuHighlight: "#16465a"

    // Controls
    readonly property color faderTrack: "#0e0f10"
    readonly property color faderHandle: "#f2f2f2"
    readonly property color knobBody: "#0f1011"
    readonly property color vuOff: "#3a3d42"
    readonly property color vuGreen: "#3fcf3a"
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
        return Qt.tint("#16181a", Qt.rgba(color.r, color.g, color.b, 0.30));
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
