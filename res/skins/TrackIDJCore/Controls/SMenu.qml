import QtQuick
import QtQuick.Controls
import "../Theme"

// Drop-down menu in the skin colors, used by the top bar menus.
Menu {
    id: root

    // The items of an Instantiator arrive in any order while the skin loads
    function insertSorted(index, object) {
        let i = 0;
        while (i < root.count && root.itemAt(i).index < index)
            i++;
        root.insertItem(i, object);
    }

    topPadding: 4
    bottomPadding: 4

    background: Rectangle {
        implicitWidth: 220
        color: Theme.menuBackground
        border.color: Theme.border
        radius: 0
    }

    delegate: SMenuItem {}
}
