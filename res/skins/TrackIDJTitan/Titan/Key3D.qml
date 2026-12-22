import QtQuick
import "../Controls"
import "../Theme"

// Key without a control of its own (pad mode tabs, panel toggles): lit in
// litColor, the same 3D finish as the other keys.
Rectangle {
    id: root

    property bool lit: false
    property color litColor: Theme.accent
    property string text: ""
    property int fontSize: 10
    property bool acceptRight: false
    signal clicked(bool right)

    radius: 4
    color: lit ? litColor : (mouse.containsMouse ? Theme.buttonHover : Theme.button)

    Text {
        renderType: Text.NativeRendering
        anchors.centerIn: parent
        width: parent.width - 4
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        // A long label ("HOT CUE", "SAMPLER") shrinks a little to fit the
        // key instead of being cut; short ones keep their size
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: Math.max(6, root.fontSize - 3)
        text: root.text
        color: root.lit ? "#ffffff" : Theme.buttonText
        font.family: Theme.fontFamily
        font.pixelSize: root.fontSize
        font.bold: true
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: root.acceptRight ? (Qt.LeftButton | Qt.RightButton) : Qt.LeftButton
        cursorShape: Qt.PointingHandCursor
        onClicked: m => root.clicked(m.button === Qt.RightButton)
    }
}
