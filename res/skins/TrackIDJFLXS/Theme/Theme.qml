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
