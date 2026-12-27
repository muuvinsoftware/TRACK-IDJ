import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../../qml" as Skin
import "Flx" as Flx
import "Library" as Library
import "Theme"
import "Waveforms" as Waveforms

// FLX TRACK IDJ main screen, laid out like the Pioneer DDJ-FLX4, top to bottom:
// top bar; the waveforms of both decks where the controller has its
// connectors; the controller body with deck A, the mixer and deck B; the
// library. The mixer is shown with EXIBIR > Mixer; without it the two decks
// share the body and the library gets more room. LOAD VIEW (right click)
// shows the library over the whole window.
//
// Every size follows the window: the reference is 1920 x 1080.
Rectangle {
    id: root

    required property ApplicationWindow applicationWindow

    readonly property real sx: width / 1920
    readonly property real sy: height / 1080
    // Interface size chosen in EXIBIR > Tamanho da interface (1 = 100%)
    readonly property real uiScale: uiScaleProxy.value > 0 ? uiScaleProxy.value / 100 : 1
    readonly property real s: Math.max(0.6, Math.min(1.8, Math.min(sx, sy) * uiScale))
    readonly property bool libraryMaximized: libraryMaximizedProxy.value > 0
    readonly property bool coverWanted: showCoverProxy.value > 0
    readonly property bool mixerWanted: showMixerProxy.value > 0

    readonly property int topBarHeight: Math.round(38 * Math.max(0.8, Math.min(1.3, sy)) * uiScale)
    // Tall waveforms that are easy to read; the library keeps the rest of the
    // window, a lower body without the mixer (its knobs need the extra height)
    readonly property int waveformHeight: Math.round((root.mixerWanted ? 170 : 190) * Math.max(0.7, Math.min(1.4, sy)) * uiScale)
    readonly property int bodyHeight: Math.round((root.mixerWanted ? 548 : 388) *
            Math.max(0.7, Math.min(1.4, sy)) * uiScale)
    readonly property int mixerWidth: Math.round(width * 0.23)

    color: Theme.background

    Mixxx.ControlProxy {
        id: uiScaleProxy

        group: "[Skin]"
        key: "djpros_ui_scale"
    }
    Mixxx.ControlProxy {
        id: libraryMaximizedProxy

        group: "[Skin]"
        key: "djpros_library_maximized"
    }
    Mixxx.ControlProxy {
        id: showMixerProxy

        group: "[Skin]"
        key: "djpros_show_mixer"
    }
    Mixxx.ControlProxy {
        id: showCoverProxy

        group: "[Skin]"
        key: "djpros_show_cover"
    }

    // Waveform look chosen in the top bar
    Mixxx.ControlProxy {
        id: waveformColorsProxy

        group: "[Skin]"
        key: "djpros_waveform_colors"
    }
    Binding {
        target: Theme
        property: "waveformPresetIndex"
        value: Math.round(waveformColorsProxy.value)
    }

    // Keyboard shortcuts of the application menu (Ctrl+P preferences, ...)
    Skin.ApplicationMenuCommands {
        id: applicationMenuCommands

        applicationWindow: root.applicationWindow
    }
    Skin.ApplicationMenuActions {
        applicationWindow: root.applicationWindow
        commands: applicationMenuCommands
        numberOfDecks: 2
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TopBar {
            id: topBar

            Layout.fillWidth: true
            Layout.preferredHeight: root.topBarHeight
            s: root.s
        }

        // Waveforms of both decks, with their overviews, zoom and beat ticks
        Waveforms.CenterDisplay {
            Layout.fillWidth: true
            Layout.preferredHeight: root.waveformHeight
            Layout.maximumHeight: root.waveformHeight
            Layout.leftMargin: Math.round(8 * root.s)
            Layout.rightMargin: Math.round(8 * root.s)
            Layout.topMargin: Math.round(6 * root.s)
            visible: !root.libraryMaximized
            overviewHeight: Math.round(34 * root.s)
        }

        // The controller body: deck A, mixer, deck B
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: root.bodyHeight
            Layout.maximumHeight: root.bodyHeight
            Layout.leftMargin: Math.round(8 * root.s)
            Layout.rightMargin: Math.round(8 * root.s)
            Layout.topMargin: Math.round(6 * root.s)
            Layout.bottomMargin: Math.round(6 * root.s)
            visible: !root.libraryMaximized
            // Nothing of the body may cover the library
            clip: true
            color: Theme.flxPanel
            radius: Math.round(10 * root.s)

            RowLayout {
                anchors.fill: parent
                anchors.margins: Math.round(6 * root.s)
                // Without the mixer a gap between the decks, like the hardware
                spacing: root.mixerWanted ? Math.round(6 * root.s) : Math.round(24 * root.s)

                Flx.FlxDeck {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    deckNumber: 1
                    s: root.s
                }
                Flx.FlxMixer {
                    visible: root.mixerWanted
                    Layout.preferredWidth: root.mixerWidth
                    Layout.maximumWidth: root.mixerWidth
                    Layout.fillHeight: true
                    s: root.s
                }
                Flx.FlxDeck {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    deckNumber: 2
                    s: root.s
                }
            }
        }

        Library.LibraryPanel {
            Layout.fillWidth: true
            Layout.fillHeight: true
            s: root.s
            coverVisible: root.coverWanted
        }
    }

    // SMART MIX: its key on the top bar and its panel over the library, in
    // the colors of this skin
    Skin.SmartMix {
        skinTheme: Theme
        topBar: topBar
        s: topBar.s
    }
}
