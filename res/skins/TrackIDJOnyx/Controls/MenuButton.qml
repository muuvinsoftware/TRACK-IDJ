import QtQuick
import QtQuick.Controls
import "../Theme"

// Flat top bar entry ("EXIBIR ▾") that opens its menu below it.
PButton {
    id: root

    required property Menu menu

    text: ""
    inactiveColor: "transparent"
    checked: root.menu.visible
    activeColor: Theme.menuHighlight
    activeTextColor: Theme.text
    onClicked: root.menu.popup(root, 0, root.height + 2)
}
