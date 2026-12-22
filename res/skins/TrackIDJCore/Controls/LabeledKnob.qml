import QtQuick
import QtQuick.Layouts
import "../Theme"

// Knob with its caption below (GAIN, HI, MIX, ...).
ColumnLayout {
    id: root

    required property string group
    required property string key
    property string label: ""
    property real resetParameter: 0.5
    property bool bipolar: true
    property int knobSize: 30
    property color arcColor: Theme.accent

    spacing: 1

    PKnob {
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: root.knobSize
        Layout.preferredHeight: root.knobSize
        group: root.group
        key: root.key
        resetParameter: root.resetParameter
        bipolar: root.bipolar
        arcColor: root.arcColor
    }
    Text {
        renderType: Text.NativeRendering
        Layout.alignment: Qt.AlignHCenter
        visible: root.label !== ""
        text: root.label
        color: Theme.textDim
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(8, Math.round(root.knobSize * 0.36))
    }
}
