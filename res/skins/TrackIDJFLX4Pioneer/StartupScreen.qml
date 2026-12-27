import Mixxx 1.0 as Mixxx
import QtQuick

// Startup screen: the TRACK IDJ logo starts dim and lights up from left to
// right as the app loads (in place of a progress bar). One color only
Rectangle {
    id: root

    required property int progress

    // Same share of the window in every skin and on every screen
    readonly property int logoWidth: Math.round(520 * Math.max(0.6, Math.min(width / 1920, height / 1054)))
    readonly property int logoHeight: Math.round(logoWidth / 6.31)

    component Logo: Image {
        fillMode: Image.PreserveAspectFit
        height: root.logoHeight
        smooth: true
        source: "images/startup/trackidj_logo.png"
        sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
        width: root.logoWidth
    }

    color: "#111216"

    Accessible.name: Mixxx.Core.initializationService

    Item {
        anchors.centerIn: parent
        height: root.logoHeight
        width: root.logoWidth

        // Dim: what is still loading
        Logo {
            opacity: 0.13
        }
        // Lit up to the progress
        Item {
            clip: true
            height: parent.height
            width: parent.width * Math.min(100, Math.max(0, root.progress)) / 100

            Logo {}
        }
    }
}
