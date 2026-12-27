pragma Singleton
import QtQuick

// Cores e medidas da TRACK IDJ FLX-B: o desenho da FLX-S em preto e branco,
// como o Serato (fundo preto, teclas grafite, acesos em branco com texto
// preto). As cores dos hot cues e dos medidores continuam coloridas.
QtObject {
    // Chrome
    readonly property color background: "#0c0c0e"
    readonly property color chrome: "#1d1e22"
    readonly property color chromeLight: "#292a30"
    readonly property color chromeDark: "#131316"
    readonly property color topBar: "#17181b"
    readonly property color display: "#0b0b0d"
    readonly property color deckBody: "#18191c"
    readonly property color padEmpty: "#1e1f23"
    readonly property color padBorder: "#34363c"
    readonly property color border: "#33353b"
    readonly property color separator: "#232428"

    // Buttons
    readonly property color button: "#1e1f23"
    readonly property color buttonHover: "#28292e"
    readonly property color buttonBorder: "#303135"
    readonly property color buttonText: "#b4b6be"
    readonly property color buttonActive: "#00a8ff"
    readonly property color buttonActiveText: "#0b0b0d"
    // Darker keys of the loop grid and the pad mode column
    readonly property color keyDark: "#2d2f35"

    // Text
    readonly property color text: "#f1f1f4"
    readonly property color textDim: "#9c9ea6"
    readonly property color textFaint: "#64666e"

    // Deck accents
    readonly property color deck1Accent: "#00a8ff"
    readonly property color deck2Accent: "#f03a4c"
    readonly property color deckLetterText: "#ffffff"
    // Letter badge of deck B on its waveform
    readonly property color deckBBadge: "#f03a4c"
    readonly property color keyBadge: "#ff9a2a"
    readonly property color keyBadgeText: "#0b0b0d"

    // Accents
    readonly property color gold: "#ffb020"
    readonly property color deck1Title: text
    readonly property color deck2Title: text
    readonly property color accent: "#00a8ff"
    readonly property color accentLight: "#4cc3ff"
    readonly property color syncOn: "#00a8ff"
    readonly property color playOn: "#00d678"
    readonly property color cueOn: "#ffb020"
    readonly property color loopOn: "#00d678"
    readonly property color warning: "#ffb020"
    readonly property color playedGreen: "#00d678"

    // Controller body
    readonly property color flxBody: "#18191c"
    readonly property color flxPanel: "#1d1e22"
    readonly property color flxOrange: "#00a8ff"
    readonly property color flxOrangeDark: "#0b3a55"
    readonly property color flxKey: "#1e1f23"
    readonly property color flxKeyBorder: "#303135"
    readonly property color flxLabel: "#d9dae0"
    readonly property color flxShiftLabel: "#64666e"
    readonly property color flxJogRing: "#2a2b30"

    // Library
    readonly property color libraryBackground: "#111114"
    readonly property color rowBase: "#111114"
    readonly property color rowAlternate: "#16161a"
    readonly property color rowText: "#e6e6ea"
    readonly property color rowSelected: "#00527d"
    readonly property color rowSelectedText: "#ffffff"
    readonly property color gridLine: "#1c1d21"
    readonly property color headerBackground: "#202126"
    readonly property color headerText: "#a8aab2"
    readonly property color headerBorder: "#2c2d33"
    readonly property color sidebarBackground: "#18191c"
    readonly property color sidebarText: "#e0e0e4"
    readonly property color sidebarSelected: "#00527d"
    readonly property color searchBackground: "#0b0b0d"
    readonly property color searchText: "#f1f1f4"
    readonly property color searchBorder: "#33353b"

    // Menus of the top bar
    readonly property color menuBackground: "#1d1e22"
    readonly property color menuHighlight: "#00527d"

    // Controls
    readonly property color faderTrack: "#0b0b0d"
    readonly property color faderHandle: "#e6e7ea"
    readonly property color knobBody: "#1e1f23"
    readonly property color vuOff: "#26272c"
    readonly property color vuGreen: "#00d678"
    readonly property color vuYellow: "#ffd200"
    readonly property color greenActiveBg: "#0d4a30"
    readonly property color blueActiveBg: "#0b3a55"
    readonly property color samplerPlaying: "#00d678"
    readonly property color platterPin: "#c8c9cf"
    readonly property color platterPinBorder: "#8a8b92"

    // Waveform area
    readonly property color waveformBackground: "#08080a"
    readonly property color beatGrid: "#ffffff"
    readonly property color zoomButton: "#d91c1c1f"
    readonly property color beatTick: "#a0a2aa"
    readonly property color playedOverlay: "#80000000"

    // Cover placeholder when a track has no cover art
    readonly property color coverPlaceholderTop: "#3a3b42"
    readonly property color coverPlaceholderBottom: "#1d1e22"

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
    readonly property color deckAColor: "#00a8ff"
    readonly property color deckBColor: "#f03a4c"
    function deckMarkColor(deckNumber) {
        return deckNumber % 2 === 1 ? deckAColor : deckBColor;
    }

    // Platter
    readonly property color platterFace: "#141518"
    readonly property color platterRing: "#2c2d33"
    readonly property color platterProgress: "#ffffff"
    readonly property color platterText: "#f1f1f4"

    readonly property string fontFamily: "Segoe UI"
    readonly property int fontTiny: 9
    readonly property int fontSmall: 11
    readonly property int fontNormal: 13
    readonly property int fontLarge: 20
    readonly property int fontHuge: 24

    readonly property int radius: 4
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
