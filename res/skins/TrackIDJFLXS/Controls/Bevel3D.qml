import QtQuick

// Acabamento 3D de uma tecla ou pad: luz suave de cima, sombra embaixo,
// aresta clara no topo, contorno escuro e sombra projetada na base, como
// uma tecla de borracha/plastico de controladora. Vai dentro da tecla
// (anchors.fill: parent) e nao muda tamanho, posicao nem cliques.
Item {
    id: root

    // Raio da tecla (o mesmo do Rectangle pai)
    property real radius: 3
    // Tecla afundada (pressionada): menos luz, sem sombra projetada
    property bool pressed: false
    // Tecla acesa: luz mais forte
    property bool lit: false

    anchors.fill: parent
    // Vai como primeiro filho da tecla: por cima da cor, atras do texto.
    // A sombra projetada e o brilho ficam em KeyShadow (atras da tecla)

    // Luz de cima: degrade branco que some no meio da tecla
    Rectangle {
        anchors.fill: parent
        radius: root.radius
        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: Qt.rgba(1, 1, 1, root.pressed ? 0.04 : (root.lit ? 0.20 : 0.11))
            }
            GradientStop {
                position: 0.48
                color: Qt.rgba(1, 1, 1, root.pressed ? 0.0 : 0.03)
            }
            GradientStop {
                position: 0.52
                color: Qt.rgba(0, 0, 0, 0.0)
            }
            GradientStop {
                position: 1.0
                color: Qt.rgba(0, 0, 0, root.pressed ? 0.10 : 0.28)
            }
        }
    }
    // Contorno: escuro por fora, aresta clara por dentro no topo
    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(0, 0, 0, 0.55)
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: Math.max(0, root.radius - 1)
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, root.pressed ? 0.02 : 0.07)
    }
    Rectangle {
        // Aresta de luz bem fina no topo
        x: root.radius
        y: 1
        width: Math.max(0, parent.width - 2 * root.radius)
        height: 1
        color: "#ffffff"
        opacity: root.pressed ? 0.04 : (root.lit ? 0.45 : 0.22)
    }
}
