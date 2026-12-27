import QtQuick
import "../Theme"

// Uma peca do desenho (tampa de fader, luz acesa...), na posicao e no
// tamanho da foto. rx/ry/rw/rh sao as medidas do desenho (1280 x 709).
//
// As imagens tem 7680 pixels de largura para o desenho inteiro. Aqui cada uma
// e carregada ja no tamanho exato em que aparece, e comeca num pixel inteiro
// da tela: assim as letras e os tracos finos saem nitidos em Full HD e em 4K.
Image {
    id: root

    property real k: 1
    property real rx: 0
    property real ry: 0
    property real rw: 0
    property real rh: 0
    property string peca: ""
    // Onde o pai comeca, na janela
    property real originX: 0
    property real originY: 0
    readonly property real dpr: Theme.artPixelRatio

    function place() {
        if (!parent)
            return;
        const p = parent.mapToItem(null, 0, 0);
        originX = p.x;
        originY = p.y;
    }

    x: Math.round((originX + rx * k) * dpr) / dpr - originX
    y: Math.round((originY + ry * k) * dpr) / dpr - originY
    width: Math.max(1, Math.round(rw * k * dpr)) / dpr
    height: Math.max(1, Math.round(rh * k * dpr)) / dpr
    // So depois que a janela para de mudar de tamanho
    sourceSize.width: Math.max(1, Math.round(rw * Theme.artScale))
    sourceSize.height: Math.max(1, Math.round(rh * Theme.artScale))
    source: peca === "" || Theme.artScale <= 0 ? "" : Qt.resolvedUrl("../images/" + peca + ".png")
    smooth: true
    Component.onCompleted: place()

    Connections {
        target: Theme

        function onArtPlaced() {
            root.place();
        }
    }
}
