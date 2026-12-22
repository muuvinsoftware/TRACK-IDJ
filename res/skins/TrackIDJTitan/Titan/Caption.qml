import QtQuick
import "../Theme"

// Small caption over a group of keys (BEAT JUMP, LOOP, ...)
Text {
    renderType: Text.NativeRendering
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    color: Theme.textDim
    font.family: Theme.fontFamily
    font.pixelSize: Math.max(8, Math.round(height * 0.72))
    font.bold: true
}
