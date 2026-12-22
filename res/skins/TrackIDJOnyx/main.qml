import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Window
import "Theme"

ApplicationWindow {
    id: root

    color: Theme.background
    title: "TRACK IDJ"
    width: 1600
    height: 960
    minimumWidth: 1024
    minimumHeight: 600
    visible: true

    function updateVisibility() {
        if (!Mixxx.Core.ready) {
            return;
        }
        root.visibility = Mixxx.Config.configStartInFullscreenKey
                ? Window.FullScreen
                : Window.Maximized;
    }

    Connections {
        target: Mixxx.Core

        function onReadyChanged() {
            root.updateVisibility();
        }
    }

    // Skin controls first (synchronously), then the main window
    Loader {
        id: skinControlsLoader

        active: Mixxx.Core.ready
        asynchronous: false

        sourceComponent: Component {
            SkinControls {}
        }
    }

    Loader {
        id: mainWindowLoader

        anchors.fill: parent
        active: Mixxx.Core.ready && skinControlsLoader.status === Loader.Ready
        asynchronous: true

        onStatusChanged: {
            if (status === Loader.Error) {
                console.error("Falha ao carregar a janela principal da TRACK IDJ ONYX");
                Qt.quit();
            }
        }

        sourceComponent: Component {
            MainWindow {
                anchors.fill: parent
                applicationWindow: root
            }
        }
    }

    StartupScreen {
        anchors.fill: parent
        opacity: mainWindowLoader.status === Loader.Ready ? 0 : 1
        progress: Mixxx.Core.ready ? 100 : Mixxx.Core.initializationProgress
        visible: opacity > 0

        Behavior on opacity {
            NumberAnimation {
                duration: 200
            }
        }
    }

    Component.onCompleted: updateVisibility()
}
