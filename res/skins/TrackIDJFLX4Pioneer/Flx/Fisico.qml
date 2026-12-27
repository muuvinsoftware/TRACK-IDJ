import Mixxx 1.0 as Mixxx
import QtQuick

// Posicao de um knob ou fader: segue a peca da controladora enquanto ela se
// mexe, mesmo quando o programa ainda espera o fader "pegar" o valor. Quando
// o valor muda por outro caminho (mouse, sync, musica nova), segue o valor.
Item {
    id: root

    // Nome em [Flx4] (pos_trim_1...); vazio: so o valor do programa
    property string key: ""
    // O valor do programa, 0..1
    property real value: 0
    property bool physical: false
    property real movedAt: 0
    readonly property real shown: physical ? mirror.value : value

    function release() {
        physical = false;
    }

    visible: false
    onValueChanged: {
        // O proprio movimento tambem muda o valor: so conta o que vem depois
        if (physical && Date.now() - movedAt > 250)
            physical = false;
    }
    Component.onCompleted: physical = key !== "" && mirror.value >= 0

    Mixxx.ControlProxy {
        id: mirror

        group: root.key !== "" ? "[Flx4]" : "[App]"
        key: root.key !== "" ? root.key : "num_decks"
        onValueChanged: {
            if (root.key === "" || value < 0)
                return;
            root.movedAt = Date.now();
            root.physical = true;
        }
    }
}
