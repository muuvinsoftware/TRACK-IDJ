import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Controls"
import "Theme"

// Minimal top bar. Left: settings, recording (elapsed and start time while
// it runs), the TRACK IDJ LIMITER with its RGB meter and the EXIBIR / DECKS / BIBLIOTECA menus that hold everything
// that is not needed all the time. Middle: logo. Right: CPU load, the
// NÍVEIS popup (booth / phones), the master level and meter, the clock.
// Mixer levels live in [Master] (the VU meter in [Main]).
Rectangle {
    id: root

    property real s: 1

    readonly property int buttonHeight: Math.round(22 * root.s)

    color: Theme.topBar
    // Acabamento profissional: painel com leve volume (luz de cima)
    gradient: Gradient {
        GradientStop {
            position: 0.0
            color: Qt.lighter(root.color, 1.07)
        }
        GradientStop {
            position: 1.0
            color: root.color
        }
    }

    // Layout choices, persisted by SkinControls
    // Lows below 120 Hz in the center while two decks are heard (engine)
    Mixxx.ControlProxy {
        id: monoBassProxy

        group: "[Master]"
        key: "pulse_mono_bass"
    }
    Mixxx.ControlProxy {
        id: showCoverProxy

        group: "[Skin]"
        key: "djpros_show_cover"
    }
    Mixxx.ControlProxy {
        id: showLibrarySummaryProxy

        group: "[Skin]"
        key: "djpros_show_library_summary"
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
        id: uiScaleProxy

        group: "[Skin]"
        key: "djpros_ui_scale"
    }

    Mixxx.ControlProxy {
        id: recordingStatus

        group: "[Recording]"
        key: "status"

        // 0 = off, 1 = waiting for audio, 2 = recording
        property real lastStatus: 0

        onValueChanged: {
            if (value >= 2 && lastStatus < 2) {
                recordTimer.seconds = 0;
                recordTimer.startText = Qt.formatTime(new Date(), "hh:mm:ss");
            }
            lastStatus = value;
        }
    }
    Mixxx.ControlProxy {
        id: cpuProxy

        group: "[App]"
        key: "audio_latency_usage"
    }
    Timer {
        id: recordTimer

        property int seconds: 0
        property string startText: ""

        interval: 1000
        repeat: true
        running: recordingStatus.value >= 2
        onTriggered: seconds += 1
    }
    Timer {
        interval: 10000
        repeat: true
        running: true
        triggeredOnStart: true
        onTriggered: clock.text = Qt.formatTime(new Date(), "hh:mm")
    }

    function toggle(proxy) {
        proxy.value = proxy.value > 0 ? 0 : 1;
    }

    // Waveform colors (CORES) and speed (VELOCIDADE) of both decks
    Mixxx.ControlProxy {
        id: waveformColorsProxy

        group: "[Skin]"
        key: "titan_waveform_colors"
    }
    Mixxx.ControlProxy {
        id: zoom1Proxy

        group: "[Channel1]"
        key: "waveform_zoom"
    }
    Mixxx.ControlProxy {
        id: zoom2Proxy

        group: "[Channel2]"
        key: "waveform_zoom"
    }
    // Speed 1 (slow, much of the track) to 10 (fast, much detail): the
    // inverse of the zoom. Both decks and the default zoom follow it.
    readonly property int waveformSpeed: 11 - Math.round(zoom1Proxy.value > 0 ? zoom1Proxy.value : Mixxx.Config.waveformDefaultZoom)
    function setWaveformSpeed(speed) {
        const zoom = 11 - Math.max(1, Math.min(10, speed));
        zoom1Proxy.value = zoom;
        zoom2Proxy.value = zoom;
        Mixxx.Config.waveformDefaultZoom = zoom;
    }


    // EXIBIR: panels and look
    SMenu {
        id: viewMenu

        SMenu {
            id: colorsMenu

            title: qsTr("Waveform colors")

            Instantiator {
                model: Theme.waveformPresets

                delegate: SMenuItem {
                    required property var modelData
                    required property int index

                    text: qsTr(modelData.name)
                    checkable: true
                    checked: Theme.waveformPreset.id === modelData.id
                    onTriggered: waveformColorsProxy.value = modelData.id
                }
                onObjectAdded: (index, object) => colorsMenu.insertSorted(index, object)
                onObjectRemoved: (index, object) => colorsMenu.removeItem(object)
            }
        }
        // Mixer and crossfader are one block: hidden and shown together
        SMenuItem {
            text: qsTr("Mixer and crossfader")
            checkable: true
            checked: showMixerProxy.value > 0
            onTriggered: root.toggle(showMixerProxy)
        }
        SMenuItem {
            text: qsTr("Track cover")
            checkable: true
            checked: showCoverProxy.value > 0
            onTriggered: root.toggle(showCoverProxy)
        }
        SMenuItem {
            text: qsTr("Tracks and length of the folder")
            checkable: true
            checked: showLibrarySummaryProxy.value > 0
            onTriggered: root.toggle(showLibrarySummaryProxy)
        }
        SMenuItem {
            text: qsTr("Mono bass while mixing")
            checkable: true
            checked: monoBassProxy.value > 0
            onTriggered: root.toggle(monoBassProxy)
        }
        SMenuItem {
            text: qsTr("Full screen library")
            checkable: true
            checked: libraryMaximizedProxy.value > 0
            onTriggered: root.toggle(libraryMaximizedProxy)
        }
        // Switch skins right away, without restarting
        SMenu {
            id: skinsMenu

            title: qsTr("Skin")

            Instantiator {
                model: Mixxx.Application.availableSkins()

                delegate: SMenuItem {
                    required property var modelData

                    text: modelData.displayName
                    checkable: true
                    checked: modelData.name === Mixxx.Application.currentSkin()
                    onTriggered: Mixxx.Application.switchSkin(modelData.name)
                }
                onObjectAdded: (index, object) => skinsMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => skinsMenu.removeItem(object)
            }
        }
        SMenu {
            id: scaleMenu

            title: qsTr("Interface size")

            Instantiator {
                model: [80, 90, 100, 110, 120, 130, 140, 150]

                delegate: SMenuItem {
                    required property var modelData

                    text: modelData + "%"
                    checkable: true
                    checked: Math.round(uiScaleProxy.value) === modelData
                    onTriggered: uiScaleProxy.value = modelData
                }
                onObjectAdded: (index, object) => scaleMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => scaleMenu.removeItem(object)
            }
        }
        // Language of the whole program, changed right away
        SMenu {
            id: languageMenu

            title: qsTr("Language")

            Instantiator {
                model: [
                    {locale: "pt_BR", name: "Português (Brasil)"},
                    {locale: "en_US", name: "English"},
                    {locale: "es_ES", name: "Español"}
                ]

                delegate: SMenuItem {
                    required property var modelData

                    text: modelData.name
                    checkable: true
                    checked: Mixxx.Application.language.slice(0, 2) === modelData.locale.slice(0, 2)
                    onTriggered: Mixxx.Application.setLanguage(modelData.locale)
                }
                onObjectAdded: (index, object) => languageMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => languageMenu.removeItem(object)
            }
        }
    }

    // DECKS: the deck tools of both decks
    SMenu {
        id: decksMenu

        Instantiator {
            model: 2

            delegate: SMenu {
                id: deckMenu

                required property int index
                readonly property string group: "[Channel" + (index + 1) + "]"

                title: qsTr("Deck %1").arg(index + 1)

                ControlMenuItem {
                    text: qsTr("Slip")
                    group: deckMenu.group
                    key: "slip_enabled"
                }
                ControlMenuItem {
                    text: qsTr("Quantize")
                    group: deckMenu.group
                    key: "quantize"
                }
                ControlMenuItem {
                    text: qsTr("Key lock")
                    group: deckMenu.group
                    key: "keylock"
                }
                ControlMenuItem {
                    text: qsTr("Reverse")
                    group: deckMenu.group
                    key: "reverse"
                }
                ControlMenuItem {
                    text: qsTr("Repeat track")
                    group: deckMenu.group
                    key: "repeat"
                }
                ControlMenuItem {
                    text: qsTr("Tap tempo")
                    group: deckMenu.group
                    key: "bpm_tap"
                    toggle: false
                }
                ControlMenuItem {
                    text: qsTr("Sync key")
                    group: deckMenu.group
                    key: "sync_key"
                    toggle: false
                }
                ControlMenuItem {
                    text: qsTr("Eject track")
                    group: deckMenu.group
                    key: "eject"
                    toggle: false
                }
            }
            onObjectAdded: (index, object) => decksMenu.insertMenu(index, object)
            onObjectRemoved: (index, object) => decksMenu.removeMenu(object)
        }
    }

    // BIBLIOTECA: library sections and Auto DJ
    SMenu {
        id: libraryMenu

        SMenuItem {
            text: qsTr("All tracks")
            onTriggered: Mixxx.Library.showFeature("MixxxLibraryFeature")
        }
        SMenuItem {
            text: qsTr("Auto DJ")
            onTriggered: Mixxx.Library.showAutoDJ()
        }
        SMenuItem {
            text: qsTr("Analyze")
            onTriggered: Mixxx.Library.showFeature("AnalysisFeature")
        }
        SMenuItem {
            text: qsTr("Computer files")
            onTriggered: Mixxx.Library.showFeature("BrowseFeature")
        }
        SMenuItem {
            text: qsTr("Playlists")
            onTriggered: Mixxx.Library.showFeature("PlaylistFeature")
        }
        SMenuItem {
            text: qsTr("Crates")
            onTriggered: Mixxx.Library.showFeature("CrateFeature")
        }
        SMenuItem {
            text: qsTr("History")
            onTriggered: Mixxx.Library.showFeature("SetlogFeature")
        }
        SMenuItem {
            text: qsTr("Export set history...")
            onTriggered: Mixxx.Library.exportSetHistory()
        }
        SMenuItem {
            text: qsTr("Track Radar")
            onTriggered: Mixxx.Library.showFeature("SmartCrateFeature")
        }
        SMenuItem {
            text: qsTr("Intelligent cues")
            checkable: true
            checked: Mixxx.Application.configFlag("[Controls]", "smart_cues", true)
            onTriggered: Mixxx.Application.setConfigFlag("[Controls]", "smart_cues", checked)
        }
        SMenuItem {
            text: qsTr("Smart Cue")
            checkable: true
            checked: Mixxx.Application.configFlag("[Controls]", "smart_cue", false)
            onTriggered: Mixxx.Application.setConfigFlag("[Controls]", "smart_cue", checked)
        }
        SMenuItem {
            text: qsTr("Merge duplicate tracks...")
            enabled: !Mixxx.Library.libraryScanActive
            onTriggered: Mixxx.Library.removeDuplicateTracks()
        }
        SMenuItem {
            text: qsTr("Convert folders to MP3 320 kbps...")
            enabled: !Mixxx.Library.libraryScanActive
            onTriggered: Mixxx.Library.convertFolderToMp3()
        }
        SMenuItem {
            text: qsTr("Back up")
            onTriggered: Mixxx.Library.createBackup()
        }
        SMenuItem {
            text: qsTr("Restore backup...")
            onTriggered: Mixxx.Library.restoreBackup()
        }
        // Color of the tracks that mix with the one playing (key, BPM and
        // energy), blue by default
        SMenu {
            id: compatibleColorMenu

            property string current: Mixxx.Application.compatibleTrackColor()

            title: qsTr("Color of matching tracks")

            Instantiator {
                model: [
                    {color: "#2e86ff", name: qsTr("Blue")},
                    {color: "#2ecc71", name: qsTr("Green")},
                    {color: "#9b59ff", name: qsTr("Purple")},
                    {color: "#ff8c1a", name: qsTr("Orange")},
                    {color: "#f5d90a", name: qsTr("Yellow")},
                    {color: "#ff4fa3", name: qsTr("Pink")},
                    {color: "#1fd1e0", name: qsTr("Cyan")},
                    {color: "#e74c3c", name: qsTr("Red")},
                    {color: "", name: qsTr("Off")}
                ]

                delegate: SMenuItem {
                    required property var modelData

                    text: modelData.name
                    checkable: true
                    checked: compatibleColorMenu.current === modelData.color
                    onTriggered: {
                        Mixxx.Application.setCompatibleTrackColor(modelData.color);
                        compatibleColorMenu.current = Mixxx.Application.compatibleTrackColor();
                    }
                }
                onObjectAdded: (index, object) => compatibleColorMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => compatibleColorMenu.removeItem(object)
            }
        }
        MenuSeparator {
            contentItem: Rectangle {
                implicitHeight: 1
                color: Theme.border
            }
        }
        ControlMenuItem {
            text: qsTr("Turn on Auto DJ")
            group: "[AutoDJ]"
            key: "enabled"
        }
        SMenuItem {
            text: qsTr("Scan for new music")
            enabled: !Mixxx.Library.libraryScanActive
            onTriggered: Mixxx.Library.rescanLibrary()
        }
    }

    // NÍVEIS: booth and headphone levels
    Popup {
        id: levelsPopup

        padding: Math.round(12 * root.s)
        background: Rectangle {
            color: Theme.menuBackground
            border.color: Theme.border
            radius: 4
        }

        RowLayout {
            spacing: Math.round(18 * root.s)

            LabeledKnob {
                group: "[Master]"
                key: "booth_gain"
                label: qsTr("BOOTH")
                bipolar: false
                knobSize: Math.round(30 * root.s)
            }
            LabeledKnob {
                group: "[Master]"
                key: "headGain"
                label: qsTr("PHONES")
                bipolar: false
                knobSize: Math.round(30 * root.s)
            }
        }
    }

    // Left
    RowLayout {
        anchors.left: parent.left
        anchors.leftMargin: Math.round(14 * root.s)
        anchors.verticalCenter: parent.verticalCenter
        height: root.buttonHeight
        spacing: Math.round(6 * root.s)

        PButton {
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round(26 * root.s)
            text: "⚙"
            fontSize: Math.round(12 * root.s)
            onClicked: Mixxx.PreferencesDialog.show()
        }
        PButton {
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round((recordingStatus.value > 0 ? 70 : 40) * root.s)
            group: "[Recording]"
            key: "toggle_recording"
            displayKey: "status"
            text: recordingStatus.value > 0
                    ? "● " + Math.floor(recordTimer.seconds / 3600) + ":" +
                      Math.floor(recordTimer.seconds % 3600 / 60).toString().padStart(2, "0") + ":" +
                      (recordTimer.seconds % 60).toString().padStart(2, "0")
                    : qsTr("REC")
            activeColor: Theme.warning
            activeTextColor: Theme.buttonActiveText
            fontSize: Math.round(10 * root.s)
        }
        // Shown from the start of the recording until REC is pressed again
        Text {
            renderType: Text.NativeRendering
            visible: recordingStatus.value > 0
            text: recordingStatus.value >= 2
                    ? qsTr("Recording since %1").arg(recordTimer.startText)
                    : qsTr("Preparing recording…")
            color: Theme.warning
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(11 * root.s)
            font.bold: true
        }
        // TRACK IDJ LIMITER do master e o VU RGB deitado
        ProLimiterControl {
            Layout.leftMargin: Math.round(4 * root.s)
            Layout.fillHeight: true
            s: root.s
            buttonHeight: root.buttonHeight
        }
        Item {
            Layout.preferredWidth: Math.round(8 * root.s)
        }
        MenuButton {
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round(70 * root.s)
            menu: viewMenu
            text: qsTr("VIEW ▾")
            fontSize: Math.round(10 * root.s)
        }
        MenuButton {
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round(66 * root.s)
            menu: decksMenu
            text: qsTr("DECKS ▾")
            fontSize: Math.round(10 * root.s)
        }
        MenuButton {
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round(92 * root.s)
            menu: libraryMenu
            text: qsTr("LIBRARY ▾")
            fontSize: Math.round(10 * root.s)
        }
        Item {
            Layout.preferredWidth: Math.round(8 * root.s)
        }
        // Interface size: 80% to 150% in steps of 10
        Text {
            renderType: Text.NativeRendering
            Layout.leftMargin: Math.round(6 * root.s)
            text: qsTr("SIZE")
            color: Theme.textDim
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(10 * root.s)
        }
        PButton {
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round(22 * root.s)
            text: "−"
            fontSize: Math.round(12 * root.s)
            onClicked: uiScaleProxy.value = Math.max(80, Math.round(uiScaleProxy.value / 10) * 10 - 10)
        }
        Text {
            renderType: Text.NativeRendering
            Layout.preferredWidth: Math.round(34 * root.s)
            horizontalAlignment: Text.AlignHCenter
            text: Math.round(uiScaleProxy.value) + "%"
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(12 * root.s)
            font.bold: true

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                ToolTip.visible: containsMouse
                ToolTip.text: qsTr("Click to return to 100%")
                hoverEnabled: true
                onClicked: uiScaleProxy.value = 100
            }
        }
        PButton {
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round(22 * root.s)
            text: "+"
            fontSize: Math.round(12 * root.s)
            onClicked: uiScaleProxy.value = Math.min(150, Math.round(uiScaleProxy.value / 10) * 10 + 10)
        }
        Text {
            renderType: Text.NativeRendering
            Layout.leftMargin: Math.round(6 * root.s)
            text: qsTr("SPEED")
            color: Theme.textDim
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(10 * root.s)
        }
        PButton {
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round(22 * root.s)
            text: "−"
            fontSize: Math.round(12 * root.s)
            onClicked: root.setWaveformSpeed(root.waveformSpeed - 1)
        }
        Text {
            renderType: Text.NativeRendering
            Layout.preferredWidth: Math.round(18 * root.s)
            horizontalAlignment: Text.AlignHCenter
            text: root.waveformSpeed
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(12 * root.s)
            font.bold: true
        }
        PButton {
            Layout.fillHeight: true
            Layout.preferredWidth: Math.round(22 * root.s)
            text: "+"
            fontSize: Math.round(12 * root.s)
            onClicked: root.setWaveformSpeed(root.waveformSpeed + 1)
        }
    }

    // Skin name
    Row {
        id: logoRow

        anchors.centerIn: parent
        spacing: Math.round(6 * root.s)

        // Logo TRACK IDJ (BLOCK) no meio da barra, em uma cor so. A imagem e lida ja
        // no tamanho da tela: fica nitida. O tamanho vem da janela: igual em todas as skins
        Image {
            anchors.verticalCenter: parent.verticalCenter
            height: Math.round(18 * Math.max(0.6, Math.min(Window.width / 1920, Window.height / 1054)))
            width: Math.round(height * 6.31)
            source: "images/trackidj_logo_block.png"
            sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
            fillMode: Image.PreserveAspectFit
            smooth: true
        }
    }

    // Mix assistant (auto crossfader to the phrase, bass clash), right of
    // the logo
    MixAssistant {
        anchors.left: logoRow.right
        anchors.leftMargin: Math.round(18 * root.s)
        anchors.verticalCenter: parent.verticalCenter
        s: root.s
        buttonHeight: root.buttonHeight
    }

    // Right
    RowLayout {
        anchors.right: parent.right
        anchors.rightMargin: Math.round(14 * root.s)
        anchors.verticalCenter: parent.verticalCenter
        height: Math.round(26 * root.s)
        spacing: Math.round(8 * root.s)

        Text {
            renderType: Text.NativeRendering
            text: qsTr("CPU")
            color: Theme.textDim
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(10 * root.s)
        }
        Rectangle {
            Layout.preferredWidth: Math.round(42 * root.s)
            Layout.preferredHeight: Math.round(5 * root.s)
            color: Theme.chromeDark
            border.color: Theme.border

            Rectangle {
                height: parent.height
                width: parent.width * Math.max(0, Math.min(1, cpuProxy.parameter))
                color: cpuProxy.parameter > 0.8 ? Theme.warning : Theme.playOn
            }
        }
        MenuButton {
            id: levelsButton

            Layout.preferredHeight: root.buttonHeight
            Layout.preferredWidth: Math.round(64 * root.s)
            Layout.leftMargin: Math.round(8 * root.s)
            // Not a menu: opens the levels popup
            menu: viewMenu
            checked: levelsPopup.visible
            text: qsTr("LEVELS ▾")
            fontSize: Math.round(10 * root.s)
            onClicked: {
                viewMenu.close();
                levelsPopup.x = levelsButton.mapToItem(root, 0, 0).x + levelsButton.width - levelsPopup.width;
                levelsPopup.y = root.height + 2;
                levelsPopup.open();
            }
        }
        Text {
            renderType: Text.NativeRendering
            text: qsTr("Master")
            color: Theme.textDim
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(10 * root.s)
        }
        PKnob {
            Layout.preferredWidth: Math.round(24 * root.s)
            Layout.preferredHeight: Math.round(24 * root.s)
            group: "[Master]"
            key: "gain"
            resetParameter: 1.0
        }
        PVuMeter {
            Layout.preferredWidth: Math.round(70 * root.s)
            Layout.preferredHeight: Math.round(8 * root.s)
            group: "[Main]"
            horizontal: true
            segments: 20
        }
        // CLIP: acende quando o som da master ou de um deck passa do limite
        // (o limitador segura o pico, mas e hora de baixar o ganho).
        // PROTECAO: o app esta aliviando o processador apos uma falha de audio
        Rectangle {
            id: clipBadge

            readonly property bool clipping: mainPeak.value > 0 || deck1Peak.value > 0 || deck2Peak.value > 0
            readonly property bool protecting: protectionProxy.value > 0

            Layout.preferredWidth: Math.round((protecting ? 62 : 30) * root.s)
            Layout.preferredHeight: Math.round(14 * root.s)
            radius: Math.round(2 * root.s)
            color: clipping ? Theme.warning : (protecting ? Theme.vuYellow : "transparent")
            border.width: 1
            border.color: clipping ? Theme.warning : (protecting ? Theme.vuYellow : Theme.textDim)

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: clipBadge.protecting && !clipBadge.clipping ? qsTr("PROTECTION") : qsTr("CLIP")
                color: clipBadge.clipping || clipBadge.protecting ? "black" : Theme.textDim
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(9 * root.s)
                font.bold: true
            }
            Mixxx.ControlProxy {
                id: mainPeak

                group: "[Main]"
                key: "peak_indicator"
            }
            Mixxx.ControlProxy {
                id: deck1Peak

                group: "[Channel1]"
                key: "peak_indicator"
            }
            Mixxx.ControlProxy {
                id: deck2Peak

                group: "[Channel2]"
                key: "peak_indicator"
            }
            Mixxx.ControlProxy {
                id: protectionProxy

                group: "[App]"
                key: "audio_protection"
            }
        }
        Text {
            renderType: Text.NativeRendering
            id: clock

            Layout.leftMargin: Math.round(6 * root.s)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(13 * root.s)
        }
    }
}
