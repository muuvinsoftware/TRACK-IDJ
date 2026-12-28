import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Controls"
import "Flx" as Flx
import "Prep" as Prep
import "Theme"

// Barra de menu igual a das outras skins do TRACK IDJ: relogio com a carga do
// processador, VIEW, LIBRARY, FX, REC e SMART MIX; a direita o nivel do
// Master, fones, ajuda, preferencias, tela cheia e bateria. Sem o logo.
Rectangle {
    id: root

    property real s: 1
    // SMART MIX (res/qml/SmartMix.qml), desenhado por esta barra
    property var smartMix: null

    signal preparationPressed
    // Comandos do menu do aplicativo (sobre, roda de tons, tela cheia)
    property var menuCommands: null

    readonly property int buttonHeight: Math.round(22 * root.s)

    color: Theme.topBar

    // Layout choices, persisted by SkinControls
    Mixxx.ControlProxy {
        id: showWavesProxy

        group: "[Skin]"
        key: "flx4p_show_waves"
    }
    Mixxx.ControlProxy {
        id: libraryMaximizedProxy

        group: "[Skin]"
        key: "djpros_library_maximized"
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
        interval: 1000
        repeat: true
        running: true
        triggeredOnStart: true
        onTriggered: clock.text = Qt.formatDateTime(new Date(), "dd/MM/yyyy   hh:mm")
    }

    function toggle(proxy) {
        proxy.value = proxy.value > 0 ? 0 : 1;
    }

    // Waveform colors (CORES) and speed (VELOCIDADE) of both decks
    Mixxx.ControlProxy {
        id: waveformColorsProxy

        group: "[Skin]"
        key: "core_waveform_colors"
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
        SMenuItem {
            text: qsTr("Waveforms and beat grid")
            checkable: true
            checked: showWavesProxy.value > 0
            onTriggered: root.toggle(showWavesProxy)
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
                    required property int index

                    text: modelData.displayName
                    checkable: true
                    checked: modelData.name === Mixxx.Application.currentSkin()
                    onTriggered: Mixxx.Application.switchSkin(modelData.name)
                }
                onObjectAdded: (index, object) => skinsMenu.insertSorted(index, object)
                onObjectRemoved: (index, object) => skinsMenu.removeItem(object)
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
                    required property int index

                    text: modelData.name
                    checkable: true
                    checked: Mixxx.Application.language.slice(0, 2) === modelData.locale.slice(0, 2)
                    onTriggered: Mixxx.Application.setLanguage(modelData.locale)
                }
                onObjectAdded: (index, object) => languageMenu.insertSorted(index, object)
                onObjectRemoved: (index, object) => languageMenu.removeItem(object)
            }
        }
        // DECKS: the deck tools of both decks
        SMenu {
            id: decksMenu

            title: qsTr("Decks")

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
            text: qsTr("Track Radar")
            onTriggered: Mixxx.Library.showFeature("SmartCrateFeature")
        }
        SMenuItem {
            text: qsTr("Export set history...")
            onTriggered: Mixxx.Library.exportSetHistory()
        }
        SMenuItem {
            text: qsTr("Merge duplicate tracks...")
            enabled: !Mixxx.Library.libraryScanActive
            onTriggered: Mixxx.Library.removeDuplicateTracks()
        }
        SMenuItem {
            text: qsTr("Create backup")
            onTriggered: Mixxx.Library.createBackup()
        }
        SMenuItem {
            text: qsTr("Restore backup...")
            onTriggered: Mixxx.Library.restoreBackup()
        }
        // Hot cues placed at the parts of the phrase map when a track
        // without hot cues is analyzed (rekordbox: Intelligent Cue Creation)
        SMenuItem {
            text: qsTr("Intelligent cues")
            checkable: true
            checked: Mixxx.Application.configFlag("[Controls]", "smart_cues", true)
            onTriggered: Mixxx.Application.setConfigFlag("[Controls]", "smart_cues", checked)
        }
        // The hot cue pressed becomes the main cue (rekordbox: Smart Cue)
        SMenuItem {
            text: qsTr("Smart Cue")
            checkable: true
            checked: Mixxx.Application.configFlag("[Controls]", "smart_cue", false)
            onTriggered: Mixxx.Application.setConfigFlag("[Controls]", "smart_cue", checked)
        }
        // Color of the tracks that mix with the one playing (key, BPM and
        // energy), blue by default
        SMenu {
            id: compatibleColorMenu

            property string current: Mixxx.Application.compatibleTrackColor()

            title: qsTr("Color of matching tracks")

            Instantiator {
                model: [
                    {color: "#2e86ff", name: "Blue"},
                    {color: "#2ecc71", name: "Green"},
                    {color: "#9b59ff", name: "Purple"},
                    {color: "#ff8c1a", name: "Orange"},
                    {color: "#f5d90a", name: "Yellow"},
                    {color: "#ff4fa3", name: "Pink"},
                    {color: "#1fd1e0", name: "Cyan"},
                    {color: "#e74c3c", name: "Red"},
                    {color: "", name: "Off"}
                ]

                delegate: SMenuItem {
                    required property var modelData
                    required property int index

                    text: qsTr(modelData.name)
                    checkable: true
                    checked: compatibleColorMenu.current === modelData.color
                    onTriggered: {
                        Mixxx.Application.setCompatibleTrackColor(modelData.color);
                        compatibleColorMenu.current = Mixxx.Application.compatibleTrackColor();
                    }
                }
                onObjectAdded: (index, object) => compatibleColorMenu.insertSorted(index, object)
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
            text: qsTr("Enable Auto DJ")
            group: "[AutoDJ]"
            key: "enabled"
        }
        SMenuItem {
            text: qsTr("Scan for new tracks")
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
            radius: 0
        }

        RowLayout {
            spacing: Math.round(18 * root.s)

            LabeledKnob {
                group: "[Master]"
                key: "booth_gain"
                label: "BOOTH"
                bipolar: false
                knobSize: Math.round(30 * root.s)
            }
            LabeledKnob {
                group: "[Master]"
                key: "headGain"
                label: "PHONES"
                bipolar: false
                knobSize: Math.round(30 * root.s)
            }
        }
    }

    // Expansoes: tamanho da interface e velocidade das waveforms
    Popup {
        id: expansionsPopup

        padding: Math.round(12 * root.s)
        background: Rectangle {
            color: Theme.menuBackground
            border.color: Theme.border
            radius: 0
        }

        GridLayout {
            columns: 4
            rowSpacing: Math.round(8 * root.s)
            columnSpacing: Math.round(6 * root.s)

            Text {
                renderType: Text.NativeRendering
                text: qsTr("Waveform speed")
                color: Theme.textDim
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(12 * root.s)
            }
            PButton {
                Layout.preferredWidth: Math.round(24 * root.s)
                Layout.preferredHeight: Math.round(22 * root.s)
                text: "−"
                fontSize: Math.round(12 * root.s)
                onClicked: root.setWaveformSpeed(root.waveformSpeed - 1)
            }
            Text {
                renderType: Text.NativeRendering
                Layout.preferredWidth: Math.round(40 * root.s)
                horizontalAlignment: Text.AlignHCenter
                text: root.waveformSpeed
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(12 * root.s)
            }
            PButton {
                Layout.preferredWidth: Math.round(24 * root.s)
                Layout.preferredHeight: Math.round(22 * root.s)
                text: "+"
                fontSize: Math.round(12 * root.s)
                onClicked: root.setWaveformSpeed(root.waveformSpeed + 1)
            }
        }
    }
    // Ajuda
    SMenu {
        id: helpMenu

        SMenuItem {
            text: qsTr("Key wheel (Camelot)")
            enabled: root.menuCommands !== null
            onTriggered: root.menuCommands.showKeywheel()
        }
        SMenuItem {
            text: qsTr("Full screen")
            enabled: root.menuCommands !== null
            onTriggered: root.menuCommands.toggleFullScreen()
        }
        SMenuItem {
            text: qsTr("About TRACK IDJ")
            enabled: root.menuCommands !== null
            onTriggered: root.menuCommands.showAbout()
        }
    }
    // FX: efeito 1 nos dois decks (BEAT FX da FLX4)
    Mixxx.ControlProxy {
        id: fx1Deck1

        group: "[EffectRack1_EffectUnit1]"
        key: "group_[Channel1]_enable"
    }
    Mixxx.ControlProxy {
        id: fx1Deck2

        group: "[EffectRack1_EffectUnit1]"
        key: "group_[Channel2]_enable"
    }
    Mixxx.ControlProxy {
        id: showSamplerProxy

        group: "[Skin]"
        key: "djpros_show_sampler"
    }

    // Todas as teclas da barra: o mesmo tamanho, a mesma forma e o mesmo
    // espaco; acesas, a moldura laranja da controladora
    component BarKey: Prep.PTecla {
        height: Math.round(29 * root.s)
        tam: 11.5
        u: root.s * 1.047
        width: Math.round(100 * root.s)
    }

    // ---------------- esquerda ----------------
    // Data e horario com a carga do processador (barra verde) embaixo
    Item {
        id: clockBox

        width: Math.round(128 * root.s)
        height: parent.height

        Text {
            renderType: Text.NativeRendering
            id: clock

            anchors.horizontalCenter: parent.horizontalCenter
            y: Math.round(7 * root.s)
            color: "#d6d6d6"
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(14 * root.s)
        }
        Rectangle {
            y: Math.round(31 * root.s)
            width: parent.width
            height: Math.max(2, Math.round(3 * root.s))
            color: "#111111"

            Rectangle {
                height: parent.height
                width: parent.width * Math.max(0.08, Math.min(1, cpuProxy.parameter))
                color: cpuProxy.parameter > 0.8 ? "#e5302f" : "#2ecc40"
            }
        }
    }
    Row {
        x: clockBox.width + Math.round(10 * root.s)
        anchors.verticalCenter: parent.verticalCenter
        spacing: Math.round(4 * root.s)

        // VIEW: cores, skins, tamanho, idioma e decks
        BarKey {
            id: viewKey

            text: "VIEW ▾"
            on: viewMenu.visible
            onClicked: viewMenu.popup(viewKey, 0, viewKey.height + 2)
        }
        // LIBRARY: pastas, varredura, analise, backup e ferramentas
        BarKey {
            id: libraryKey

            text: "LIBRARY ▾"
            on: libraryMenu.visible
            onClicked: libraryMenu.popup(libraryKey, 0, libraryKey.height + 2)
        }
        // FX: o efeito 1 nos dois decks (BEAT FX da FLX4)
        BarKey {
            text: "FX"
            on: fx1Deck1.value > 0 || fx1Deck2.value > 0
            onClicked: {
                const liga = !(fx1Deck1.value > 0 || fx1Deck2.value > 0);
                fx1Deck1.value = liga ? 1 : 0;
                fx1Deck2.value = liga ? 1 : 0;
            }
        }
        // REC: grava o set; gravando, fica vermelha com o tempo decorrido
        BarKey {
            id: recKey

            readonly property bool recording: recordingStatus.value >= 2
            readonly property bool waiting: recordingStatus.value > 0 && !recording
            readonly property string elapsed: {
                const t = recordTimer.seconds;
                return Math.floor(t / 3600) + ":"
                        + Math.floor(t % 3600 / 60).toString().padStart(2, "0") + ":"
                        + (t % 60).toString().padStart(2, "0");
            }

            corAcesa: "#ffc9c4"
            moldura: "#ff5a50"
            on: recording || waiting
            onClicked: toggleRecordingProxy.value = 1
            pisca: recording || waiting
            ponto: true
            text: recording ? elapsed : "REC"

            Mixxx.ControlProxy {
                id: toggleRecordingProxy

                group: "[Recording]"
                key: "toggle_recording"
            }
        }
        // SMART MIX: o painel e o aviso vem de res/qml/SmartMix.qml
        BarKey {
            corAcesa: root.smartMix && root.smartMix.saving ? "#ffc9c4" : "#ffcb94"
            moldura: root.smartMix && root.smartMix.saving ? "#ff5a50" : "#f39a45"
            on: root.smartMix !== null && (root.smartMix.open || root.smartMix.saving)
            onClicked: root.smartMix.pressKey()
            text: root.smartMix ? root.smartMix.keyLabel : "SMART MIX"
            visible: root.smartMix !== null && root.smartMix.assistant.available
        }
        // PREPARATION: a tela para preparar as musicas
        BarKey {
            on: Mixxx.Preparation.open
            onClicked: root.preparationPressed()
            text: "PREPARATION"
        }
    }

    // ---------------- centro ----------------
    // Logo TRACK IDJ (BLOCK) no meio da barra, em uma cor so. A imagem e lida ja
    // no tamanho da tela: fica nitida. O tamanho vem da janela: igual em todas as skins
    Image {
        anchors.centerIn: parent
        height: Math.round(18 * Math.max(0.6, Math.min(Window.width / 1920, Window.height / 1054)))
        width: Math.round(height * 6.31)
        source: "images/trackidj_logo_block.png"
        sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
        fillMode: Image.PreserveAspectFit
        smooth: true
    }

    // ---------------- direita ----------------
    Row {
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: Math.round(10 * root.s)

        Text {
            renderType: Text.NativeRendering
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Master")
            color: "#9a9a9a"
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(12 * root.s)
        }
        // O nivel da master (o volume da master e fisico na FLX4)
        Flx.MasterVu {
            anchors.verticalCenter: parent.verticalCenter
            s: root.s
        }
        // Meia lua: niveis de booth e fone
        Item {
            id: levelsButton


            anchors.verticalCenter: parent.verticalCenter
            width: Math.round(20 * root.s)
            height: Math.round(26 * root.s)

            OnyxIcon {
                x: 0
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(20 * root.s)
                height: width
                name: "moon"
                color: levelsPopup.visible ? Theme.accentLight : "#d6d6d6"
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    levelsPopup.x = levelsButton.mapToItem(root, 0, 0).x + levelsButton.width - levelsPopup.width;
                    levelsPopup.y = root.height + 2;
                    levelsPopup.open();
                }
            }
        }
        Item {
            id: helpKey

            visible: true

            anchors.verticalCenter: parent.verticalCenter
            width: helpRow.width
            height: Math.round(26 * root.s)

            Row {
                id: helpRow

                anchors.verticalCenter: parent.verticalCenter
                spacing: Math.round(4 * root.s)

                Text {
                    renderType: Text.NativeRendering
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Help")
                    color: helpMenu.visible ? Theme.accentLight : "#d6d6d6"
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(13 * root.s)
                }
                OnyxIcon {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(12 * root.s)
                    height: width
                    name: "caret"
                    color: "#bdbdbd"
                }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: helpMenu.popup(helpKey, 0, helpKey.height + 6)
            }
        }
        // Engrenagem: preferencias (Ctrl+P)
        Item {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.round(24 * root.s)
            height: Math.round(24 * root.s)

            OnyxIcon {
                anchors.centerIn: parent
                width: Math.round(20 * root.s)
                height: width
                name: "gear"
                color: "#d6d6d6"
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: Mixxx.PreferencesDialog.show()
            }
        }
        // Tela cheia
        Item {
            anchors.verticalCenter: parent.verticalCenter
            width: userRow.width
            height: Math.round(26 * root.s)

            Row {
                id: userRow

                anchors.verticalCenter: parent.verticalCenter
                spacing: Math.round(5 * root.s)

                OnyxIcon {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(22 * root.s)
                    height: width
                    name: "user"
                    color: "#d6d6d6"
                    stroke: 1.8
                }
                OnyxIcon {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(12 * root.s)
                    height: width
                    name: "caret"
                    color: "#bdbdbd"
                }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (root.menuCommands) {
                        root.menuCommands.toggleFullScreen();
                    }
                }
            }
        }
        // Bateria do notebook (some num computador sem bateria)
        Row {
            visible: Mixxx.Battery.isBatteryAvailable
            anchors.verticalCenter: parent.verticalCenter
            spacing: Math.round(6 * root.s)

            Item {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(22 * root.s)
                height: Math.round(22 * root.s)

                OnyxIcon {
                    anchors.fill: parent
                    name: "battery"
                    color: "#d6d6d6"
                }
                // Carga dentro da bateria
                Rectangle {
                    x: parent.width * 0.12 + 2
                    y: parent.height * 0.32 + 2
                    width: Math.max(0, (parent.width * 0.66 - 4) * Math.max(0, Math.min(100, Mixxx.Battery.percentage)) / 100)
                    height: parent.height * 0.36 - 4
                    color: Mixxx.Battery.percentage < 15 && !Mixxx.Battery.isCharging ? "#e5302f" : "#d6d6d6"
                }
            }
            Text {
                renderType: Text.NativeRendering
                anchors.verticalCenter: parent.verticalCenter
                text: Math.round(Mixxx.Battery.percentage) + "%"
                color: "#d6d6d6"
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(14 * root.s)
            }
        }
        // Em tela cheia nao ha barra de titulo: minimizar e fechar ficam aqui
        Row {
            visible: root.menuCommands !== null && root.menuCommands.fullScreen
            anchors.verticalCenter: parent.verticalCenter

            Repeater {
                model: ["\u2013", "\u00d7"]

                Rectangle {
                    id: windowKey

                    required property int index
                    required property string modelData

                    width: Math.round(32 * root.s)
                    height: Math.round(26 * root.s)
                    color: windowMouse.containsMouse ? (index === 1 ? "#c42b1c" : Theme.buttonHover) : "transparent"

                    Text {
                        anchors.centerIn: parent
                        renderType: Text.NativeRendering
                        text: windowKey.modelData
                        color: "#d6d6d6"
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(18 * root.s)
                    }
                    MouseArea {
                        id: windowMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: {
                            const window = root.menuCommands.applicationWindow;
                            if (windowKey.index === 0)
                                window.showMinimized();
                            else
                                window.close();
                        }
                    }
                }
            }
        }
    }
}
