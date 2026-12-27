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
