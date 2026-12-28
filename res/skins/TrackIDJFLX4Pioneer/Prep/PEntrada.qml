import QtQuick
import "../Theme"

// Campo de texto: ENTER ou clicar fora grava, ESC desiste
Item {
    id: root

    property real u: 1
    property real tam: 13.5
    property string text: ""
    property string dica: ""
    property color corDica: "#777777"
    property alias maximo: campo.maximumLength
    // Avisa a cada letra (a busca)
    property bool aoVivo: false
    readonly property bool escrevendo: campo.activeFocus

    signal gravou(string valor)

    function abre() {
        campo.forceActiveFocus();
        campo.selectAll();
    }

    onTextChanged: if (!campo.activeFocus) campo.text = text

    TextInput {
        id: campo

        property bool desistiu: false

        anchors.fill: parent
        clip: true
        color: "#ececec"
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(8, Math.round(root.tam * root.u))
        renderType: Text.NativeRendering
        selectByMouse: true
        selectedTextColor: "#151515"
        selectionColor: "#f0912f"
        verticalAlignment: TextInput.AlignVCenter
        onActiveFocusChanged: {
            if (activeFocus) {
                desistiu = false;
            } else if (desistiu) {
                text = root.text;
            } else if (text !== root.text) {
                root.gravou(text);
            }
        }
        onTextEdited: if (root.aoVivo) root.gravou(text)
        Component.onCompleted: text = root.text
        Keys.onEscapePressed: {
            desistiu = true;
            if (root.aoVivo) {
                text = "";
                root.gravou("");
            }
            focus = false;
        }
        Keys.onEnterPressed: focus = false
        Keys.onReturnPressed: focus = false
    }
    PTexto {
        anchors.fill: parent
        color: root.corDica
        tam: root.tam
        text: root.dica
        u: root.u
        visible: campo.text === "" && !campo.activeFocus
    }
    MouseArea {
        acceptedButtons: Qt.NoButton
        anchors.fill: parent
        cursorShape: Qt.IBeamCursor
    }
}
