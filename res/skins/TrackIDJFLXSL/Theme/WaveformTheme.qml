pragma Singleton
import QtQuick

// Colors of the waveform and overview markers of this skin (cue, loop,
// intro/outro, play position, borders), so the skin does not depend on the
// stock skins.
QtObject {
    readonly property color waveformMarkerTextColor: "#ffffff"
    readonly property color overviewMarkerTextColor: "#ffffff"
    readonly property color waveformPlayPositionColor: "#f2ffffff"
    readonly property color waveformLoopColor: "#00b400"
    readonly property color waveformIntroOutroColor: "#2c5c9a"
    readonly property color waveformEndOfTrackWarningColor: "#f856e7"
    readonly property color waveformDisabledMarkColor: "#ffffff"
    readonly property color waveformDefaultMarkColor: "#ff0000"
    readonly property color waveformCueColor: "#ff7a01"
    readonly property color passthroughLabelColor: "#b24c12"
    readonly property color passthroughOverlayColor: "#bb000000"
    // The same line on every side of both overviews: deck A and deck B
    // look alike (the top of B faces its waveform like the bottom of A)
    readonly property color overviewBorderTopColor: "#2a2a2a"
    readonly property color overviewBorderRightColor: "#2a2a2a"
    readonly property color overviewBorderLeftColor: "#2a2a2a"
    readonly property color overviewBorderBottomColor: "#2a2a2a"
    readonly property color overviewHotcueBrightTextColor: "#000000"
    readonly property int overviewHotcueBrightnessThreshold: 127

    // Black text on bright hot cue colors, white on dark ones
    function overviewHotcueTextColor(hotcueColor) {
        const red = hotcueColor.r * 255;
        const green = hotcueColor.g * 255;
        const blue = hotcueColor.b * 255;
        const brightness = Math.sqrt(red * red * 0.241 + green * green * 0.691 + blue * blue * 0.068);
        return brightness <= overviewHotcueBrightnessThreshold ? overviewMarkerTextColor : overviewHotcueBrightTextColor;
    }
}
