import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import "../Controls"
import "../Theme"

// Library: the Mixxx library (search, sidebar, track list) in the skin
// style with a clean Traktor-like font (Arial, regular weight) and the
// cover of the last loaded track below the sidebar. The library sections
// are in the BIBLIOTECA menu of the top bar.
Rectangle {
    id: root

    property real s: 1
    property bool coverVisible: true
    // The sidebar (search and folders) can be hidden to give the track
    // list the whole width
    readonly property bool sidebarHidden: sidebarHiddenProxy.value > 0
    readonly property int toggleHeight: Math.round(24 * root.s)

    readonly property int sidebarWidth: Math.round(250 * root.s)
    // Barra de ferramentas da biblioteca (como a referencia) e barra de
    // status embaixo
    // Sem barra de ferramentas: a biblioteca e navegada pelo BROWSE da FLX4
    readonly property int toolbarHeight: 0
    readonly property int toolRowHeight: Math.round(34 * root.s)
    // Room the sidebar needs for its items (search field + about 14 rows)
    readonly property int sidebarNeededHeight: root.toolRowHeight + Math.round(14 * 22 * root.s)
    // The cover takes the space left below the sidebar items, up to the
    // reference size; it is hidden when that space is too small
    readonly property int coverRoom: Math.min(Math.round(215 * root.s), root.height - root.sidebarNeededHeight)
    readonly property int coverHeight: root.coverVisible && root.coverRoom >= Math.round(90 * root.s) ? root.coverRoom : 0

    // Cover of the deck that loaded a track most recently
    readonly property Mixxx.Player player1: Mixxx.PlayerManager.getPlayer("[Channel1]")
    readonly property Mixxx.Player player2: Mixxx.PlayerManager.getPlayer("[Channel2]")
    property int coverDeck: 1
    readonly property Mixxx.Track coverTrack: {
        const player = root.coverDeck === 2 ? root.player2 : root.player1;
        return player ? player.currentTrack : null;
    }

    color: Theme.libraryBackground

    Connections {
        target: root.player1

        function onCurrentTrackChanged() {
            root.coverDeck = 1;
        }
    }
    Connections {
        target: root.player2

        function onCurrentTrackChanged() {
            root.coverDeck = 2;
        }
    }

    readonly property string styleSheet: `
WLibrary, #LibraryContainer, #SidebarBox, WLibrarySidebar, WTrackTableView {
  font-family: "Segoe UI";
  font-size: ${Math.round(15 * root.s)}px;
  font-weight: normal;
}
WLibrary, #LibraryContainer, #SidebarBox {
  background-color: ${Theme.libraryBackground};
}
#LibSidebarContainer {
  min-width: ${root.sidebarWidth - 8}px;
  max-width: ${root.sidebarWidth - 8}px;
}
WTrackTableView {
  background-color: ${Theme.rowBase};
  alternate-background-color: ${Theme.rowAlternate};
  color: ${Theme.rowText};
  font-weight: normal;
  gridline-color: ${Theme.gridLine};
  border: 0px;
  selection-color: ${Theme.rowSelectedText};
  selection-background-color: ${Theme.rowSelected};
  qproperty-trackPlayedColor: ${Theme.playedGreen};
}
WTrackTableView::item:selected {
  background-color: ${Theme.rowSelected};
  color: ${Theme.rowSelectedText};
}
WTrackTableViewHeader,
WTrackTableViewHeader::section,
WTrackTableViewHeader::up-arrow,
WTrackTableViewHeader::down-arrow {
  background-color: ${Theme.headerBackground};
  color: ${Theme.headerText};
  border: 0px;
}
WTrackTableViewHeader::section {
  font-size: ${Math.round(11 * root.s)}px;
  font-weight: bold;
  padding: 3px 4px 3px 8px;
  border-right: 1px solid ${Theme.headerBorder};
  border-bottom: 1px solid ${Theme.headerBorder};
  font-weight: normal;
}
WLibrarySidebar {
  background-color: ${Theme.sidebarBackground};
  alternate-background-color: ${Theme.sidebarBackground};
  color: ${Theme.sidebarText};
  border: 0px;
}
#SidebarBox {
  margin-bottom: ${Math.max(root.coverHeight, root.toggleHeight + Math.round(16 * root.s))}px;
}
WLibrarySidebar::item {
  padding: 3px 0px;
}
QScrollBar:vertical, QScrollBar:horizontal {
  background: #111111;
  border: 0px;
  width: 10px;
  height: 10px;
}
QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
  background: #4d4d4d;
  border-radius: 0px;
  min-height: 24px;
  min-width: 24px;
}
QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page {
  background: none;
  border: 0px;
  width: 0px;
  height: 0px;
}
WLibrarySidebar::item:selected {
  background-color: ${Theme.sidebarSelected};
  color: ${Theme.rowSelectedText};
}
#SearchLineBox {
  margin-right: 6px;
}
WSearchLineEdit {
  background-color: ${Theme.searchBackground};
  color: ${Theme.searchText};
  border: 1px solid ${Theme.searchBorder};
  border-radius: 0px;
  padding-left: 8px;
  min-height: ${Math.round(24 * root.s)}px;
}
`

    Mixxx.ControlProxy {
        id: showSummaryProxy

        group: "[Skin]"
        key: "djpros_show_library_summary"
    }
    Mixxx.ControlProxy {
        id: sidebarHiddenProxy

        group: "[Skin]"
        key: "djpros_sidebar_hidden"
    }

    // The controller BROWSE / BACK buttons move the focus to the folders:
    // a hidden sidebar opens while they are used and hides again when the
    // focus goes back to the track list
    property bool sidebarShownByFocus: false

    Mixxx.ControlProxy {
        id: focusedWidgetProxy

        // Values of focused_widget: 1 search, 2 sidebar, 3 track list
        readonly property int sidebar: 2
        readonly property int tracks: 3

        group: "[Library]"
        key: "focused_widget"
        // The sidebar follows the focus only when the focus stays there: the
        // controller sometimes moves the focus to the folders and straight
        // back, and following that made the library blink. Opening waits
        // 80 ms (not felt on BACK / BROWSE), hiding 150 ms.
        onValueChanged: {
            focusSettleTimer.interval = value === sidebar ? 80 : 150;
            focusSettleTimer.restart();
        }
    }
    Timer {
        id: focusSettleTimer

        interval: 150
        onTriggered: {
            const focus = focusedWidgetProxy.value;
            if (focus === focusedWidgetProxy.sidebar && root.sidebarHidden) {
                root.sidebarShownByFocus = true;
                sidebarHiddenProxy.value = 0;
            } else if (focus === focusedWidgetProxy.tracks && root.sidebarShownByFocus) {
                root.sidebarShownByFocus = false;
                sidebarHiddenProxy.value = 1;
            }
        }
    }

    // Ctrl+F: search the library for a track or an artist, from anywhere
    // in the app (the keyboard filter of the app presses
    // [Library],focus_search). A hidden sidebar (where the search field is)
    // comes back until the track list gets the focus again.
    Mixxx.ControlProxy {
        group: "[Library]"
        key: "focus_search"
        onValueChanged: {
            if (value <= 0) {
                return;
            }
            console.info("Ctrl+F: campo de busca da biblioteca");
            if (root.sidebarHidden) {
                root.sidebarShownByFocus = true;
                sidebarHiddenProxy.value = 0;
            }
            libraryItem.focusSearch();
            // Again once the sidebar is laid out and shown
            focusSearchTimer.restart();
        }
    }
    Timer {
        id: focusSearchTimer

        interval: 60
        onTriggered: libraryItem.focusSearch()
    }

    Mixxx.LegacyLibraryItem {
        id: libraryItem

        anchors.fill: parent
        anchors.topMargin: root.toolbarHeight + Math.round(3 * root.s)
        // Room for the tab that shows the hidden sidebar again
        anchors.leftMargin: root.sidebarHidden ? Math.round(22 * root.s) : 0
        extraStyleSheet: root.styleSheet
        // The overviews in the same layers and colors as the decks
        overviewColors: Theme.waveformLayered ? [Theme.waveformLow, Theme.waveformMid, Theme.waveformHigh] : []
        overviewLook: Theme.waveformLook
        // Shown and hidden without restyling the library: no delay
        sidebarHidden: root.sidebarHidden
        // The tracks shown and how long they play together, at the right
        // end of the scroll bar of the list (hidden in EXIBIR)
        scrollBarText: {
            if (showSummaryProxy.value <= 0) {
                return "";
            }
            const count = Mixxx.Library.viewTrackCount;
            const minutes = Math.round(Mixxx.Library.viewSeconds / 60);
            const hours = Math.floor(minutes / 60);
            const rest = minutes % 60;
            const length = hours > 0 && rest > 0 ? hours + " h " + rest + " min"
                    : hours > 0 ? hours + (hours === 1 ? " hour" : " hours")
                    : rest + " min";
            return (count === 1 ? "1 track" : "%1 tracks".arg(count)) + "  •  " + length;
        }
    }

    // OCULTAR at the bottom of the sidebar, or a slim tab at the left edge
    // to show the sidebar again
    Rectangle {
        id: sidebarToggle

        // Always there: HIDE under the folders, a slim ▶ tab when hidden
        visible: true
        anchors.left: parent.left
        anchors.leftMargin: root.sidebarHidden ? Math.round(2 * root.s) : Math.round(10 * root.s)
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Math.round(8 * root.s)
        width: root.sidebarHidden ? Math.round(18 * root.s) : Math.floor((root.sidebarWidth - Math.round(24 * root.s)) / 2)
        height: root.sidebarHidden ? Math.round(64 * root.s) : root.toggleHeight
        radius: 0
        color: toggleArea.pressed || toggleArea.containsMouse ? Theme.buttonHover : Theme.button

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            text: root.sidebarHidden ? "▶" : "◀  " + "HIDE"
            color: toggleArea.containsMouse ? Theme.text : Theme.textDim
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(10 * root.s)
            font.bold: true
        }

        MouseArea {
            id: toggleArea

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                root.sidebarShownByFocus = false;
                sidebarHiddenProxy.value = root.sidebarHidden ? 0 : 1;
            }
        }
    }

    // MATCHES: the tracks that mix with the one playing, by key and tempo
    // (with the tempo fader), the best first. Again: back to all tracks.
    Mixxx.ControlProxy {
        id: matchesProxy

        group: "[Library]"
        key: "show_matches"
    }
    Rectangle {
        id: matchesKey

        readonly property bool lit: matchesProxy.value > 0

        x: root.sidebarHidden ? Math.round(2 * root.s) : sidebarToggle.x + sidebarToggle.width + Math.round(4 * root.s)
        y: root.sidebarHidden ? sidebarToggle.y - height - Math.round(4 * root.s) : sidebarToggle.y
        width: root.sidebarHidden ? sidebarToggle.width : root.sidebarWidth - Math.round(10 * root.s) - x
        height: root.sidebarHidden ? Math.round(84 * root.s) : root.toggleHeight
        radius: 0
        color: matchesKey.lit ? Theme.tint(Theme.accent) : matchesArea.pressed || matchesArea.containsMouse ? Theme.buttonHover : Theme.button

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            rotation: root.sidebarHidden ? -90 : 0
            text: "MATCHES"
            color: matchesKey.lit ? Theme.accent : matchesArea.containsMouse ? Theme.text : Theme.textDim
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(10 * root.s)
            font.bold: true
        }

        MouseArea {
            id: matchesArea

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: matchesProxy.value = matchesKey.lit ? 0 : 1
        }
    }

    // ---------------- barra de ferramentas ----------------
    // Esquerda (sobre a lista lateral): novo crate, nova playlist, smart
    // crates e busca. Direita: colunas (mostra/esconde a lista lateral),
    // Analisar arquivos, Arquivos, Preparar (Auto DJ), Historia, TODOS e a
    // busca.
    SMenu {
        id: analyzeMenu

        SMenuItem {
            text: qsTr("Analyze files")
            onTriggered: Mixxx.Library.showFeature("AnalysisFeature")
        }
        SMenuItem {
            text: qsTr("Scan for new tracks")
            enabled: !Mixxx.Library.libraryScanActive
            onTriggered: Mixxx.Library.rescanLibrary()
        }
        SMenuItem {
            text: qsTr("Merge duplicate tracks...")
            enabled: !Mixxx.Library.libraryScanActive
            onTriggered: Mixxx.Library.removeDuplicateTracks()
        }
    }
    Rectangle {
        id: toolbar

        visible: false
        width: parent.width
        height: root.toolbarHeight
        color: Theme.background

        // Bloco da esquerda (+caixa, +playlist, +smart): retirado a pedido
        Row {
            visible: false
            x: 0
            height: parent.height
            spacing: Math.round(3 * root.s)

            Repeater {
                model: [
                    {"icon": "crate", "w": 80},
                    {"icon": "playlist", "w": 78},
                    {"icon": "smart", "w": 76}
                ]

                Rectangle {
                    id: leftKey

                    required property var modelData
                    required property int index

                    // Tres blocos que ocupam a largura da lista lateral
                    width: Math.floor((root.sidebarWidth - 2 * Math.round(3 * root.s)) / 3)
                    height: parent.height
                    color: leftMouse.containsMouse ? Theme.buttonHover : Theme.button

                    // "+" cinza e o simbolo colorido, como a referencia
                    Row {
                        anchors.centerIn: parent
                        spacing: Math.round(3 * root.s)

                        OnyxIcon {
                            visible: leftKey.modelData.icon !== "search"
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.round(14 * root.s)
                            height: width
                            name: "plus"
                            color: "#bdbdbd"
                            stroke: 2
                        }
                        // Caixa laranja (crate), bola verde (playlist) e
                        // pastas cinza (smart crate), como no layout
                        Rectangle {
                            visible: leftKey.modelData.icon === "crate"
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.round(20 * root.s)
                            height: Math.round(18 * root.s)
                            radius: 0
                            color: "#f2a33a"
                        }
                        Rectangle {
                            visible: leftKey.modelData.icon === "playlist"
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.round(18 * root.s)
                            height: width
                            radius: width / 2
                            color: "#3fd17f"
                        }
                        OnyxIcon {
                            visible: leftKey.modelData.icon === "smart" || leftKey.modelData.icon === "search"
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.round((leftKey.modelData.icon === "search" ? 26 : 22) * root.s)
                            height: width
                            name: leftKey.modelData.icon === "search" ? "search" : "playlist"
                            color: "#d6d6d6"
                            stroke: 2
                        }
                    }
                    MouseArea {
                        id: leftMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            switch (leftKey.modelData.icon) {
                            case "crate":
                                Mixxx.Library.createCrate();
                                break;
                            case "playlist":
                                Mixxx.Library.createPlaylist();
                                break;
                            case "smart":
                                Mixxx.Library.showFeature("SmartCrateFeature");
                                break;
                            default:
                                if (root.sidebarHidden) {
                                    root.sidebarShownByFocus = true;
                                    sidebarHiddenProxy.value = 0;
                                }
                                libraryItem.focusSearch();
                                focusSearchTimer.restart();
                            }
                        }
                    }
                }
            }
        }
        // Bloco da direita: so Arquivos, Preparar, Historia, TODOS e a busca
        Rectangle {
            x: 0
            width: parent.width - x
            height: parent.height
            color: Theme.button

            // Colunas: esconde / mostra a lista lateral
            Rectangle {
                id: columnsKey

                visible: false
                width: 0
                height: parent.height
                color: columnsMouse.containsMouse ? Theme.buttonHover : "transparent"

                OnyxIcon {
                    anchors.centerIn: parent
                    width: Math.round(20 * root.s)
                    height: width
                    name: "columns"
                    color: root.sidebarHidden ? Theme.accentLight : "#bdbdbd"
                }
                MouseArea {
                    id: columnsMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.sidebarShownByFocus = false;
                        sidebarHiddenProxy.value = root.sidebarHidden ? 0 : 1;
                    }
                }
            }

            // Analisar arquivos ▾
            Rectangle {
                id: analyzeKey

                visible: false
                x: columnsKey.width + 2
                // Aba verde, como no layout: "Analyzing" enquanto procura
                // musicas novas
                width: Math.round(126 * root.s)
                height: parent.height
                color: analyzeMouse.containsMouse || analyzeMenu.visible ? Theme.accentLight : Theme.accent

                Text {
                    renderType: Text.NativeRendering
                    x: Math.round(14 * root.s)
                    anchors.verticalCenter: parent.verticalCenter
                    text: Mixxx.Library.libraryScanActive ? "Analyzing" : "Analyze"
                    color: "#ffffff"
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(13 * root.s)
                }
                Text {
                    renderType: Text.NativeRendering
                    x: parent.width - Math.round(22 * root.s)
                    anchors.verticalCenter: parent.verticalCenter
                    text: "×"
                    color: "#ffffff"
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(15 * root.s)
                }
                MouseArea {
                    id: analyzeMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: analyzeMenu.popup(analyzeKey, 0, analyzeKey.height + 2)
                }
            }
            // Arquivos, Preparar, Historia, TODOS e a busca, a direita
            Row {
                anchors.right: parent.right
                height: parent.height
                spacing: 1

                Repeater {
                    model: [
                        {"text": "Files", "w": 82, "action": "browse"},
                        {"text": "Prepare", "w": 80, "action": "prepare"},
                        {"text": "History", "w": 76, "action": "history"}
                    ]

                    Rectangle {
                        id: tab

                        required property var modelData

                        width: Math.round(modelData.w * root.s)
                        height: parent.height
                        color: tabMouse.containsMouse ? Theme.buttonHover : Theme.button
                        border.width: 0

                        Rectangle {
                            width: 1
                            height: parent.height
                            color: "#111111"
                        }
                        Text {
                            renderType: Text.NativeRendering
                            anchors.centerIn: parent
                            text: tab.modelData.text
                            color: "#d6d6d6"
                            font.family: Theme.fontFamily
                            font.pixelSize: Math.round(13 * root.s)
                        }
                        MouseArea {
                            id: tabMouse

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (tab.modelData.action === "browse") {
                                    Mixxx.Library.showFeature("BrowseFeature");
                                } else if (tab.modelData.action === "prepare") {
                                    Mixxx.Library.showAutoDJ();
                                } else {
                                    Mixxx.Library.showFeature("SetlogFeature");
                                }
                            }
                        }
                    }
                }
                // TODOS: todas as faixas
                Rectangle {
                    width: Math.round(44 * root.s)
                    height: parent.height
                    color: allMouse.containsMouse ? Theme.buttonHover : Theme.button

                    Rectangle {
                        anchors.centerIn: parent
                        width: Math.round(40 * root.s)
                        height: Math.round(22 * root.s)
                        radius: 0
                        color: "#333333"

                        Text {
                            renderType: Text.NativeRendering
                            anchors.centerIn: parent
                            text: "ALL"
                            color: "#d6d6d6"
                            font.family: Theme.fontFamily
                            font.pixelSize: Math.round(10 * root.s)
                            font.bold: true
                        }
                    }
                    MouseArea {
                        id: allMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Mixxx.Library.showFeature("MixxxLibraryFeature")
                    }
                }
                // Busca so nesta pasta (simbolo de tom, como a referencia)
                Rectangle {
                    width: Math.round(26 * root.s)
                    height: parent.height
                    color: keyMouse.containsMouse ? Theme.buttonHover : Theme.button

                    Rectangle {
                        anchors.centerIn: parent
                        width: Math.round(22 * root.s)
                        height: Math.round(22 * root.s)
                        radius: 0
                        color: "#333333"

                        OnyxIcon {
                            anchors.centerIn: parent
                            width: Math.round(18 * root.s)
                            height: width
                            name: "flat"
                            color: "#d6d6d6"
                        }
                    }
                    MouseArea {
                        id: keyMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Mixxx.Library.searchInCurrentView()
                    }
                }
                // Pesquisar: leva ao campo de busca da biblioteca
                Rectangle {
                    width: Math.round(200 * root.s)
                    height: parent.height
                    color: "#000000"

                    OnyxIcon {
                        x: Math.round(6 * root.s)
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.round(20 * root.s)
                        height: width
                        name: "search"
                        color: "#d6d6d6"
                        stroke: 2
                    }
                    Text {
                        renderType: Text.NativeRendering
                        x: Math.round(30 * root.s)
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Search")
                        color: "#9a9a9a"
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(16 * root.s)
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.IBeamCursor
                        onClicked: {
                            if (root.sidebarHidden) {
                                root.sidebarShownByFocus = true;
                                sidebarHiddenProxy.value = 0;
                            }
                            libraryItem.focusSearch();
                            focusSearchTimer.restart();
                        }
                    }
                }
            }
        }
    }

    // Cover of the last loaded track below the sidebar: a square cover with
    // the title and artist below it
    Item {
        id: coverPanel

        readonly property int textHeight: Math.round(38 * root.s)
        readonly property int coverSize: Math.max(0, Math.min(width, height - textHeight - Math.round(6 * root.s)))
        // A track without cover art gives an empty or 1 pixel image
        readonly property bool hasCover: coverImage.status === Image.Ready && coverImage.implicitWidth > 2

        visible: !root.sidebarHidden && root.coverHeight > 0 && coverSize >= Math.round(60 * root.s)
        anchors.left: parent.left
        anchors.leftMargin: Math.round(14 * root.s)
        anchors.bottom: sidebarToggle.top
        anchors.bottomMargin: Math.round(8 * root.s)
        width: root.sidebarWidth - Math.round(24 * root.s)
        height: root.coverHeight - root.toggleHeight - Math.round(16 * root.s)

        Rectangle {
            id: coverFrame

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: titleColumn.top
            anchors.bottomMargin: Math.round(6 * root.s)
            width: coverPanel.coverSize
            height: coverPanel.coverSize
            radius: 0
            color: Theme.chromeDark
            border.color: Theme.border
            clip: true

            Image {
                id: coverImage

                anchors.fill: parent
                anchors.margins: 1
                source: root.coverTrack && root.coverTrack.coverArtUrl ? root.coverTrack.coverArtUrl : ""
                sourceSize.width: 400
                sourceSize.height: 400
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                smooth: true
                visible: coverPanel.hasCover
            }
            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                visible: !coverPanel.hasCover
                text: "♪"
                color: Theme.textFaint
                font.pixelSize: Math.round(coverPanel.coverSize * 0.35)
            }
        }

        Column {
            id: titleColumn

            anchors.left: coverFrame.left
            anchors.right: coverFrame.right
            anchors.bottom: parent.bottom
            spacing: 1

            Text {
                renderType: Text.NativeRendering
                width: parent.width
                text: root.coverTrack ? root.coverTrack.title : ""
                color: Theme.text
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(12 * root.s)
                font.bold: true
            }
            Text {
                renderType: Text.NativeRendering
                width: parent.width
                text: root.coverTrack ? root.coverTrack.artist : ""
                color: Theme.textDim
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(11 * root.s)
            }
        }
    }
}
