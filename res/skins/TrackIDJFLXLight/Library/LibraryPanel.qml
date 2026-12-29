import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Layouts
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

    readonly property int sidebarWidth: Math.round(238 * root.s)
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
  font-family: "Arial";
  font-size: ${Math.round(14 * root.s)}px;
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
  padding: 4px 4px 4px 8px;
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
  margin-bottom: ${root.coverHeight}px;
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
  border-radius: 12px;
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
        // The overviews with the same look as the decks
        overviewColors: Theme.waveformLayered ? [Theme.waveformLow, Theme.waveformMid, Theme.waveformHigh] : []
        overviewLook: Theme.waveformLook
        // Room for the tab that shows the hidden sidebar again
        anchors.leftMargin: root.sidebarHidden ? Math.round(22 * root.s) : Math.round(4 * root.s)
        extraStyleSheet: root.styleSheet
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
                    : hours > 0 ? hours + (hours === 1 ? " hora" : " horas")
                    : rest + " min";
            return (count === 1 ? qsTr("1 música") : qsTr("%1 músicas").arg(count)) + "  •  " + length;
        }
    }

    // OCULTAR at the bottom of the sidebar, or a slim tab at the left edge
    // to show the sidebar again
    Rectangle {
        id: sidebarToggle

        anchors.left: parent.left
        anchors.leftMargin: root.sidebarHidden ? Math.round(2 * root.s) : Math.round(10 * root.s)
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Math.round(8 * root.s)
        width: root.sidebarHidden ? Math.round(18 * root.s) : Math.floor((root.sidebarWidth - Math.round(24 * root.s)) / 2)
        height: root.sidebarHidden ? Math.round(64 * root.s) : root.toggleHeight
        radius: 3
        color: toggleArea.pressed || toggleArea.containsMouse ? Theme.buttonHover : Theme.button
        border.color: Theme.border

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            text: root.sidebarHidden ? "▶" : "◀  " + qsTr("OCULTAR")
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
        radius: 3
        color: matchesKey.lit ? Theme.tint(Theme.accent) : matchesArea.pressed || matchesArea.containsMouse ? Theme.buttonHover : Theme.button
        border.color: matchesProxy.value > 0 ? Theme.accent : Theme.border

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
            radius: 4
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
