import Mixxx 1.0 as Mixxx
import QtQuick

// REDGRID by Muuvin Software inside TRACK IDJ: the "REDGRID" tab on the top bar
// and, when it is open, the REDGRID module over the decks and the library
// (like the preparation view of other DJ apps). Everything takes the colors
// of the skin in use (skinTheme = the Theme of the skin).
Item {
    id: module

    // Theme singleton of the skin (colors and font)
    required property var skinTheme
    // Top bar of the skin: the tab sits on it
    required property Item topBar
    // Size factor of the skin
    property real s: 1
    property bool open: false
    // The tab sits right after the FULL LIST button of the top bar; in the
    // skins without it, right after the last button of the group on the left
    property real tabX: Math.round(topBar.width / 2 + 120 * s)
    property real tabH: Math.round(26 * s)
    property real tabCenterY: topBar.y + topBar.height / 2

    function findText(item, txt) {
        if (!item || !item.visible)
            return null;
        if (item.text !== undefined && String(item.text).trim() === txt)
            return item;
        for (let i = 0; i < item.children.length; ++i) {
            const found = findText(item.children[i], txt);
            if (found)
                return found;
        }
        return null;
    }
    function placeTab() {
        const gap = Math.round(6 * s);
        let key = findText(topBar, "FULL LIST");
        if (key) {
            const p = key.mapToItem(module, 0, 0);
            tabX = Math.round(p.x + key.width + gap);
            tabH = Math.round(key.height);
            tabCenterY = p.y + key.height / 2;
            return;
        }
        // Group of buttons on the left of the top bar
        let row = null;
        for (let i = 0; i < topBar.children.length; ++i) {
            const c = topBar.children[i];
            if (c.visible && c.children.length > 1 && c.width > 0 && c.x < topBar.width * 0.3 &&
                    c.height <= topBar.height && (!row || c.x < row.x))
                row = c;
        }
        if (row) {
            const p = row.mapToItem(module, 0, 0);
            tabX = Math.round(p.x + row.width + gap);
            tabH = Math.round(Math.min(row.height, 26 * s));
            tabCenterY = p.y + row.height / 2;
        }
    }

    Component.onCompleted: placeTimer.restart()
    Connections {
        target: module.topBar
        function onWidthChanged() { placeTimer.restart(); }
        function onHeightChanged() { placeTimer.restart(); }
    }
    Timer {
        id: placeTimer

        interval: 250
        onTriggered: module.placeTab()
    }

    readonly property color accent: skinTheme.accent
    readonly property color textColor: skinTheme.text
    readonly property bool lightSkin: (skinTheme.background.r * 0.299 + skinTheme.background.g * 0.587 +
            skinTheme.background.b * 0.114) > 0.55

    anchors.fill: parent
    z: 1000

    function colorText(c) {
        return c === undefined || c === null ? "" : c.toString();
    }

    // ---------------- tab ----------------
    Rectangle {
        id: tab

        visible: redgridView.available
        x: module.tabX
        y: Math.round(module.tabCenterY - height / 2)
        width: Math.round(104 * module.s)
        height: module.tabH
        radius: 2
        // Always red with white letters, in every skin
        color: tabMouse.pressed ? "#a8141e" : (module.open ? "#e0222f" : (tabMouse.containsMouse ? "#d81f2b" : "#c01b26"))
        border.width: module.open ? 2 : 1
        border.color: module.open ? "#ffffff" : "#8e0e17"

        Row {
            anchors.centerIn: parent
            spacing: Math.round(6 * module.s)

            // "R" of grid cells, like the REDGRID icon
            Grid {
                anchors.verticalCenter: parent.verticalCenter
                columns: 4
                spacing: Math.max(1, Math.round(1 * module.s))

                Repeater {
                    model: [1, 1, 1, 0,
                        1, 0, 0, 1,
                        1, 1, 1, 0,
                        1, 0, 1, 0,
                        1, 0, 0, 1]
                    delegate: Rectangle {
                        required property int modelData

                        width: Math.max(2, Math.round(2.6 * module.s))
                        height: width
                        radius: width / 4
                        color: "#ffffff"
                        opacity: modelData ? 1 : 0.22
                    }
                }
            }
            Text {
                renderType: Text.NativeRendering
                anchors.verticalCenter: parent.verticalCenter
                text: "REDGRID"
                color: "#ffffff"
                font.family: module.skinTheme.fontFamily
                font.pixelSize: Math.round(12 * module.s)
                font.bold: true
                font.letterSpacing: 0.5
            }
        }
        MouseArea {
            id: tabMouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: module.open = !module.open
        }
    }

    // ---------------- module ----------------
    Rectangle {
        id: panel

        visible: module.open
        y: module.topBar.y + module.topBar.height
        width: parent.width
        height: parent.height - y
        color: module.skinTheme.background

        // Takes the clicks while REDGRID is starting
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
        }
        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            text: "Abrindo o REDGRID..."
            color: module.skinTheme.textDim
            font.family: module.skinTheme.fontFamily
            font.pixelSize: Math.round(15 * module.s)
        }

        Mixxx.RedgridView {
            id: redgridView

            anchors.fill: parent
            active: module.open && panel.visible
            theme: ({
                    "background": module.colorText(module.skinTheme.background),
                    "chrome": module.colorText(module.skinTheme.chrome),
                    "chromeDark": module.colorText(module.skinTheme.chromeDark),
                    "accent": module.colorText(module.skinTheme.accent),
                    "accentLight": module.colorText(module.skinTheme.accentLight || module.skinTheme.accent),
                    "text": module.colorText(module.skinTheme.text),
                    "textDim": module.colorText(module.skinTheme.textDim),
                    "button": module.colorText(module.skinTheme.button),
                    "buttonText": module.colorText(module.skinTheme.buttonText),
                    "border": module.colorText(module.skinTheme.border),
                    "fontFamily": module.skinTheme.fontFamily || "",
                    "light": module.lightSkin,
                    "skin": Mixxx.Application.currentSkin()
                })
        }
    }
}
