import QtQuick

// Visor preto afundado no corpo. O que entra nele fica por dentro da borda
Item {
    id: root

    property real u: 1
    property color cor: "#121212"
    default property alias conteudo: dentro.data

    // A luz fina embaixo e a borda escura: o rebaixo
    Rectangle {
        anchors.fill: parent
        anchors.margins: -2 * root.u
        anchors.bottomMargin: -4 * root.u
        color: "#505050"
        radius: 8 * root.u
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: -2 * root.u
        color: "#191919"
        radius: 8 * root.u
    }
    Rectangle {
        anchors.fill: parent
        color: root.cor
        radius: 6 * root.u
    }
    Item {
        id: dentro

        anchors.fill: parent
        clip: true
    }
    // A sombra da borda de cima
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        gradient: Gradient {
            GradientStop { color: "#c0000000"; position: 0 }
            GradientStop { color: "#00000000"; position: 1 }
        }
        height: 8 * root.u
        radius: 6 * root.u
    }
}
