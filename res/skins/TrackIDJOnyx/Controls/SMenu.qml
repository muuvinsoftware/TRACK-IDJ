import QtQuick
import QtQuick.Controls
import "../Theme"

// Drop-down menu in the skin colors, used by the top bar menus.
Menu {
    id: root

    topPadding: 4
    bottomPadding: 4

    background: Rectangle {
        implicitWidth: 220
        color: Theme.menuBackground
        border.color: Theme.border
        radius: 4
    }

    delegate: SMenuItem {}
}
