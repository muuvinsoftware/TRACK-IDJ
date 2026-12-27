import QtQuick

// Um grupo de pecas do desenho aprovado que muda de lugar inteiro, sem mudar
// de forma: os filhos continuam nas medidas do desenho (1280 x 709). A caixa
// ax/ay/aw/ah e a parte do desenho que o grupo mostra; cx e topo dizem onde
// ela fica no painel, na mesma medida.
Item {
    property real k: 1
    property string art: ""
    property real ax: 0
    property real ay: 0
    property real aw: 0
    property real ah: 0
    property real cx: 0
    property real topo: 0
    // A foto de fundo, para o que tem que cair exatamente em cima dela
    readonly property alias fundo: fundoArt

    x: Math.round((cx - ax - aw / 2) * k)
    y: Math.round((topo - ay) * k)

    Peca { id: fundoArt; k: parent.k; peca: parent.art; rx: parent.ax; ry: parent.ay; rw: parent.aw; rh: parent.ah }
}
