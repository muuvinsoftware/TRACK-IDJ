import QtQuick

// Moldura em relevo em volta (ou por cima) do pai: os cantos ficam do mesmo
// tamanho e so os lados esticam. f: 1 no tamanho em que foi desenhada (4K)
Item {
    id: root

    property string nome: "moldura"
    property real f: 0.5
    // A sombra passa da borda do pai
    property int folga: 30
    property int canto: 60

    anchors.fill: parent

    BorderImage {
        x: -root.folga * root.f
        y: -root.folga * root.f
        width: root.width / root.f + 2 * root.folga
        height: root.height / root.f + 2 * root.folga
        scale: root.f
        transformOrigin: Item.TopLeft
        border { left: root.canto; right: root.canto; top: root.canto; bottom: root.canto }
        source: Qt.resolvedUrl("../images/" + root.nome + ".png")
        smooth: true
    }
}
