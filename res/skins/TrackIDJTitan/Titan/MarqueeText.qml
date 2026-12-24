import QtQuick
import "../Theme"

// One line of text that scrolls when it does not fit: it rests at the start,
// then slides left at an even speed until the whole text has passed and a
// second copy comes in behind it, and starts over. Text that fits stays still.
Item {
    id: root

    property string text: ""
    property color color: Theme.text
    property int pixelSize: 13
    property bool bold: false
    // Pixels per second
    property real speed: 30
    // Pause at the start of every round, in ms
    property int pause: 1800

    readonly property real spacing: Math.round(root.pixelSize * 3)
    readonly property bool scrolling: label.implicitWidth > root.width + 1

    implicitHeight: label.implicitHeight
    height: implicitHeight
    clip: true

    // Scroll offset; the text moves in whole pixels, so the screen is redrawn
    // only when it really moves (not at every refresh of a fast screen)
    property real offset: 0

    Row {
        id: strip

        x: -Math.round(root.offset)
        spacing: root.spacing

        Text {
            renderType: Text.NativeRendering
            id: label

            text: root.text
            color: root.color
            font.family: Theme.fontFamily
            font.pixelSize: root.pixelSize
            font.bold: root.bold
        }
        Text {
            renderType: Text.NativeRendering
            visible: root.scrolling
            text: root.text
            color: root.color
            font.family: Theme.fontFamily
            font.pixelSize: root.pixelSize
            font.bold: root.bold
        }
    }

    SequentialAnimation {
        id: anim

        running: root.scrolling && root.visible
        loops: Animation.Infinite

        PropertyAction {
            target: root
            property: "offset"
            value: 0
        }
        PauseAnimation {
            duration: root.pause
        }
        NumberAnimation {
            target: root
            property: "offset"
            from: 0
            to: label.implicitWidth + root.spacing
            duration: Math.max(1, (label.implicitWidth + root.spacing) / root.speed * 1000)
        }
        onRunningChanged: {
            if (!running) {
                root.offset = 0;
            }
        }
    }
    // A new track starts from the beginning
    onTextChanged: {
        root.offset = 0;
        if (anim.running) {
            anim.restart();
        }
    }
}
