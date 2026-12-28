import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Tecla em relevo da tela PREPARATION, no encaixe preto do corpo. Acesa: a
// moldura laranja da controladora.
//  - com group/key: 1 enquanto apertada, inverte a cada clique (toggle)
//  - luz: outro controle que acende a tecla
//  - repete: segurando, o clique se repete
Item {
    id: root

    property real u: 1
    property string text: ""
    property real tam: 13
    property bool on: false
    property bool negrito: false
    property color cor: "#e4e4e4"
    property bool ativa: true
    // Acesa: a moldura e a letra; o ponto e a luz da gravacao
    property color moldura: "#f39a45"
    property color corAcesa: "#ffcb94"
    property bool ponto: false
    property bool pisca: false
    property bool repete: false
    property string group: ""
    property string key: ""
    property bool toggle: false
    property string luz: toggle ? key : ""
    readonly property bool acesa: on || (luz !== "" && luzProxy.value > 0)
    readonly property bool apertada: area.pressed && ativa

    signal clicked
    signal rightClicked

    opacity: ativa ? 1 : 0.45

    Mixxx.ControlProxy {
        id: proxy

        group: root.key !== "" ? root.group : "[App]"
        key: root.key !== "" ? root.key : "num_decks"
    }
    Mixxx.ControlProxy {
        id: luzProxy

        group: root.luz !== "" ? root.group : "[App]"
        key: root.luz !== "" ? root.luz : "num_decks"
    }
    // O brilho da tecla acesa no corpo
    Rectangle {
        anchors.fill: parent
        anchors.margins: -4 * root.u
        color: "transparent"
        border.color: Qt.alpha(root.moldura, 0.05)
        border.width: 4 * root.u
        radius: 11 * root.u
        visible: root.acesa
    }
    // O encaixe
    Rectangle {
        anchors.fill: parent
        anchors.bottomMargin: -Math.max(1, root.u)
        color: "#555555"
        radius: 7 * root.u
    }
    Rectangle {
        anchors.fill: parent
        color: "#0a0a0a"
        radius: 7 * root.u
    }
    // A tampa: a luz em cima e a sombra embaixo
    Rectangle {
        id: tampa

        readonly property real borda: 3 * root.u

        anchors.fill: parent
        anchors.margins: borda
        // O LED fica no meio da tecla: a moldura cai um pouco nas pontas
        gradient: Gradient {
            orientation: root.acesa ? Gradient.Horizontal : Gradient.Vertical

            GradientStop { color: root.acesa ? Qt.darker(root.moldura, 1.05) : "#6a6a6a"; position: 0 }
            GradientStop { color: root.acesa ? root.moldura : "#6a6a6a"; position: 0.42 }
            GradientStop { color: root.acesa ? Qt.darker(root.moldura, 1.07) : "#6a6a6a"; position: 1 }
        }
        radius: 5 * root.u

        Rectangle {
            readonly property real b: root.acesa ? Math.max(1.5, 2.4 * root.u) : 0

            anchors.fill: parent
            anchors.margins: b
            anchors.topMargin: root.acesa ? b : Math.max(1, 1.4 * root.u)
            radius: 4.6 * root.u
            gradient: Gradient {
                GradientStop { color: root.acesa ? "#2e1d11" : (root.apertada ? "#262626" : (area.containsMouse ? "#525252" : "#474747")); position: 0 }
                GradientStop { color: root.acesa ? "#24170d" : (root.apertada ? "#242424" : (area.containsMouse ? "#3e3e3e" : "#343434")); position: 0.18 }
                GradientStop { color: root.acesa ? "#1c120a" : (root.apertada ? "#222222" : (area.containsMouse ? "#323232" : "#2a2a2a")); position: 0.8 }
                GradientStop { color: root.acesa ? "#170f09" : "#181818"; position: 1 }
            }
        }
        Rectangle {
            anchors.fill: parent
            color: "#50000000"
            radius: parent.radius
            visible: root.apertada
        }
    }
    Rectangle {
        id: pontoLuz

        anchors.verticalCenter: parent.verticalCenter
        antialiasing: true
        color: "#ff3b34"
        height: 8 * root.u
        radius: height / 2
        visible: root.ponto
        width: height
        x: letra.x - width - 6 * root.u

        SequentialAnimation on opacity {
            alwaysRunToEnd: true
            loops: Animation.Infinite
            running: root.ponto && root.pisca

            NumberAnimation { duration: 500; to: 0.25 }
            NumberAnimation { duration: 500; to: 1 }
        }
    }
    PTexto {
        id: letra

        anchors.centerIn: parent
        anchors.horizontalCenterOffset: root.ponto ? 7 * root.u : 0
        anchors.verticalCenterOffset: root.apertada ? root.u : 0
        color: root.acesa ? root.corAcesa : root.cor
        font.bold: root.negrito
        horizontalAlignment: Text.AlignHCenter
        tam: root.tam
        text: root.text
        u: root.u
        width: Math.min(implicitWidth, root.width - 10 * root.u)
    }
    MouseArea {
        id: area

        property bool segurando: false

        function solta() {
            if (segurando) {
                segurando = false;
                proxy.value = 0;
            }
        }

        acceptedButtons: Qt.LeftButton | Qt.RightButton
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        enabled: root.ativa
        hoverEnabled: true
        onCanceled: solta()
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton) {
                root.rightClicked();
                return;
            }
            if (root.key !== "" && root.toggle)
                proxy.value = proxy.value > 0 ? 0 : 1;
            root.clicked();
        }
        onPressed: mouse => {
            if (mouse.button === Qt.LeftButton && root.key !== "" && !root.toggle) {
                segurando = true;
                proxy.value = 1;
            }
        }
        onReleased: solta()
    }
    Timer {
        interval: 110
        repeat: true
        running: root.repete && area.pressed && espera.passou
        onTriggered: root.clicked()
    }
    Timer {
        id: espera

        property bool passou: false

        interval: 400
        running: root.repete && area.pressed
        onRunningChanged: if (!running && !area.pressed) passou = false
        onTriggered: passou = true
    }
}
