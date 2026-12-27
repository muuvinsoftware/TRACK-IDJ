pragma Singleton
import QtQuick

// Cores e medidas da TRACK IDJ FLX-I (chrome em chumbo escuro): o desenho da FLX-S em preto e branco,
// como o Serato (fundo preto, teclas grafite, acesos em branco com texto
// preto). As cores dos hot cues e dos medidores continuam coloridas.
QtObject {
    // Chrome
    readonly property color background: "#1e2023"
    readonly property color chrome: "#2a2d31"
    readonly property color chromeLight: "#33363b"
    readonly property color chromeDark: "#191b1e"
    readonly property color topBar: "#191b1e"
    readonly property color display: "#131416"
    readonly property color deckBody: "#24262a"
    readonly property color padEmpty: "#33363b"
    readonly property color padBorder: "#45484d"
    readonly property color border: "#3c3f45"
    readonly property color separator: "#2e3135"

    // Buttons
    readonly property color button: "#34373c"
    readonly property color buttonHover: "#3e4147"
    readonly property color buttonBorder: "#46494e"
    readonly property color buttonText: "#d6d6d6"
    readonly property color buttonActive: "#ffffff"
    readonly property color buttonActiveText: "#0a0a0a"
    // Darker keys of the loop grid and the pad mode column
    readonly property color keyDark: "#2a2d31"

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
    readonly property color flxBody: "#24262a"
    readonly property color flxPanel: "#24262a"
    readonly property color flxOrange: "#ffffff"
    readonly property color flxOrangeDark: "#4a4d53"
    readonly property color flxKey: "#34373c"
    readonly property color flxKeyBorder: "#46494e"
    readonly property color flxLabel: "#d6d6d6"
    readonly property color flxShiftLabel: "#6a6a6a"
    readonly property color flxJogRing: "#2e3135"

    // Library
    readonly property color libraryBackground: "#1b1d20"
    readonly property color rowBase: "#1b1d20"
    readonly property color rowAlternate: "#212327"
    readonly property color rowText: "#ececec"
    readonly property color rowSelected: "#4a4d53"
    readonly property color rowSelectedText: "#ffffff"
    readonly property color gridLine: "#26282c"
    readonly property color headerBackground: "#26282c"
    readonly property color headerText: "#c0c0c0"
    readonly property color headerBorder: "#34373c"
    readonly property color sidebarBackground: "#1e2023"
    readonly property color sidebarText: "#e0e0e0"
    readonly property color sidebarSelected: "#3c3f45"
    readonly property color searchBackground: "#131416"
    readonly property color searchText: "#f0f0f0"
    readonly property color searchBorder: "#3c3f45"

    // Menus of the top bar
    readonly property color menuBackground: "#26282c"
    readonly property color menuHighlight: "#4a4d53"

    // Controls
    readonly property color faderTrack: "#3c3f45"
    readonly property color faderHandle: "#f0f0f0"
    readonly property color knobBody: "#383b40"
    readonly property color vuOff: "#2a2d31"
    readonly property color vuGreen: "#9a9a9a"
    readonly property color vuYellow: "#e6e6e6"
    readonly property color greenActiveBg: "#4a4d53"
    readonly property color blueActiveBg: "#4a4d53"
    readonly property color samplerPlaying: "#ffffff"
    readonly property color platterPin: "#a0a0a0"
    readonly property color platterPinBorder: "#a0a0a0"

    // Waveform area
    readonly property color waveformBackground: "#0f1012"
    readonly property color beatGrid: "#ffffff"
    readonly property color zoomButton: "#d91c1c1f"
    readonly property color beatTick: "#a0a0a0"
    readonly property color playedOverlay: "#80000000"

    // Cover placeholder when a track has no cover art
    readonly property color coverPlaceholderTop: "#44474d"
    readonly property color coverPlaceholderBottom: "#26282c"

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

    // Cor de cada deck: agulha do disco e etiqueta A/B da waveform
    // (deck A azul, deck B vermelho)
    readonly property color deckAColor: "#1d6fd6"
    readonly property color deckBColor: "#e5302f"
    function deckMarkColor(deckNumber) {
        return deckNumber % 2 === 1 ? deckAColor : deckBColor;
    }

    // Platter
    readonly property color platterFace: "#ffffff"
    readonly property color platterRing: "#33363b"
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
