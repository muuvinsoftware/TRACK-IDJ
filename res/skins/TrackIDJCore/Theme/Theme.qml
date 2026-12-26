pragma Singleton
import QtQuick

// Cores da TRACK IDJ CORE, medidas na imagem aprovada: fundo grafite #222222,
// paineis dos decks #1c1c1c, teclas pretas, pads #1c1c1c, aceso em
// verde #0e8c4f e biblioteca com linhas #111111 / #1d1d1d e selecao verde.
QtObject {
    // Chrome
    readonly property color background: "#222222"
    readonly property color chrome: "#262626"
    readonly property color chromeLight: "#2c2c2c"
    readonly property color chromeDark: "#111111"
    readonly property color topBar: "#222222"
    readonly property color display: "#000000"
    readonly property color deckBody: "#1c1c1c"
    readonly property color padEmpty: "#1c1c1c"
    readonly property color padBorder: "#111111"
    readonly property color border: "#333333"
    readonly property color separator: "#1c1c1c"

    // Buttons
    readonly property color button: "#232323"
    readonly property color buttonHover: "#2c2c2c"
    readonly property color buttonBorder: "#343434"
    readonly property color buttonText: "#d4d4d4"
    readonly property color buttonActive: "#0e8c4f"
    readonly property color buttonActiveText: "#ffffff"
    // Darker keys of the loop grid and the pad mode column
    readonly property color keyDark: "#111111"

    // Text
    readonly property color text: "#f2f2f2"
    readonly property color textDim: "#9a9a9a"
    readonly property color textFaint: "#585858"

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
    readonly property color accent: "#0e8c4f"
    readonly property color accentLight: "#13a861"
    readonly property color syncOn: "#0e8c4f"
    readonly property color playOn: "#0e8c4f"
    readonly property color cueOn: "#0e8c4f"
    readonly property color loopOn: "#13a861"
    readonly property color warning: "#ffffff"
    readonly property color playedGreen: "#8a8a8a"

    // Controller body
    readonly property color flxBody: "#000000"
    readonly property color flxPanel: "#000000"
    readonly property color flxOrange: "#0e8c4f"
    readonly property color flxOrangeDark: "#134a30"
    readonly property color flxKey: "#1b1b1b"
    readonly property color flxKeyBorder: "#2d2d2d"
    readonly property color flxLabel: "#d6d6d6"
    readonly property color flxShiftLabel: "#6a6a6a"
    readonly property color flxJogRing: "#222222"

    // Library
    readonly property color libraryBackground: "#1f1f1f"
    readonly property color rowBase: "#111111"
    readonly property color rowAlternate: "#1d1d1d"
    readonly property color rowText: "#f0f0f0"
    readonly property color rowSelected: "#157145"
    readonly property color rowSelectedText: "#ffffff"
    readonly property color gridLine: "#111111"
    readonly property color headerBackground: "#1f1f1f"
    readonly property color headerText: "#bdbdbd"
    readonly property color headerBorder: "#111111"
    readonly property color sidebarBackground: "#111111"
    readonly property color sidebarText: "#e6e6e6"
    readonly property color sidebarSelected: "#2e2e2e"
    readonly property color searchBackground: "#000000"
    readonly property color searchText: "#f0f0f0"
    readonly property color searchBorder: "#000000"

    // Menus of the top bar
    readonly property color menuBackground: "#1a1a1a"
    readonly property color menuHighlight: "#157145"

    // Controls
    readonly property color faderTrack: "#2c2c2c"
    readonly property color faderHandle: "#f0f0f0"
    readonly property color knobBody: "#1e1e1e"
    readonly property color vuOff: "#1c1c1c"
    readonly property color vuGreen: "#9a9a9a"
    readonly property color vuYellow: "#e6e6e6"
    readonly property color greenActiveBg: "#3a3a3a"
    readonly property color blueActiveBg: "#3a3a3a"
    readonly property color samplerPlaying: "#ffffff"
    readonly property color platterPin: "#a0a0a0"
    readonly property color platterPinBorder: "#a0a0a0"

    // Waveform area
    readonly property color waveformBackground: "#000000"
    readonly property color beatGrid: "#ffffff"
    readonly property color zoomButton: "#d91c1c1f"
    readonly property color beatTick: "#a0a0a0"
    readonly property color playedOverlay: "#80000000"

    // Cover placeholder when a track has no cover art
    readonly property color coverPlaceholderTop: "#3a3a3a"
    readonly property color coverPlaceholderBottom: "#1a1a1a"

    // Waveform color presets (low / mid / high frequencies), chosen in the
    // top bar (CORES); MainWindow binds the index to [Skin] djpros_waveform_colors
    readonly property var waveformPresets: [
        {
            // Three solid layers like the picture of the user: the kick and
            // the bass in blue at the back, the mids in orange, the highs in
            // white in front along the whole center line, on black. The beat
            // grid is in front of the signal, light, with the 1 of the bar red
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
            // Serato DJ Pro RGB: the color of each slice comes from its
            // spectrum, red for the bass, green for the mids and blue for the
            // highs (additive: kick + hats = magenta, full mix = white), on a
            // black background, without hot cue tinted sections
            "name": "Serato RGB",
            "low": "#ff0000",
            "mid": "#00ff00",
            "high": "#0000ff",
            "background": "#000000",
            // Thin grey beat markers, an empty lead-in and a faint loop band
            "grid": "#3a3a3a",
            "additive": true,
            "preroll": "#00000000",
            "loopOpacity": 0.8,
            "flat": true,
            "savedLoopOpacity": 0.0,
            "cueSections": false
        },
        {
            // TRACK IDJ Prism: espectro RGB aditivo, graves em vermelho, medios
            // em verde e agudos em azul; onde tudo toca junto fica branco
            "name": "Prism RGB",
            "low": "#ff2a2a",
            "mid": "#22ff5a",
            "high": "#2a7bff",
            "cueSections": false
        },
        {
            "name": "Ice blue",
            "low": Qt.rgba(24 / 255, 56 / 255, 96 / 255, 1),
            "mid": Qt.rgba(80 / 255, 160 / 255, 160 / 255, 1),
            "high": Qt.rgba(208 / 255, 255 / 255, 248 / 255, 1)
        },
        {
            // Serato DJ Pro look, like the library overviews: bass in
            // pink/magenta, mids in peach/yellow and highs in white
            "name": "Magenta and amber",
            "low": "#ff2d7a",
            "mid": "#ffcf6e",
            "high": "#ffffff"
        },
        {
            "name": "Blue and orange",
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
            "name": "Neon green",
            "low": "#0f6b3a",
            "mid": "#3ddc84",
            "high": "#e9ffe9"
        },
        {
            "name": "Fire",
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
    property int waveformPresetIndex: 0
    readonly property var waveformPreset: waveformPresets[Math.max(0, Math.min(waveformPresets.length - 1, waveformPresetIndex))]
    readonly property bool waveformLayered: waveformPreset.layered === true
    readonly property color waveformLow: waveformPreset.low
    readonly property color waveformMid: waveformPreset.mid
    readonly property color waveformHigh: waveformPreset.high
    // Background of the scrolling waveforms and whether each stretch between
    // hot cues takes the cue color
    readonly property color waveformPresetBackground: waveformPreset.background !== undefined ? waveformPreset.background : "#1b1b1b"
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
    readonly property color platterRing: "#000000"
    readonly property color platterProgress: "#ffffff"
    readonly property color platterText: "#000000"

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
