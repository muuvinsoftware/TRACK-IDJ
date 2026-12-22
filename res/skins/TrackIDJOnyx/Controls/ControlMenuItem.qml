import Mixxx 1.0 as Mixxx
import QtQuick

// Menu entry bound to a Mixxx control: checkable entries toggle it and show
// its state, the others trigger it once (like a button press).
SMenuItem {
    id: root

    required property string group
    required property string key
    property bool toggle: true

    checkable: root.toggle
    checked: root.toggle && proxy.value > 0

    Mixxx.ControlProxy {
        id: proxy

        group: root.group
        key: root.key
    }

    onTriggered: {
        if (root.toggle) {
            proxy.value = proxy.value > 0 ? 0 : 1;
        } else {
            proxy.value = 1;
            proxy.value = 0;
        }
    }
}
