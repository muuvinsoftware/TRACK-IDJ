import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Controls"
import "Theme"

// Barra superior da TRACK IDJ ONYX, no desenho da referencia. Esquerda: relogio
// com a carga do processador embaixo (verde), cores das waveforms (sol),
// "Horizontal" (menu EXIBIR), escudo (menu BIBLIOTECA), REC, FX (efeito 1
// nos dois decks) e biblioteca em tela cheia. Centro: logo TRACK IDJ. Direita:
// Master com o volume e o medidor, meia lua (niveis de booth e fone),
// Expansoes (tamanho da interface e velocidade das waveforms), Ajuda,
// engrenagem (preferencias), tela cheia e a bateria do notebook.
Rectangle {
    id: root

    property real s: 1
    // Comandos do menu do aplicativo (sobre, roda de tons, tela cheia)
    property var menuCommands: null

    readonly property int buttonHeight: Math.round(22 * root.s)

    color: Theme.topBar

    // Layout choices, persisted by SkinControls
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
            text: qsTr("Convert folders to MP3 320 kbps...")
            enabled: !Mixxx.Library.libraryScanActive
            onTriggered: Mixxx.Library.convertFolderToMp3()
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

                    text: qsTr(modelData.name)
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
                text: qsTr("Size")
                color: Theme.textDim
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(12 * root.s)
            }
            PButton {
                Layout.preferredWidth: Math.round(24 * root.s)
                Layout.preferredHeight: Math.round(22 * root.s)
                text: "−"
                fontSize: Math.round(12 * root.s)
                onClicked: uiScaleProxy.value = Math.max(80, Math.round(uiScaleProxy.value / 10) * 10 - 10)
            }
            Text {
                renderType: Text.NativeRendering
                Layout.preferredWidth: Math.round(40 * root.s)
                horizontalAlignment: Text.AlignHCenter
                text: Math.round(uiScaleProxy.value) + "%"
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(12 * root.s)

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: uiScaleProxy.value = 100
                }
            }
            PButton {
                Layout.preferredWidth: Math.round(24 * root.s)
                Layout.preferredHeight: Math.round(22 * root.s)
                text: "+"
                fontSize: Math.round(12 * root.s)
                onClicked: uiScaleProxy.value = Math.min(150, Math.round(uiScaleProxy.value / 10) * 10 + 10)
            }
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

    // Caixa preta da barra (texto ou icone), como a referencia
    component BarKey: Rectangle {
        id: barKey

        property string text: ""
        property string icon: ""
        property bool lit: false
        property bool dim: false
        property bool caret: false
        property int textSize: 13
        signal clicked

        height: Math.round(23 * root.s)
        radius: 0
        color: lit ? Theme.accent : (barMouse.pressed ? "#303030" : (barMouse.containsMouse ? Theme.buttonHover : Theme.button))

        Row {
            anchors.centerIn: parent
            spacing: Math.round(6 * root.s)

            OnyxIcon {
                visible: barKey.icon !== ""
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(18 * root.s)
                height: width
                name: barKey.icon
                color: barKey.dim ? "#5a5a5a" : "#d6d6d6"
            }
            Text {
                renderType: Text.NativeRendering
                visible: barKey.text !== ""
                anchors.verticalCenter: parent.verticalCenter
                text: barKey.text
                color: barKey.lit ? "#ffffff" : (barKey.dim ? "#6a6a6a" : "#d6d6d6")
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(barKey.textSize * root.s)
            }
            OnyxIcon {
                visible: barKey.caret
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(14 * root.s)
                height: width
                name: "caret"
                color: "#bdbdbd"
            }
        }
        MouseArea {
            id: barMouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: barKey.clicked()
        }
    }

    // ---------------- esquerda ----------------
    // Relogio com a carga do processador (barra verde) embaixo
    Item {
        id: clockBox

        x: Math.round(10 * root.s)
        width: Math.round(40 * root.s)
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
        x: Math.round(60 * root.s)
        anchors.verticalCenter: parent.verticalCenter
        spacing: Math.round(3 * root.s)

        // VIEW: cores, skins, tamanho, idioma e decks
        BarKey {
            id: viewKey

            width: Math.round(58 * root.s)
            text: "VIEW"
            textSize: 11
            caret: true
            lit: viewMenu.visible
            onClicked: viewMenu.popup(viewKey, 0, viewKey.height + 2)
        }
        // LIBRARY: pastas, varredura, analise, backup e ferramentas
        BarKey {
            id: libraryKey

            width: Math.round(76 * root.s)
            text: "LIBRARY"
            textSize: 11
            caret: true
            lit: libraryMenu.visible
            onClicked: libraryMenu.popup(libraryKey, 0, libraryKey.height + 2)
        }
        // FX: o efeito 1 nos dois decks (BEAT FX da FLX4)
        BarKey {
            width: Math.round(30 * root.s)
            text: "FX"
            textSize: 11
            lit: fx1Deck1.value > 0 || fx1Deck2.value > 0
            onClicked: {
                const on = !(fx1Deck1.value > 0 || fx1Deck2.value > 0);
                fx1Deck1.value = on ? 1 : 0;
                fx1Deck2.value = on ? 1 : 0;
            }
        }
        // REC: grava o set; gravando, fica vermelho com o tempo decorrido
        Rectangle {
            id: recKey

            readonly property bool recording: recordingStatus.value >= 2
            readonly property bool waiting: recordingStatus.value > 0 && !recording
            readonly property string elapsed: {
                const t = recordTimer.seconds;
                return Math.floor(t / 3600) + ":"
                        + Math.floor(t % 3600 / 60).toString().padStart(2, "0") + ":"
                        + (t % 60).toString().padStart(2, "0");
            }

            // Largura fixa: a barra nao pula ao comecar a gravar
            width: Math.round(92 * root.s)
            height: Math.round(23 * root.s)
            radius: 0
            color: recording ? "#b3201f"
                    : (recMouse.pressed ? "#303030" : (recMouse.containsMouse ? Theme.buttonHover : Theme.button))
            border.width: waiting ? 1 : 0
            border.color: "#e5302f"

            Row {
                anchors.centerIn: parent
                spacing: Math.round(6 * root.s)

                Rectangle {
                    id: recDot

                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(8 * root.s)
                    height: width
                    radius: width / 2
                    color: recKey.recording ? "#ffffff" : "#e5302f"
                    antialiasing: true

                    SequentialAnimation on opacity {
                        running: recKey.recording || recKey.waiting
                        loops: Animation.Infinite
                        alwaysRunToEnd: true
                        NumberAnimation { to: 0.25; duration: 500 }
                        NumberAnimation { to: 1.0; duration: 500 }
                    }
                }
                Text {
                    renderType: Text.NativeRendering
                    anchors.verticalCenter: parent.verticalCenter
                    text: recKey.recording ? recKey.elapsed : "REC"
                    color: recKey.recording ? "#ffffff" : "#d6d6d6"
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(11 * root.s)
                    font.weight: recKey.recording ? Font.DemiBold : Font.Normal
                    font.features: { "tnum": 1 }
                }
            }
            MouseArea {
                id: recMouse

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: toggleRecordingProxy.value = 1
            }
            Mixxx.ControlProxy {
                id: toggleRecordingProxy

                group: "[Recording]"
                key: "toggle_recording"
            }
        }
    }

    // Marcador sem largura depois da grade: a tecla SMART MIX
    // (res/qml/SmartMix.qml) procura o texto "FULL LIST" e se encaixa logo
    // depois dele. Posicao fixa: a soma das teclas da esquerda.
    Item {
        readonly property string text: "FULL LIST"

        x: Math.round((60 + 58 + 3 + 76 + 3 + 30 + 3 + 92) * root.s)
        y: (parent.height - height) / 2
        width: 0
        height: Math.round(23 * root.s)
    }

    // ---------------- centro: logo TRACK IDJ ----------------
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
        anchors.rightMargin: Math.round(14 * root.s)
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
        // Medidor da master em tracos (arraste para mudar o volume)
        Item {
            anchors.verticalCenter: parent.verticalCenter
            // The width of the marks: what comes next never sits on them
            width: mainVuMarks.width
            height: Math.round(12 * root.s)

            Mixxx.ControlProxy {
                id: mainVu

                group: "[Main]"
                key: "vu_meter"
            }
            Mixxx.ControlProxy {
                id: masterGain

                group: "[Master]"
                key: "gain"
            }
            Row {
                id: mainVuMarks

                height: parent.height
                spacing: Math.max(1, Math.round(2 * root.s))

                Repeater {
                    model: 26

                    Rectangle {
                        required property int index
                        readonly property real level: (index + 1) / 26

                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(1, Math.round(1.8 * root.s))
                        height: parent.height
                        color: mainVu.value >= level - 0.0001
                                ? Theme.vuColor(level)
                                : "#3a3a3a"
                    }
                }
            }
            // So mostra o nivel (o volume da master e fisico na FLX4)
            Rectangle {
                visible: false
                x: parent.width * Math.max(0, Math.min(1, masterGain.parameter)) - 1
                width: 2
                height: parent.height
                color: "#ffffff"
                opacity: 0.8
            }
            MouseArea {
                enabled: false
                anchors.fill: parent
                cursorShape: Qt.SizeHorCursor
                onPressed: mouse => masterGain.parameter = Math.max(0, Math.min(1, mouse.x / width))
                onPositionChanged: mouse => masterGain.parameter = Math.max(0, Math.min(1, mouse.x / width))
                onDoubleClicked: masterGain.value = 1
            }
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
    }
}
