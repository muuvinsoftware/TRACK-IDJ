import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Window
import "../../qml" as Skin
import "Deck" as Deck
import "Flx" as Flx
import "Library" as Library
import "Theme"
import "Waveforms" as Waveforms

// FLEX 4 - PIONEER DJ: a propria DDJ-FLX4 na tela, com o desenho aprovado
// . De cima para baixo: a barra de menu, os decks (com a
// musica inteira e os botoes do beatgrid), as duas waveforms e a controladora, que ocupa todo o resto da tela. A
// biblioteca abre no lugar dela com BROWSE, SHIFT + LOAD 2 ou a tecla LIBRARY,
// e fecha quando uma musica entra num deck. O menu e a biblioteca sao os mesmos
// das outras skins.
Rectangle {
    id: root

    required property ApplicationWindow applicationWindow

    readonly property real s: Math.max(0.6, Math.min(4, Math.min(height / 1054, width / 1920)))
    readonly property bool wavesOn: wavesProxy.value > 0
    readonly property bool libraryMaximized: libraryMaximizedProxy.value > 0
    // A tela PREPARATION no lugar dos decks, da controladora e da biblioteca
    readonly property bool preparing: Mixxx.Preparation.open

    function dp(size) {
        return Math.round(size * s);
    }
    function toggle(proxy) {
        proxy.value = proxy.value > 0 ? 0 : 1;
    }

    function openLibrary() {
        if (libraryMaximized || preparing)
            return;
        libraryMaximizedProxy.value = 1;
        tracksFocus.restart();
    }

    // Aberta, a biblioteca comeca nas musicas da ultima pasta. O BROWSE da
    // controladora tambem manda o foco para as pastas, e girar ele trocaria a
    // pasta: por isso o foco vai para as musicas logo depois
    onLibraryMaximizedChanged: tracksFocus.restart()

    Timer {
        id: tracksFocus

        interval: 40
        onTriggered: focusedWidget.value = 3
    }

    color: "#0b0b0b"

    // Musica nova num deck: a controladora volta para a tela
    Repeater {
        model: 2

        Item {
            id: loadWatcher

            required property int index
            // Guardado aqui: solto, o objeto some e o aviso nunca chega
            readonly property var player: Mixxx.PlayerManager.getPlayer("[Channel" + (index + 1) + "]")

            Connections {
                target: loadWatcher.player

                function onTrackLoaded() {
                    libraryMaximizedProxy.value = 0;
                }
            }
        }
    }

    // Tambem quando a musica vai para um pad do SAMPLER
    Repeater {
        model: 16

        Item {
            required property int index

            Mixxx.ControlProxy {
                group: "[Sampler" + (index + 1) + "]"
                key: "track_loaded"
                onValueChanged: if (value > 0) libraryMaximizedProxy.value = 0
            }
        }
    }

    Mixxx.ControlProxy { id: libraryMaximizedProxy; group: "[Skin]"; key: "djpros_library_maximized" }
    Mixxx.ControlProxy { id: wavesProxy; group: "[Skin]"; key: "flx4p_show_waves" }
    Mixxx.ControlProxy { id: waveformColorsProxy; group: "[Skin]"; key: "core_waveform_colors" }
    Mixxx.ControlProxy { id: focusedWidget; group: "[Library]"; key: "focused_widget" }
    Mixxx.ControlProxy { id: libraryUp; group: "[Library]"; key: "MoveUp" }
    Mixxx.ControlProxy { id: libraryDown; group: "[Library]"; key: "MoveDown" }
    Mixxx.ControlProxy { id: smartMixOpen; group: "[MixAssistant]"; key: "open" }
    // Teclas com SHIFT da controladora que mexem na janela
    Mixxx.ControlProxy { group: "[Flx4]"; key: "browse"; onValueChanged: if (value > 0) root.openLibrary() }
    Mixxx.ControlProxy { group: "[Flx4]"; key: "view"; onValueChanged: if (value > 0) root.toggle(libraryMaximizedProxy) }
    Mixxx.ControlProxy { group: "[Flx4]"; key: "expand"; onValueChanged: if (value > 0) applicationMenuCommands.toggleFullScreen() }
    Mixxx.ControlProxy { group: "[Flx4]"; key: "waves"; onValueChanged: if (value > 0) root.toggle(wavesProxy) }

    Repeater {
        id: loadProxies

        model: 2

        Item {
            required property int index
            property alias load: loadProxy

            Mixxx.ControlProxy { id: loadProxy; group: "[Channel" + (index + 1) + "]"; key: "LoadSelectedTrack" }
        }
    }

    Binding {
        target: Theme
        property: "waveformPresetIndex"
        value: Math.round(waveformColorsProxy.value)
    }

    // Atalhos de teclado do menu do programa (Ctrl+P preferencias, ...)
    Skin.ApplicationMenuCommands {
        id: applicationMenuCommands

        applicationWindow: root.applicationWindow
    }
    Skin.ApplicationMenuActions {
        applicationWindow: root.applicationWindow
        commands: applicationMenuCommands
        numberOfDecks: 2
    }

    // A margem dos lados da DDJ-FLX4: da borda ate a tecla CUE. O menu, os decks,
    // as waveforms, a controladora e a biblioteca comecam e acabam nela
    readonly property int margin: side + Math.round(24.7 * stage.k)
    // Em volta da controladora, o fundo preto: as laterais dela aparecem
    readonly property int side: dp(8)
    readonly property int edge: dp(8)

    // O corpo da controladora, atras de tudo
    Rectangle {
        anchors.fill: parent
        color: "#353535"

        // O grao fino do plastico
        Image {
            anchors.fill: parent
            fillMode: Image.Tile
            horizontalAlignment: Image.AlignLeft
            smooth: false
            source: Qt.resolvedUrl("images/grao.png")
            verticalAlignment: Image.AlignTop
        }
    }
    // As pecas da controladora no tamanho exato da tela: refeitas quando a
    // janela muda de tamanho ou de monitor, uma vez so, no fim
    Timer {
        id: artTimer

        interval: Theme.artScale > 0 ? 180 : 0
        onTriggered: {
            Theme.artPixelRatio = root.Screen.devicePixelRatio;
            Theme.artK = stage.k;
            Theme.artScale = stage.k * root.Screen.devicePixelRatio;
            Theme.artPlaced();
        }
    }
    Connections {
        target: stage

        function onKChanged() { artTimer.restart(); }
        function onXChanged() { artTimer.restart(); }
        function onYChanged() { artTimer.restart(); }
        function onWidthChanged() { artTimer.restart(); }
    }
    Connections {
        target: root.Screen

        function onDevicePixelRatioChanged() { artTimer.restart(); }
    }
    Component.onCompleted: artTimer.restart()

    // As laterais como na foto da DDJ-FLX4: lisas, com os cantos redondos e a
    // folga em volta. Desenhadas uma vez so, sem custo depois
    Canvas {
        id: casing

        readonly property real corner: 23 * stage.k

        anchors.fill: parent
        onCornerChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d");
            const x = root.side;
            const y = root.edge;
            const w = width - 2 * x;
            const h = height - 2 * y;
            ctx.reset();
            // O fundo em volta
            ctx.fillStyle = "#000000";
            ctx.fillRule = Qt.OddEvenFill;
            ctx.beginPath();
            ctx.rect(0, 0, width, height);
            ctx.roundedRect(x, y, w, h, corner, corner);
            ctx.fill();
        }
    }

    // A borda do corpo, arredondada
    Item {
        anchors.fill: parent
        anchors.margins: root.edge

        Flx.Relevo { nome: "borda"; folga: 20; canto: 100; f: stage.k / 2.1447 }
    }

    TopBar {
        id: topBar

        x: root.margin
        y: root.edge
        width: parent.width - 2 * x
        color: "transparent"
        height: root.dp(47)
        s: root.s
        menuCommands: applicationMenuCommands
        smartMix: smartMixItem
        onPreparationPressed: {
            if (root.preparing) {
                Mixxx.Preparation.leave();
            } else if (Mixxx.Preparation.enter()) {
                smartMixOpen.value = 0;
            }
        }
    }

    // ---------------- beatgrid e waveforms ----------------
    Item {
        id: strip

        readonly property int gap: root.dp(4)
        // A musica e os numeros, a musica inteira e os botoes do beatgrid
        readonly property int headHeight: root.dp(122)

        x: root.margin
        y: topBar.y + topBar.height
        width: parent.width - 2 * x
        height: root.wavesOn ? headHeight + waves.height + gap : 0
        visible: root.wavesOn && !root.preparing

        Repeater {
            model: 2

            Flx.DeckHeader {
                required property int index

                x: index === 0 ? 0 : strip.width - width
                width: Math.floor((strip.width - libraryKey.width) / 2) - strip.gap
                height: strip.headHeight
                group: "[Channel" + (index + 1) + "]"
                deckNumber: index + 1
                s: root.s
            }
        }
        Flx.BeatMeter {
            id: beatMeter

            anchors.horizontalCenter: parent.horizontalCenter
            width: libraryKey.width
            height: root.dp(50)
            s: root.s
        }
        Rectangle {
            id: libraryKey

            anchors.horizontalCenter: parent.horizontalCenter
            y: beatMeter.height + strip.gap
            width: root.dp(124)
            height: strip.headHeight - y
            color: root.libraryMaximized ? Theme.accent : (libraryMouse.containsMouse ? Theme.buttonHover : Theme.button)

            Flx.Relevo { nome: "tecla"; canto: 44; f: root.s / 2 }
            Text {
                anchors.centerIn: parent
                renderType: Text.NativeRendering
                text: root.libraryMaximized ? "FLX4" : "LIBRARY"
                color: root.libraryMaximized ? "#151515" : "#d6d6d6"
                font.family: Theme.fontFamily
                font.pixelSize: root.dp(14)
                font.bold: true
            }
            MouseArea {
                id: libraryMouse

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.toggle(libraryMaximizedProxy)
            }
        }
        Waveforms.CoreWaves {
            id: waves

            y: strip.headHeight + strip.gap
            width: parent.width
            height: root.dp(158)
            sy: root.s * 1.8
        }
        // As telas ficam embutidas no corpo
        Repeater {
            model: [[0, 0, strip.width / 2 - libraryKey.width / 2 - strip.gap, strip.headHeight], [strip.width / 2 + libraryKey.width / 2 + strip.gap, 0, strip.width / 2 - libraryKey.width / 2 - strip.gap, strip.headHeight], [beatMeter.x, 0, beatMeter.width, beatMeter.height], [0, waves.y, waves.width, waves.height]]

            Item {
                required property var modelData

                x: Math.round(modelData[0])
                y: modelData[1]
                width: Math.round(modelData[2])
                height: modelData[3]

                Flx.Relevo { f: root.s / 2 }
            }
        }
    }

    // ---------------- a controladora ----------------
    Item {
        id: stage

        // Uma escala so para todas as pecas: o desenho (676) e a margem embaixo
        // dele, como na controladora; a
        // largura que sobra (a tela e mais larga) e dividida entre as partes
        readonly property real k: Math.min(height / 693, width / 1256)
        readonly property int mixerWidth: Math.round(397 * k + (width - 1256 * k) * 0.26)
        readonly property int deckWidth: Math.floor((width - mixerWidth) / 2)

        x: root.side
        y: strip.y + strip.height
        width: parent.width - 2 * x
        height: root.height - y - root.edge
        visible: !root.libraryMaximized && !root.preparing

        // Os frisos entre as partes
        Repeater {
            model: 2

            Rectangle {
                required property int index

                x: index === 0 ? stage.deckWidth : stage.width - stage.deckWidth
                width: Math.max(3, root.dp(3))
                height: stage.height
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "#1d1d1d" }
                    GradientStop { position: 0.45; color: "#0a0a0a" }
                    GradientStop { position: 1; color: "#454545" }
                }
            }
        }
        Flx.PDeck {
            id: deck1

            width: stage.deckWidth
            height: stage.height
            k: stage.k
            deckNumber: 1
        }
        Flx.PDeck {
            id: deck2

            x: stage.width - width
            width: stage.deckWidth
            height: stage.height
            k: stage.k
            deckNumber: 2
        }
        Flx.PMixer {
            id: mixer

            x: stage.deckWidth
            width: stage.width - 2 * stage.deckWidth
            height: stage.height
            k: stage.k
            shift: deck1.shift || deck2.shift
            smartFaderOn: smartMixOpen.value > 0
            onLoadPressed: deck => {
                const proxy = loadProxies.itemAt(deck - 1).load;
                proxy.value = 1;
                proxy.value = 0;
            }
            // BROWSE abre a biblioteca, nas musicas; BACK, nas pastas
            onBrowsePressed: {
                root.openLibrary();
            }
            onBrowseTurned: steps => {
                root.openLibrary();
                const proxy = steps > 0 ? libraryUp : libraryDown;
                if (focusedWidget.value !== 2)
                    focusedWidget.value = 3;
                proxy.value = 1;
                proxy.value = 0;
            }
            onBackPressed: {
                // BACK: a biblioteca nas pastas
                if (root.libraryMaximized)
                    focusedWidget.value = 2;
                else
                    root.openLibrary();
            }
            onExpandPressed: applicationMenuCommands.toggleFullScreen()
            onViewPressed: root.toggle(libraryMaximizedProxy)
            onSmartFaderPressed: root.toggle(smartMixOpen)
        }
    }

    // ---------------- biblioteca ----------------
    Library.LibraryPanel {
        id: library

        visible: root.libraryMaximized && !root.preparing
        x: root.margin
        y: strip.y + strip.height + root.dp(4)
        width: parent.width - 2 * x
        height: statusBar.y - y
        s: root.s
        coverVisible: false
    }

    // Barra de status: as musicas e o tempo da pasta
    Rectangle {
        id: statusBar

        visible: root.libraryMaximized && !root.preparing
        x: root.margin
        y: parent.height - height - root.edge
        width: parent.width - 2 * x
        height: root.dp(28)
        color: "transparent"

        Text {
            renderType: Text.NativeRendering
            anchors.verticalCenter: parent.verticalCenter
            text: {
                const count = Mixxx.Library.viewTrackCount;
                const minutes = Math.round(Mixxx.Library.viewSeconds / 60);
                const hours = Math.floor(minutes / 60);
                const rest = minutes % 60;
                const length = (hours > 0 ? hours + (hours === 1 ? " hour " : " hours ") : "")
                        + rest + (rest === 1 ? " minute" : " minutes");
                return (count === 1 ? "1 track" : "%1 tracks".arg(count)) + ", " + length;
            }
            color: "#9a9a9a"
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(12 * root.s)
        }
        // A direita: "Analyzing" com a barra, enquanto procura musicas novas
        Rectangle {
            visible: Mixxx.Library.libraryScanActive
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: root.dp(292)
            height: root.dp(21)
            color: "#000000"

            Rectangle {
                id: scanBar

                width: parent.width * 0.3
                height: parent.height
                color: "#2a2a2a"

                SequentialAnimation on x {
                    running: Mixxx.Library.libraryScanActive
                    loops: Animation.Infinite
                    NumberAnimation {
                        from: 0
                        to: scanBar.parent.width * 0.7
                        duration: 1400
                    }
                    NumberAnimation {
                        from: scanBar.parent.width * 0.7
                        to: 0
                        duration: 1400
                    }
                }
            }
            Text {
                renderType: Text.NativeRendering
                x: root.dp(8)
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Analyzing")
                color: "#9a9a9a"
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(10 * root.s)
            }
        }
    }

    // ---------------- PREPARATION ----------------
    // Criada ao abrir e apagada ao fechar: fechada, nao ocupa memoria nem tempo
    Loader {
        active: root.preparing
        x: root.margin
        y: topBar.y + topBar.height + root.dp(6)
        width: parent.width - 2 * x
        height: parent.height - y - root.edge - root.dp(12)
        source: active ? Qt.resolvedUrl("Prep/Preparation.qml") : ""
    }
    // O aviso dela: tambem quando nao pode abrir
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        border.color: "#f39a45"
        border.width: 1
        color: "#f21c120a"
        height: root.dp(38)
        radius: root.dp(7)
        visible: Mixxx.Preparation.message !== ""
        width: aviso.implicitWidth + root.dp(44)
        y: topBar.y + topBar.height + root.dp(82)
        z: 900

        Text {
            id: aviso

            anchors.centerIn: parent
            color: "#ffcb94"
            font.family: Theme.fontFamily
            font.pixelSize: root.dp(14)
            renderType: Text.NativeRendering
            text: Mixxx.Preparation.message
        }
    }

    // SMART MIX: a tecla na barra de menu e o painel sobre a biblioteca
    Skin.SmartMix {
        id: smartMixItem

        ownKey: false
        onOpenChanged: if (open && root.preparing) Mixxx.Preparation.leave()
        anchors.leftMargin: root.margin
        anchors.rightMargin: root.margin
        anchors.bottomMargin: root.edge
        skinTheme: Theme
        topBar: topBar
        s: root.s
    }
}
