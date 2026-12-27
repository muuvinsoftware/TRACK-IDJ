import Mixxx 1.0 as Mixxx
import QtQuick

// Jog do desenho: arrastar faz scratch, a roda do mouse empurra a musica, e
// o simbolo do centro gira com a musica (33 1/3 rpm).
Item {
    id: root

    required property string group
    property real k: 1
    property int deckNumber: 1
    property bool loopAdjusting: false
    // Ajuste do loop, da tela ou da controladora
    property bool adjusting: loopAdjusting

    signal loopAdjustTurned(real degrees)

    Mixxx.ControlProxy { id: duration; group: root.group; key: "duration" }
    Mixxx.ControlProxy { id: position; group: root.group; key: "playposition" }
    Mixxx.ControlProxy { id: scratch; group: root.group; key: "scratch2" }
    Mixxx.ControlProxy { id: scratchOn; group: root.group; key: "scratch2_enable" }
    Mixxx.ControlProxy { id: nudge; group: root.group; key: "wheel" }

    // Giro que nao aparece na posicao da musica: a lateral do jog, o jog sem
    // musica no deck e o ajuste do loop (720 passos = uma volta)
    property real ticks: 0
    property real turned: 0
    readonly property real angle: (duration.value * position.value * 33.333 / 60 * 360 + turned) % 360

    Mixxx.ControlProxy { id: playing; group: root.group; key: "play" }
    Mixxx.ControlProxy {
        id: physicalJog

        group: "[Flx4]"
        key: "jog_" + root.deckNumber
        onValueChanged: {
            const moved = value - root.ticks;
            root.ticks = value;
            if (duration.value <= 0 || scratchOn.value <= 0 || root.adjusting)
                root.turned = (root.turned + moved / 2) % 360;
            moving.restart();
        }
        Component.onCompleted: root.ticks = value
    }
    Timer {
        id: moving

        interval: 1500
    }
    // Marca na borda do prato: mostra o giro com a musica tocando ou com o
    // jog em movimento, e some parada
    Item {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -9.8 * root.k
        rotation: root.angle
        opacity: playing.value > 0 || moving.running || mouseArea.pressed ? 1 : 0

        Behavior on opacity { NumberAnimation { duration: 250 } }

        Rectangle {
            x: -width / 2
            y: -142 * root.k
            width: 3 * root.k
            height: 22 * root.k
            radius: width / 2
            color: "#f0922e"
            antialiasing: true
        }
    }
    Peca {
        k: root.k
        peca: "simbolo"
        rx: 170.6 - 21
        ry: 170.4 - 21 - 10.2 // o centro do prato, na vista inclinada
        rw: 42
        rh: 42
        rotation: root.angle
    }
    MouseArea {
        id: mouseArea

        property real lastAngle: 0
        property real lastTime: 0
        property real speed: 0

        function angleAt(x, y) {
            return Math.atan2(y - height / 2, x - width / 2) * 180 / Math.PI;
        }
        function release() {
            stop.stop();
            scratch.value = 0;
            scratchOn.value = 0;
        }

        anchors.fill: parent
        anchors.topMargin: -9 * root.k
        anchors.bottomMargin: 9 * root.k
        containmentMask: QtObject {
            function contains(point: point): bool {
                const c = mouseArea.width / 2;
                return Math.hypot(point.x - c, point.y - c) <= c;
            }
        }
        onPressed: mouse => {
            lastAngle = angleAt(mouse.x, mouse.y);
            lastTime = Date.now();
            speed = 0;
            if (root.loopAdjusting)
                return;
            scratch.value = 0;
            scratchOn.value = 1;
        }
        onPositionChanged: mouse => {
            const angle = angleAt(mouse.x, mouse.y);
            const now = Date.now();
            let delta = angle - lastAngle;
            if (delta > 180)
                delta -= 360;
            else if (delta < -180)
                delta += 360;
            const seconds = Math.max(0.005, (now - lastTime) / 1000);
            lastAngle = angle;
            lastTime = now;
            moving.restart();
            if (root.loopAdjusting) {
                root.turned = (root.turned + delta) % 360;
                root.loopAdjustTurned(delta);
                return;
            }
            // scratch2 e a velocidade: 1 = uma volta em 1,8 s
            speed += 0.6 * (delta / 360 / seconds / (33.333 / 60) - speed);
            scratch.value = speed;
            stop.restart();
        }
        onReleased: release()
        onCanceled: release()
        onWheel: wheel => {
            if (root.loopAdjusting) {
                root.loopAdjustTurned(wheel.angleDelta.y / 120 * 10);
                return;
            }
            nudge.value = wheel.angleDelta.y / 120 * 0.5;
            nudgeReset.restart();
        }
    }
    // O disco para sob o mouse parado
    Timer {
        id: stop

        interval: 60
        onTriggered: {
            mouseArea.speed = 0;
            scratch.value = 0;
        }
    }
    Timer {
        id: nudgeReset

        interval: 120
        onTriggered: nudge.value = 0
    }
}
