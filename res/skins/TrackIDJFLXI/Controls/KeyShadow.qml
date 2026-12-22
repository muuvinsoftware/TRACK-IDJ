import QtQuick

// Sombra projetada de uma tecla 3D (e o brilho quando ela esta acesa).
// Vai dentro da tecla: z negativo desenha atras da cor da tecla.
Item {
    id: root

    property real radius: 3
    property bool pressed: false
    property bool lit: false
    property color glowColor: "#ffffff"
    // Altura do relevo
    property real depth: 2

    anchors.fill: parent
    // FLX-I em 2D: sem relevo
    visible: false
    z: -1

    // Sombra na base: a tecla parece sair do painel
    Rectangle {
        x: 0
        y: root.pressed ? 0.5 : root.depth
        width: parent.width
        height: parent.height
        radius: root.radius
        color: "#000000"
        opacity: root.pressed ? 0.35 : 0.65
    }
    // Brilho colorido em volta da tecla acesa
    Rectangle {
        visible: root.lit
        anchors.fill: parent
        anchors.margins: -2
        radius: root.radius + 2
        color: "transparent"
        border.width: 2
        border.color: root.glowColor
        opacity: 0.30
    }
}
