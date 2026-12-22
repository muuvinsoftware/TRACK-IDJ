import QtQml

// Derives layout limits from the window size so the skin stays usable on
// small laptop screens, tablets and touch screens. The user's toolbar
// settings are kept; they are only overridden while the window is too small.
QtObject {
    id: root

    required property real windowWidth
    required property real windowHeight

    // Breakpoints in device independent pixels
    readonly property real narrowWidth: 1280
    readonly property real tabletWidth: 1000
    readonly property real compactHeight: 820
    readonly property real smallHeight: 680

    readonly property bool isNarrow: windowWidth < narrowWidth
    readonly property bool isTablet: windowWidth < tabletWidth
    readonly property bool isShort: windowHeight < compactHeight
    readonly property bool isSmall: windowHeight < smallHeight

    // Racks that are hidden while space is scarce
    readonly property bool allowEffects: !isTablet && !isSmall
    readonly property bool allowSamplers: !isNarrow && !isShort
    readonly property bool allowMicAux: !isNarrow && !isShort
    readonly property bool allow4Decks: !isTablet && !isSmall
    readonly property bool allowWaveforms: windowHeight >= 520

    // 0 = Mini, 1 = Compact, 2 = Full (same values as LayoutState.DeckSize)
    readonly property int maxDeckSize: isSmall ? 0 : (isShort || isTablet ? 1 : 2)
}
