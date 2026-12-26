import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls

// SMART MIX of TRACK IDJ: the key on the top bar and, when it is open, the
// panel over the library. Mix Preview, Mix Memory, Vocal Guard, Energy Path,
// Save My Mix and Set Report. Everything takes the colors and the size of
// the skin in use (skinTheme = the Theme of the skin).
Item {
    id: root

    required property var skinTheme
    required property Item topBar
    property real s: 1
    // The library panel of the skin, next to this item
    property Item library: null

    readonly property var assistant: Mixxx.MixAssistant
    readonly property var info: assistant.state
    readonly property bool open: openProxy.value > 0
    readonly property bool clash: info.clash === 2
    readonly property bool saving: (info.saving || "") !== ""

    // The key sits right after the FULL LIST key of the top bar; in the
    // skins without it, after the group of keys on the left
    property real keyX: Math.round(topBar.width / 2 + 120 * s)
    property real keyHeight: Math.round(26 * s)
    property real keyCenterY: topBar.y + topBar.height / 2
    // Where the logo starts when it is right of the key: in a narrow window
    // the key gets smaller instead of covering it
    property real logoX: 0

    function px(value) {
        return Math.round(value * root.s);
    }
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
    function findLogo(item) {
        if (!item || !item.visible)
            return null;
        if (item.source !== undefined && String(item.source).toLowerCase().indexOf("logo") >= 0)
            return item;
        for (let i = 0; i < item.children.length; ++i) {
            const found = findLogo(item.children[i]);
            if (found)
                return found;
        }
        return null;
    }
    function placeKey() {
        const logo = findLogo(topBar);
        logoX = logo ? logo.mapToItem(root, 0, 0).x : 0;
        const gap = px(6);
        const key = findText(topBar, "FULL LIST");
        if (key) {
            const p = key.mapToItem(root, 0, 0);
            keyX = Math.round(p.x + key.width + gap);
            keyHeight = Math.round(key.height);
            keyCenterY = p.y + key.height / 2;
            return;
        }
        let row = null;
        for (let i = 0; i < topBar.children.length; ++i) {
            const c = topBar.children[i];
            if (c.visible && c.children.length > 1 && c.width > 0 && c.x < topBar.width * 0.3 &&
                    c.height <= topBar.height && (!row || c.x < row.x))
                row = c;
        }
        if (row) {
            const p = row.mapToItem(root, 0, 0);
            keyX = Math.round(p.x + row.width + gap);
            keyHeight = Math.round(Math.min(row.height, 26 * s));
            keyCenterY = p.y + row.height / 2;
        }
    }

    anchors.fill: parent
    visible: assistant.available
    z: 1000
    onSChanged: placeTimer.restart()
    onOpenChanged: {
        if (open)
            assistant.refresh();
    }
    Component.onCompleted: {
        placeTimer.restart();
        for (let i = 0; i < parent.children.length; ++i) {
            if (parent.children[i].coverVisible !== undefined)
                library = parent.children[i];
        }
    }

    Connections {
        function onWidthChanged() {
            placeTimer.restart();
        }
        function onHeightChanged() {
            placeTimer.restart();
        }

        target: root.topBar
    }
    Timer {
        id: placeTimer

        interval: 250
        onTriggered: root.placeKey()
    }
    Mixxx.ControlProxy {
        id: openProxy

        group: "[MixAssistant]"
        key: "open"
    }
    Mixxx.ControlProxy {
        id: saveProxy

        group: "[MixAssistant]"
        key: "save_my_mix"
    }
    Mixxx.ControlProxy {
        id: guardProxy

        group: "[MixAssistant]"
        key: "vocal_guard"
    }

    component Label: Text {
        color: root.skinTheme.text
        elide: Text.ElideRight
        font.family: root.skinTheme.fontFamily
        font.pixelSize: root.px(12)
        renderType: Text.NativeRendering
        verticalAlignment: Text.AlignVCenter
    }
    component Key: Rectangle {
        id: key

        property bool active: false
        property bool available: true
        property alias text: keyText.text

        signal clicked

        border.color: root.skinTheme.buttonBorder
        border.width: 1
        color: active ? root.skinTheme.buttonActive : root.skinTheme.button
        implicitHeight: root.px(24)
        implicitWidth: keyText.implicitWidth + root.px(18)
        opacity: !available ? 0.4 : (keyMouse.pressed ? 0.7 : 1)
        radius: 2

        Label {
            id: keyText

            anchors.centerIn: parent
            color: key.active ? root.skinTheme.buttonActiveText : root.skinTheme.buttonText
            font.pixelSize: root.px(11)
            width: Math.min(implicitWidth, key.width - root.px(6))
        }
        MouseArea {
            id: keyMouse

            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            enabled: key.available
            hoverEnabled: true
            onClicked: key.clicked()
        }
    }

    // ---------------- key on the top bar ----------------
    // It says what needs the DJ now, in the same place and size
    Rectangle {
        id: tab

        readonly property bool alert: root.clash || root.saving

        border.color: alert ? "#ff6b5e" : root.skinTheme.buttonBorder
        // Flat 2D skins (Core) have no outlines
        border.width: root.skinTheme.radius === 0 && !alert ? 0 : 1
        color: alert ? "#c9302c" : (root.open ? root.skinTheme.buttonActive : root.skinTheme.button)
        height: root.keyHeight
        opacity: tabMouse.pressed ? 0.7 : 1
        radius: 2
        width: root.logoX > root.keyX
                ? Math.max(root.px(56), Math.min(root.px(104), root.logoX - root.keyX - root.px(6)))
                : root.px(104)
        x: root.keyX
        y: Math.round(root.keyCenterY - height / 2)

        Label {
            anchors.centerIn: parent
            color: tab.alert ? "#ffffff" : (root.open ? root.skinTheme.buttonActiveText : root.skinTheme.buttonText)
            font.pixelSize: root.px(11)
            fontSizeMode: Text.HorizontalFit
            horizontalAlignment: Text.AlignHCenter
            minimumPixelSize: 7
            text: root.saving ? qsTr("LOOP: EXIT") : root.clash ? qsTr("VOCAL CLASH") : root.info.clash === 1 ? qsTr("VOCALS SOON") : root.info.barsToMix > 0 && root.info.barsToMix <= 32 ? qsTr("MIX IN %1").arg(root.info.barsToMix) : "SMART MIX"
            width: parent.width - root.px(6)
        }
        MouseArea {
            id: tabMouse

            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            hoverEnabled: true
            onClicked: {
                if (root.saving) {
                    loopProxy.value = 1;
                    loopProxy.value = 0;
                } else {
                    openProxy.value = root.open ? 0 : 1;
                }
            }
        }
        Mixxx.ControlProxy {
            id: loopProxy

            group: root.saving ? root.info.saving : "[Channel1]"
            key: "reloop_toggle"
        }
    }

    // ---------------- panel ----------------
    Rectangle {
        id: panel

        property int page: 0

        anchors.bottom: parent.bottom
        anchors.right: parent.right
        border.color: root.skinTheme.border
        border.width: 1
        color: root.skinTheme.background
        // Only over the library: the keys of the decks are never covered
        height: root.library ? parent.height - root.library.y : Math.round(parent.height * 0.4)
        visible: root.open
        width: Math.min(parent.width, Math.max(root.px(440), Math.round(parent.width * 0.36)))

        // The library below does not get the clicks and the wheel
        MouseArea {
            acceptedButtons: Qt.AllButtons
            anchors.fill: parent
            hoverEnabled: true
            onWheel: wheel => wheel.accepted = true
        }

        Item {
            id: header

            anchors.left: parent.left
            anchors.margins: root.px(10)
            anchors.right: parent.right
            anchors.top: parent.top
            height: root.px(24)

            Row {
                id: pages

                anchors.left: parent.left
                spacing: root.px(3)

                Repeater {
                    model: [qsTr("NEXT"), qsTr("ENERGY"), qsTr("REPORT")]

                    delegate: Key {
                        required property int index
                        required property string modelData

                        active: panel.page === index
                        text: modelData
                        onClicked: panel.page = index
                    }
                }
            }
            Label {
                anchors.left: pages.right
                anchors.leftMargin: root.px(10)
                anchors.right: close.left
                anchors.rightMargin: root.px(8)
                color: root.info.message ? root.skinTheme.text : root.skinTheme.textDim
                height: parent.height
                text: root.info.message || root.info.playing || ""
            }
            Key {
                id: close

                anchors.right: parent.right
                text: "✕"
                width: root.px(26)
                onClicked: openProxy.value = 0
            }
        }

        // Save My Mix and Vocal Guard: always at hand
        Flow {
            id: guards

            anchors.left: parent.left
            anchors.margins: root.px(10)
            anchors.right: parent.right
            anchors.top: header.bottom
            spacing: root.px(6)

            Key {
                active: saveProxy.value > 0
                text: "SAVE MY MIX"
                onClicked: saveProxy.value = saveProxy.value > 0 ? 0 : 1
            }
            Row {
                spacing: root.px(3)

                Repeater {
                    model: ["VOCAL GUARD: " + qsTr("OFF"), qsTr("WARN"), qsTr("AUTO")]

                    delegate: Key {
                        required property int index
                        required property string modelData

                        active: Math.round(guardProxy.value) === index
                        text: modelData
                        onClicked: guardProxy.value = index
                    }
                }
            }
            Label {
                color: root.skinTheme.textDim
                font.pixelSize: root.px(11)
                height: root.px(24)
                text: root.info.ducking ? qsTr("Lowering a vocal") : qsTr("Vocals ready: %1 of %2").arg(root.info.voices || 0).arg(root.info.loaded || 0)
                visible: guardProxy.value > 0 && (root.info.loaded || 0) > 0
            }
        }

        Item {
            id: content

            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.margins: root.px(10)
            anchors.right: parent.right
            anchors.top: guards.bottom

            // ------------ next track ------------
            Item {
                anchors.fill: parent
                visible: panel.page === 0

                Flow {
                    id: actions

                    anchors.left: parent.left
                    anchors.right: parent.right
                    spacing: root.px(6)

                    Key {
                        active: root.info.previewing === true
                        available: root.info.rendering !== true
                        text: root.info.rendering ? qsTr("PREPARING...") : root.info.previewing ? qsTr("STOP PREVIEW") : qsTr("PREVIEW SELECTED TRACK")
                        onClicked: root.info.previewing ? root.assistant.stopPreview() : root.assistant.preview(0)
                    }
                    Key {
                        active: root.info.liked === true
                        available: root.info.canLike === true
                        text: root.info.liked ? qsTr("♥ MIX SAVED") : qsTr("♥ SAVE LAST MIX")
                        onClicked: root.assistant.likeLastMix()
                    }
                }
                Label {
                    anchors.centerIn: list
                    color: root.skinTheme.textDim
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Play an analyzed track to see what to play next")
                    visible: list.count === 0
                    width: list.width
                    wrapMode: Text.WordWrap
                }
                ListView {
                    id: list

                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: actions.bottom
                    anchors.topMargin: root.px(6)
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true
                    model: root.assistant.suggestions

                    ScrollBar.vertical: ScrollBar {
                    }
                    delegate: Item {
                        id: row

                        required property int index
                        required property var modelData
                        readonly property bool first: index === 0 || root.assistant.suggestions[index - 1].kind !== modelData.kind

                        height: line.height + (first ? root.px(22) : 0)
                        width: list.width

                        Label {
                            color: root.skinTheme.textDim
                            font.pixelSize: root.px(11)
                            height: root.px(22)
                            text: ({
                                    "memory": qsTr("Your mix memory"),
                                    "up": qsTr("Energy up"),
                                    "hold": qsTr("Hold the energy"),
                                    "breathe": qsTr("Let it breathe")
                                })[row.modelData.kind]
                            visible: row.first
                            width: parent.width
                        }
                        Rectangle {
                            id: line

                            anchors.bottom: parent.bottom
                            color: lineMouse.containsMouse ? root.skinTheme.button : "transparent"
                            height: root.px(28)
                            width: parent.width

                            MouseArea {
                                id: lineMouse

                                anchors.fill: parent
                                hoverEnabled: true
                                onDoubleClicked: root.assistant.load(row.modelData.id)
                            }
                            Label {
                                id: energy

                                color: root.skinTheme.textDim
                                height: parent.height
                                horizontalAlignment: Text.AlignHCenter
                                text: row.modelData.energy > 0 ? row.modelData.energy : "-"
                                width: root.px(24)
                            }
                            Label {
                                anchors.left: energy.right
                                anchors.leftMargin: root.px(4)
                                anchors.right: details.left
                                anchors.rightMargin: root.px(8)
                                height: parent.height
                                text: row.modelData.title
                            }
                            Label {
                                id: details

                                anchors.right: buttons.left
                                anchors.rightMargin: root.px(8)
                                color: root.skinTheme.textDim
                                font.features: {
                                    "tnum": 1
                                }
                                font.pixelSize: root.px(11)
                                height: parent.height
                                text: row.modelData.bpm.toFixed(1) + "  " + row.modelData.key + (row.modelData.keyFits ? " ✓" : "")
                            }
                            Row {
                                id: buttons

                                anchors.right: parent.right
                                anchors.rightMargin: root.px(10)
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: root.px(3)

                                Key {
                                    available: root.info.rendering !== true
                                    height: root.px(22)
                                    text: qsTr("PREVIEW")
                                    onClicked: root.assistant.preview(row.modelData.id)
                                }
                                Key {
                                    height: root.px(22)
                                    text: qsTr("LOAD")
                                    onClicked: root.assistant.load(row.modelData.id)
                                }
                            }
                        }
                    }
                }
            }

            // ------------ energy of the set ------------
            Item {
                id: energyPage

                readonly property var path: root.assistant.path

                anchors.fill: parent
                visible: panel.page === 1

                Label {
                    anchors.centerIn: parent
                    color: root.skinTheme.textDim
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("The energy of your set appears here as you play")
                    visible: energyPage.path.length === 0
                    width: parent.width
                    wrapMode: Text.WordWrap
                }
                ListView {
                    id: bars

                    anchors.fill: parent
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true
                    model: energyPage.path
                    orientation: ListView.Horizontal
                    spacing: root.px(4)
                    onCountChanged: positionViewAtEnd()

                    ScrollBar.horizontal: ScrollBar {
                    }
                    delegate: Item {
                        id: bar

                        required property int index
                        required property var modelData

                        height: bars.height
                        width: Math.max(root.px(64), Math.min(root.px(120), bars.width / Math.max(1, bars.count) - root.px(4)))

                        Label {
                            anchors.bottom: block.top
                            font.pixelSize: root.px(13)
                            height: root.px(20)
                            horizontalAlignment: Text.AlignHCenter
                            text: bar.modelData.energy > 0 ? bar.modelData.energy : "-"
                            width: parent.width
                        }
                        Rectangle {
                            id: block

                            anchors.bottom: names.top
                            color: root.skinTheme.accent
                            height: Math.max(2, (bar.height - names.height - root.px(24)) * bar.modelData.energy / 10)
                            opacity: bar.index === bars.count - 1 ? 1 : 0.55
                            radius: 2
                            width: parent.width
                        }
                        Column {
                            id: names

                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: root.px(12)
                            topPadding: root.px(4)
                            width: parent.width

                            Label {
                                font.pixelSize: root.px(11)
                                text: bar.modelData.title
                                width: parent.width
                            }
                            Label {
                                color: root.skinTheme.textDim
                                font.pixelSize: root.px(11)
                                text: bar.modelData.time
                                width: parent.width
                            }
                        }
                    }
                }
            }

            // ------------ report of the set ------------
            Item {
                id: reportPage

                readonly property var report: root.assistant.report

                anchors.fill: parent
                visible: panel.page === 2

                Flow {
                    id: reportActions

                    anchors.left: parent.left
                    anchors.right: parent.right
                    spacing: root.px(6)

                    Label {
                        height: root.px(24)
                        rightPadding: root.px(8)
                        text: qsTr("%1 tracks, %2 minutes, %3 mixes").arg(reportPage.report.tracks || 0).arg(reportPage.report.minutes || 0).arg(reportPage.report.mixCount || 0)
                    }
                    Key {
                        available: (reportPage.report.tracks || 0) > 0
                        text: qsTr("OPEN FULL REPORT")
                        onClicked: root.assistant.openReport()
                    }
                    Key {
                        available: (reportPage.report.tracks || 0) > 0
                        text: qsTr("NEW SET")
                        onClicked: root.assistant.newSet()
                    }
                }
                Flickable {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: reportActions.bottom
                    anchors.topMargin: root.px(6)
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true
                    contentHeight: reportColumn.height

                    ScrollBar.vertical: ScrollBar {
                    }

                    Column {
                        id: reportColumn

                        width: parent.width - root.px(10)

                        Label {
                            color: root.skinTheme.textDim
                            font.pixelSize: root.px(11)
                            height: root.px(22)
                            text: qsTr("Best mixes")
                        }
                        Repeater {
                            model: reportPage.report.mixes || []

                            delegate: Label {
                                required property var modelData

                                height: root.px(22)
                                text: modelData.time + "   " + modelData.score + "/100   " + (modelData.liked ? "♥ " : "") + modelData.from + "  >  " + modelData.to
                                width: reportColumn.width
                            }
                        }
                        Label {
                            height: root.px(22)
                            text: qsTr("No mixes yet")
                            visible: (reportPage.report.mixCount || 0) === 0
                        }
                        Label {
                            color: root.skinTheme.textDim
                            font.pixelSize: root.px(11)
                            height: root.px(28)
                            text: qsTr("Where the beat slipped")
                        }
                        Repeater {
                            model: reportPage.report.slips || []

                            delegate: Label {
                                required property var modelData

                                height: root.px(22)
                                text: modelData.time + "   " + modelData.ms + " ms   " + modelData.tracks
                                width: reportColumn.width
                            }
                        }
                        Label {
                            height: root.px(22)
                            text: qsTr("Nowhere: all mixes on the beat")
                            visible: (reportPage.report.slips || []).length === 0
                        }
                    }
                }
            }
        }
    }
}
