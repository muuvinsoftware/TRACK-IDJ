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
        // Esta skin ocupa a tela toda, sem a barra de titulo do Windows (F11 ou
        // Help > Full screen voltam para a janela); volta como foi deixada
        root.visibility = Mixxx.Application.configFlag("[Skin]", "flx4p_full_screen", true) ? Window.FullScreen : Window.Windowed;
        root.rememberScreen = true;
    }

    // Minimizada em tela cheia, a janela volta em tela cheia (o Windows a
    // devolveria no tamanho de janela)
    property bool wasFullScreen: false
    property bool returning: false
    // So depois de aberta: antes disso a janela ainda nao e escolha do DJ
    property bool rememberScreen: false

    onVisibilityChanged: {
        if (root.visibility === Window.Minimized) {
            windowedTimer.stop();
            returning = wasFullScreen;
        } else if (returning) {
            returnTimer.restart();
        } else if (root.visibility === Window.FullScreen) {
            windowedTimer.stop();
            wasFullScreen = true;
            if (rememberScreen)
                Mixxx.Application.setConfigFlag("[Skin]", "flx4p_full_screen", true);
        } else if (root.visibility !== Window.Hidden) {
            // O Windows avisa "janela" um instante antes de "minimizada"
            windowedTimer.restart();
        }
    }

    Timer {
        id: windowedTimer

        interval: 400
        onTriggered: {
            root.wasFullScreen = root.visibility === Window.FullScreen;
            if (root.rememberScreen && (root.visibility === Window.Windowed || root.visibility === Window.Maximized))
                Mixxx.Application.setConfigFlag("[Skin]", "flx4p_full_screen", false);
        }
    }
    Timer {
        id: returnTimer

        interval: 150
        onTriggered: {
            if (root.visibility === Window.Minimized)
                return;
            root.returning = false;
            root.showFullScreen();
        }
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
                console.error("Falha ao carregar a janela principal da FLEX 4 - PIONEER DJ");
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
