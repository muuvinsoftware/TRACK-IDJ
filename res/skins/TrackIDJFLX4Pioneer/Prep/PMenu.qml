import QtQuick

// Placa que abre por cima da tela; clicar fora dela fecha
Item {
    id: root

    property real u: 1
    property real px: 0
    property real py: 0
    property real pw: 100
    property real ph: 100
    default property alias conteudo: placa.data

    signal fechou

    anchors.fill: parent
    visible: false
    z: 50

    MouseArea {
        acceptedButtons: Qt.AllButtons
        anchors.fill: parent
        hoverEnabled: true
        onPressed: {
            root.visible = false;
            root.fechou();
        }
        onWheel: wheel => wheel.accepted = true
    }
    Rectangle {
        color: "#60000000"
        height: placa.height + 12 * root.u
        radius: 12 * root.u
        width: placa.width + 12 * root.u
        x: placa.x - 6 * root.u
        y: placa.y
    }
    Rectangle {
        id: placa

        border.color: "#000000"
        border.width: 1
        gradient: Gradient {
            GradientStop { color: "#454545"; position: 0 }
            GradientStop { color: "#363636"; position: 0.06 }
            GradientStop { color: "#262626"; position: 1 }
        }
        height: root.ph
        radius: 8 * root.u
        width: root.pw
        x: root.px
        y: root.py

        MouseArea {
            acceptedButtons: Qt.AllButtons
            anchors.fill: parent
            z: -1
        }
    }
}
