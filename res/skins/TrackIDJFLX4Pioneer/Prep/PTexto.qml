import QtQuick
import "../Theme"

// Texto da tela PREPARATION
Text {
    property real u: 1
    property real tam: 14

    color: "#e8e8e8"
    elide: Text.ElideRight
    font.family: Theme.fontFamily
    font.pixelSize: Math.max(8, Math.round(tam * u))
    renderType: Text.NativeRendering
    textFormat: Text.PlainText
    verticalAlignment: Text.AlignVCenter
}
