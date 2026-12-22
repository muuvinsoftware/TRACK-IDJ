import Mixxx 1.0 as Mixxx
import QtQuick

// Startup screen: the PULSE logo starts dim and fills with its colors from
// left to right as Mixxx loads (in place of a progress bar)

Rectangle {
    id: root

    readonly property bool isClassic: Mixxx.Core.colorScheme === "Classic"
    readonly property string schemeDirectory: isClassic ? "classic" : "palemoon"
    readonly property color backgroundColor: isClassic ? "#1e1e1e" : "#0f0f0f"
    readonly property int logoWidth: 220
    readonly property int logoHeight: 55

    required property int progress

    color: backgroundColor

    function asset(fileName) {
        return Qt.resolvedUrl("../LateNight/" + schemeDirectory + "/style/" + fileName);
    }

    Accessible.name: Mixxx.Core.initializationService

    Item {
        anchors.centerIn: parent
        height: root.logoHeight
        width: root.logoWidth

        // The logo dim, in dark grey
        Image {
            anchors.fill: parent
            fillMode: Image.PreserveAspectFit
            smooth: true
            source: root.asset("mixxx_logo_dim.svg")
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
                source: root.asset("mixxx_logo.svg")
                sourceSize.height: height
                sourceSize.width: width
                width: root.logoWidth
            }
        }
    }
}