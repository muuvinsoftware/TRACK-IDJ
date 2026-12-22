import QtQuick
import "../Theme"

// Panel of TRACK IDJ TITAN: a flat, quiet surface a step lighter than the
// background. No shadow, no outline: groups are told apart by space.
Rectangle {
    id: root

    property color base: "#141518"
    default property alias content: body.data

    radius: 6
    color: root.base

    Item {
        id: body

        anchors.fill: parent
    }
}
