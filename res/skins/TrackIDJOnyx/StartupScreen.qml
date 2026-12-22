import Mixxx 1.0 as Mixxx
import QtQuick

// Startup screen: the TRACK IDJ symbol (vinyl with the gradient ring) starts dim
// and fills with its colors from left to right as Mixxx loads (in place of
// a progress bar)

Rectangle {
    id: root

    readonly property bool isClassic: Mixxx.Core.colorScheme === "Classic"
    readonly property string schemeDirectory: isClassic ? "classic" : "palemoon"
    readonly property color backgroundColor: "#111216"
    readonly property int logoWidth: 260
    readonly property int logoHeight: 260

    required property int progress

    color: backgroundColor

    function asset(fileName) {
        return Qt.resolvedUrl("images/startup/" + fileName);
    }

    Accessible.name: Mixxx.Core.initializationService

    Item {
        anchors.centerIn: parent
        height: root.logoHeight
        width: root.logoWidth

        // The symbol dim, in dark grey
        Image {
            anchors.fill: parent
            fillMode: Image.PreserveAspectFit
            smooth: true
            source: root.asset("trackidj_symbol_dim.png")
            sourceSize.height: height
            sourceSize.width: width
        }

        // The logo in color, shown up to the progress
        Item {
            clip: true
            height: parent.height
            width: parent.width * Math.min(100, Math.max(0, root.progress)) / 100


            Image {
                fillMode: Image.PreserveAspectFit
                height: root.logoHeight
                smooth: true
                source: root.asset("trackidj_symbol.png")
                sourceSize.height: height
                sourceSize.width: width
                width: root.logoWidth
            }
        }
    }
}