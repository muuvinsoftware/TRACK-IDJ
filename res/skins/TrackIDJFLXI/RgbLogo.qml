import QtQuick
import Qt5Compat.GraphicalEffects

// Logo TRACK IDJ com RGB animado: um degradê do vermelho ao magenta (e de volta
// ao vermelho) corre pelas letras sem parar, como a luz RGB de um teclado
// gamer. O relevo 3D vem de images/trackidj_logo_shade.png (o logo em tons de
// cinza), multiplicado pelas cores; o formato das letras vem do mesmo
// arquivo.
Item {
    id: root

    // Segundos para o degradê dar uma volta inteira
    property real cycleSeconds: 6
    property bool running: true

    implicitWidth: shade.implicitWidth
    implicitHeight: shade.implicitHeight

    Image {
        id: shade

        anchors.fill: parent
        source: "images/trackidj_logo_shade.png"
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
        visible: false
    }

    // O degradê, com duas voltas lado a lado para emendar sem salto
    Item {
        id: rainbow

        anchors.fill: parent
        clip: true
        visible: false

        Rectangle {
            id: band

            width: root.width * 2.4
            height: root.height
            x: -root.width * phase
            property real phase: 0

            // Duas voltas completas do arco-íris (cada volta = 1,2 logo)
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0000; color: "#ff1744" }
                GradientStop { position: 0.0714; color: "#ff9100" }
                GradientStop { position: 0.1429; color: "#ffea00" }
                GradientStop { position: 0.2143; color: "#00e676" }
                GradientStop { position: 0.2857; color: "#00e5ff" }
                GradientStop { position: 0.3571; color: "#2979ff" }
                GradientStop { position: 0.4286; color: "#d500f9" }
                GradientStop { position: 0.5000; color: "#ff1744" }
                GradientStop { position: 0.5714; color: "#ff9100" }
                GradientStop { position: 0.6429; color: "#ffea00" }
                GradientStop { position: 0.7143; color: "#00e676" }
                GradientStop { position: 0.7857; color: "#00e5ff" }
                GradientStop { position: 0.8571; color: "#2979ff" }
                GradientStop { position: 0.9286; color: "#d500f9" }
                GradientStop { position: 1.0; color: "#ff1744" }
            }

            NumberAnimation on phase {
                from: 0
                to: 1.2
                duration: Math.round(root.cycleSeconds * 1000)
                loops: Animation.Infinite
                running: root.running && root.visible
            }
        }
    }

    // Cores x relevo
    Blend {
        id: lit

        anchors.fill: parent
        source: rainbow
        foregroundSource: shade
        mode: "multiply"
        visible: false
    }
    // Recortado no formato das letras
    OpacityMask {
        anchors.fill: parent
        source: lit
        maskSource: shade
    }
}
