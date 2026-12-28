import Mixxx 1.0 as Mixxx
import QtQuick
import "../Flx" as Flx
import "../Theme"
import "../Waveforms" as Waveforms

// PREPARATION: a tela para preparar as musicas uma por uma, no deck 1. Ela so
// existe enquanto esta aberta (MainWindow cria e apaga). Medidas do desenho
// aprovado: 1766 x 982; o que a janela tem a mais vai para a lista, para a
// onda e para o espaco entre as partes.
Item {
    id: root

    readonly property var prep: Mixxx.Preparation
    readonly property string deck: "[Channel1]"
    readonly property real u: Math.max(0.3, Math.min(width / 1766, height / 982))
    readonly property real larg: width / u
    readonly property real alt: height / u
    readonly property real sobraX: Math.max(0, larg - 1766)
    readonly property real sobraY: Math.max(0, alt - 982)
    // As partes da linha dos botoes
    readonly property real vao: sobraX / 5
    readonly property real corpoY: 330 + sobraY * 0.35
    readonly property real listaY: corpoY + 288
    readonly property bool tem: prep.currentId > 0 && info.title !== undefined
    readonly property var info: prep.info
    readonly property real taxa: taxaProxy.value > 0 ? taxaProxy.value : 44100
    readonly property real quadros: amostras.value / 2
    readonly property real quadro: Math.max(0, posicao.value) * quadros
    property int modo: 0
    property int aba: 0

    function tempo(segundos, milesimos) {
        const t = Math.max(0, segundos);
        const m = Math.floor(t / 60);
        const s = t - m * 60;
        return m + ":" + (milesimos ? s.toFixed(3).padStart(6, "0") : Math.floor(s).toString().padStart(2, "0"));
    }
    function corHex(valor) {
        return "#" + Math.round(valor).toString(16).padStart(6, "0");
    }
    // Tira o cursor do campo de texto
    function largaTexto() {
        foco.forceActiveFocus();
    }

    Mixxx.ControlProxy { id: posicao; group: root.deck; key: "playposition" }
    Mixxx.ControlProxy { id: amostras; group: root.deck; key: "track_samples" }
    Mixxx.ControlProxy { id: taxaProxy; group: root.deck; key: "track_samplerate" }
    Mixxx.ControlProxy { id: compasso; group: root.deck; key: "bar_current" }
    Mixxx.ControlProxy { id: batida; group: root.deck; key: "bar_beat" }
    Mixxx.ControlProxy { id: resta; group: root.deck; key: "time_remaining" }
    Mixxx.ControlProxy { id: bpm; group: root.deck; key: "bpm" }
    Mixxx.ControlProxy { id: alinhando; group: root.deck; key: "beats_align_running" }
    Mixxx.ControlProxy { id: podeDesfazer; group: root.deck; key: "beats_undo_possible" }
    Mixxx.ControlProxy { id: zoom; group: root.deck; key: "waveform_zoom" }
    Mixxx.ControlProxy { id: desenhoOnda; group: "[Skin]"; key: "core_waveform_colors" }
    Mixxx.ControlProxy { id: timbre; group: "[Preparation]"; key: "metronome_tone" }
    Mixxx.ControlProxy { id: volume; group: "[Preparation]"; key: "metronome_volume" }

    // O zoom dos decks volta ao que era
    property real zoomAntes: 0

    Component.onCompleted: zoomAntes = zoom.value
    Component.onDestruction: if (zoomAntes > 0) zoom.value = zoomAntes

    Item {
        id: foco

        focus: true
    }
    MouseArea {
        anchors.fill: parent
        onPressed: root.largaTexto()
    }

    component Rotulo: PTexto {
        color: "#a2a2a2"
        font.letterSpacing: 0.6 * root.u
        tam: 11.5
        u: root.u
    }
    component Risco: Rectangle {
        color: "#161616"
        width: Math.max(1, 2 * root.u)

        Rectangle {
            anchors.left: parent.right
            color: "#4c4c4c"
            height: parent.height
            width: Math.max(1, root.u)
        }
    }
    component Estrelas: Row {
        id: estrelas

        property int nota: 0
        property real tam: 14
        property bool clica: false

        signal escolheu(int nota)

        spacing: tam * 0.16 * root.u

        Repeater {
            model: 5

            PTexto {
                required property int index

                color: index < estrelas.nota ? "#f0912f" : "#454545"
                tam: estrelas.tam
                text: "★"
                u: root.u

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    enabled: estrelas.clica
                    onClicked: estrelas.escolheu(parent.index + 1)
                }
            }
        }
    }

    // ---------------- a musica ----------------
    PVisor {
        id: cabeca

        height: 62 * root.u
        u: root.u
        width: root.width

        Rectangle {
            color: "#242424"
            height: 50 * root.u
            radius: 3 * root.u
            width: height
            x: 6 * root.u
            y: 6 * root.u

            Image {
                anchors.fill: parent
                asynchronous: true
                cache: false
                fillMode: Image.PreserveAspectCrop
                source: root.tem ? root.info.cover : ""
                sourceSize: Qt.size(160, 160)
            }
        }
        PTexto {
            font.bold: true
            height: 32 * root.u
            tam: 22
            text: root.tem ? root.info.title : "Choose a track from the list"
            u: root.u
            width: (560 + root.sobraX * 0.5) * root.u
            x: 72 * root.u
            y: 4 * root.u
        }
        PTexto {
            color: "#a9a9a9"
            height: 20 * root.u
            tam: 14
            text: root.tem ? root.info.artist : ""
            u: root.u
            width: (560 + root.sobraX * 0.5) * root.u
            x: 72 * root.u
            y: 36 * root.u
        }
        Estrelas {
            anchors.verticalCenter: parent.verticalCenter
            clica: true
            nota: root.tem ? root.info.rating : 0
            onEscolheu: nota => root.prep.setRating(nota)
            tam: 23
            visible: root.tem
            x: (656 + root.sobraX * 0.5) * root.u
        }
        Repeater {
            model: [[900, "BARS"], [1000, "NEXT CUE"], [1130, "REMAIN"], [1250, "KEY"], [1400, "GRID"]]

            Item {
                id: numero

                required property int index
                required property var modelData

                visible: root.tem
                x: (modelData[0] + root.sobraX * 0.8) * root.u

                Rotulo {
                    height: 16 * root.u
                    text: numero.modelData[1]
                    y: 8 * root.u
                }
                PTexto {
                    color: numero.index === 4 ? (root.prep.currentGrid < 0 ? "#8d8d8d" : root.prep.currentGrid >= 85 ? "#c3e01c" : "#ff6a5e") : "#e8e8e8"
                    font.bold: true
                    height: 28 * root.u
                    tam: 19
                    text: numero.index === 0 ? (compasso.value > 0 ? compasso.value + "." + batida.value : "--")
                            : numero.index === 1 ? proximo.texto
                            : numero.index === 2 ? "−" + root.tempo(resta.value, false)
                            : numero.index === 3 ? (root.info.key || "--")
                            : root.prep.currentGrid < 0 ? "--" : root.prep.currentGrid + "%"
                    u: root.u
                    y: 25 * root.u
                }
            }
        }
        PTexto {
            anchors.right: parent.right
            anchors.rightMargin: 24 * root.u
            color: "#f0912f"
            font.bold: true
            height: parent.height
            tam: 41
            text: root.tem && bpm.value > 0 ? bpm.value.toFixed(2) : "--"
            u: root.u
        }
    }
    // Quantos compassos ate o proximo cue
    QtObject {
        id: proximo

        readonly property real agora: root.quadro / root.taxa
        readonly property string texto: {
            const pontos = root.prep.points;
            if (bpm.value <= 0)
                return "--";
            for (let i = 0; i < pontos.length; ++i) {
                const falta = pontos[i].seconds - agora;
                if (falta > 0.02) {
                    const compassos = falta * bpm.value / 240;
                    return compassos >= 1 ? Math.round(compassos) + (Math.round(compassos) === 1 ? " bar" : " bars") : Math.max(1, Math.round(compassos * 4)) + (Math.round(compassos * 4) <= 1 ? " beat" : " beats");
                }
            }
            return "--";
        }
    }

    // ---------------- a musica inteira e as frases ----------------
    PVisor {
        id: inteira

        cor: "#000000"
        height: 66 * root.u
        u: root.u
        width: root.width
        y: 72 * root.u

        Waveforms.ProOverview {
            group: root.deck
            height: 48 * root.u
            width: parent.width
        }
        Repeater {
            model: root.prep.phrases

            Rectangle {
                id: frase

                required property var modelData
                readonly property color tom: ["#5a5a5a", "#5a5a5a", "#7d5c30", "#d07a26", "#444444", "#5a5a5a"][modelData.kind]

                gradient: Gradient {
                    GradientStop { color: frase.tom; position: 0 }
                    GradientStop { color: Qt.darker(frase.tom, 1.7); position: 1 }
                }
                height: 17 * root.u
                width: Math.max(1, (modelData.end - modelData.start) * inteira.width - 2 * root.u)
                x: modelData.start * inteira.width
                y: 49 * root.u

                PTexto {
                    anchors.fill: parent
                    anchors.leftMargin: 7 * root.u
                    color: "#f4f4f4"
                    elide: Text.ElideNone
                    clip: true
                    tam: 10.5
                    text: frase.modelData.name
                    u: root.u
                    visible: implicitWidth + 9 * root.u < frase.width
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.prep.goTo(frase.modelData.start * root.quadros)
                }
            }
        }
    }

    // ---------------- a onda grande ----------------
    PVisor {
        id: onda

        cor: "#000000"
        height: root.corpoY * root.u - y - 18 * root.u
        u: root.u
        width: root.width - 82 * root.u
        y: 148 * root.u

        Waveforms.ProWaveformDisplay {
            anchors.fill: parent
            group: root.deck
        }
        Rectangle {
            color: "#ffffff"
            height: parent.height
            width: Math.max(2, Math.round(2.4 * root.u))
            x: Math.round(parent.width * Mixxx.Config.waveformPlayMarkerPosition - width / 2)
        }
    }
    // O desenho da onda e o zoom, ao lado: nada em cima da onda
    Column {
        id: teclasOnda

        readonly property real alta: (onda.height - 3 * spacing) / 4

        spacing: 6 * root.u
        width: 74 * root.u
        x: root.width - width
        y: onda.y

        PTecla {
            id: teclaOnda

            height: teclasOnda.alta
            on: menuOnda.visible
            onClicked: menuOnda.visible = true
            tam: 11
            text: "WAVE ▾"
            u: root.u
            width: parent.width
        }
        PTecla { height: teclasOnda.alta; onClicked: zoom.value = Math.max(1, zoom.value - 1); tam: 18; text: "+"; u: root.u; width: parent.width }
        PTecla { height: teclasOnda.alta; onClicked: zoom.value = Math.min(10, zoom.value + 1); tam: 18; text: "−"; u: root.u; width: parent.width }
        PTecla { group: root.deck; height: teclasOnda.alta; key: "waveform_zoom_set_default"; tam: 11; text: "RST"; u: root.u; width: parent.width }
    }

    // ---------------- os botoes ----------------
    Item {
        id: corpo

        height: 272 * root.u
        width: root.width
        y: root.corpoY * root.u

        Repeater {
            model: [[272, 1], [762, 2], [1248, 3], [1426, 4], [1512, 5]]

            Risco {
                required property var modelData

                height: 282 * root.u
                x: (modelData[0] + (modelData[1] - 0.5) * root.vao) * root.u
                y: -8 * root.u
            }
        }

        // CUE, PLAY, trocar de musica e pular batidas
        Item {
            id: transporte

            property int pulo: 4
            readonly property var pulos: [1, 2, 4, 8, 16, 32]

            Repeater {
                model: ["cue", "play"]

                Item {
                    id: redonda

                    required property int index
                    required property string modelData
                    readonly property real k: root.u * 140 / 88

                    x: (2 + index * 122) * root.u
                    y: -10 * root.u

                    Flx.Peca { k: redonda.k; peca: redonda.modelData; rh: 72; rw: 72; rx: 8; ry: 8 }
                    Flx.Tecla {
                        group: root.deck
                        k: redonda.k
                        key: redonda.index === 0 ? "cue_default" : "play"
                        rh: 72
                        round: true
                        rw: 72
                        rx: 8
                        ry: 8
                        toggle: redonda.index === 1
                    }
                }
            }
            Rotulo { height: 16 * root.u; horizontalAlignment: Text.AlignHCenter; text: "TRACK"; width: 240 * root.u; x: 10 * root.u; y: 130 * root.u }
            PTecla { height: 42 * root.u; onClicked: root.prep.step(-1); tam: 15; text: "❙◀"; u: root.u; width: 116 * root.u; x: 10 * root.u; y: 150 * root.u }
            PTecla { height: 42 * root.u; onClicked: root.prep.step(1); tam: 15; text: "▶❙"; u: root.u; width: 116 * root.u; x: 134 * root.u; y: 150 * root.u }
            Rotulo { height: 16 * root.u; horizontalAlignment: Text.AlignHCenter; text: "BEAT JUMP"; width: 240 * root.u; x: 10 * root.u; y: 204 * root.u }
            PTecla { group: root.deck; height: 42 * root.u; key: "beatjump_" + transporte.pulos[transporte.pulo] + "_backward"; tam: 14; text: "◀"; u: root.u; width: 74 * root.u; x: 10 * root.u; y: 224 * root.u }
            PTecla {
                height: 42 * root.u
                onClicked: transporte.pulo = (transporte.pulo + 1) % transporte.pulos.length
                onRightClicked: transporte.pulo = (transporte.pulo + transporte.pulos.length - 1) % transporte.pulos.length
                tam: 14
                text: transporte.pulos[transporte.pulo]
                u: root.u
                width: 74 * root.u
                x: 93 * root.u
                y: 224 * root.u
            }
            PTecla { group: root.deck; height: 42 * root.u; key: "beatjump_" + transporte.pulos[transporte.pulo] + "_forward"; tam: 14; text: "▶"; u: root.u; width: 74 * root.u; x: 176 * root.u; y: 224 * root.u }
        }

        // Os 8 pads
        Item {
            id: pads

            readonly property int fraseAgora: {
                if (root.modo !== 3 || root.quadros <= 0)
                    return 0;
                const onde = (root.quadro + 1) / root.quadros;
                const frases = root.prep.phrases;
                let tipo = 0;
                for (let i = 0; i < frases.length && frases[i].start <= onde; ++i)
                    tipo = frases[i].kind;
                return tipo;
            }

            x: (298 + root.vao) * root.u

            Repeater {
                model: ["HOT CUE", "MEMORY", "LOOP", "PHRASE"]

                PTecla {
                    required property int index
                    required property string modelData

                    height: 32 * root.u
                    on: root.modo === index
                    onClicked: root.modo = index
                    tam: 12.5
                    text: modelData
                    u: root.u
                    width: 90 * root.u
                    x: (index * 112 - 2) * root.u
                    y: -2 * root.u
                }
            }
            Repeater {
                model: 8

                Item {
                    id: pad

                    required property int index
                    readonly property real k: root.u * 86 / 52
                    readonly property var guardado: root.prep.memory[index]
                    readonly property var laco: ["loop_in", "loop_out", "reloop_toggle", "beatloop_1_toggle", "beatloop_4_toggle", "beatloop_8_toggle", "beatloop_16_toggle", "beatloop_32_toggle"][index]
                    readonly property string nome: root.modo === 0 ? (hot.value > 0 ? root.prep.hotcueNames[index] : "")
                            : root.modo === 1 ? (guardado.used ? guardado.name : "Empty")
                            : root.modo === 2 && index > 2 ? (index === 3 ? "beat" : "beats") : ""
                    readonly property string marca: root.modo < 2 ? String(index + 1)
                            : root.modo === 2 ? ["IN", "OUT", "EXIT", "1", "4", "8", "16", "32"][index]
                            : ["INTRO", "UP", "DROP", "DOWN", "OUTRO", "CUT", "◀", "▶"][index]
                    readonly property bool acesa: root.tem && (root.modo === 0 ? hot.value > 0
                            : root.modo === 1 ? guardado.used
                            : root.modo === 2 ? (index < 3 ? lacoLigado.value > 0 : lacoTamanho.value > 0)
                            : index + 1 === pads.fraseAgora)

                    height: 87 * root.u
                    width: 86 * root.u
                    x: (5 + (index % 4) * 112) * root.u
                    y: (40 + Math.floor(index / 4) * 95) * root.u

                    Mixxx.ControlProxy { id: hot; group: root.deck; key: "hotcue_" + (pad.index + 1) + "_status" }
                    Mixxx.ControlProxy { id: hotCor; group: root.deck; key: "hotcue_" + (pad.index + 1) + "_color" }
                    Mixxx.ControlProxy { id: lacoLigado; group: root.deck; key: "loop_enabled" }
                    Mixxx.ControlProxy { id: lacoTamanho; group: root.deck; key: "beatloop_" + [1, 1, 1, 1, 4, 8, 16, 32][pad.index] + "_enabled" }

                    Flx.Peca {
                        k: pad.k
                        peca: toque.pressed ? "borrachaperta" : pad.acesa ? "borrachaluz" : "borracha"
                        rh: 53
                        rw: 52
                    }
                    PTexto {
                        anchors.horizontalCenter: parent.horizontalCenter
                        color: root.modo === 0 ? (hot.value > 0 && hotCor.value >= 0 ? root.corHex(hotCor.value) : "#7a7a7a")
                                : root.modo === 1 ? (pad.guardado.used ? "#f0912f" : "#6a6a6a") : "#ffb866"
                        font.bold: true
                        height: 28 * root.u
                        tam: pad.marca.length > 3 ? 15 : pad.marca.length > 2 ? 17 : 23
                        text: pad.marca
                        u: root.u
                        y: (pad.nome === "" ? 29 : 18) * root.u
                    }
                    PTexto {
                        anchors.horizontalCenter: parent.horizontalCenter
                        color: "#d6d6d6"
                        height: 18 * root.u
                        horizontalAlignment: Text.AlignHCenter
                        tam: 12.5
                        text: pad.nome
                        u: root.u
                        width: 60 * root.u
                        y: 48 * root.u
                    }
                    // HOT CUE e LOOP: os mesmos controles dos pads da controladora
                    Mixxx.ControlProxy {
                        id: acao

                        group: root.deck
                        key: root.modo === 2 ? pad.laco : "hotcue_" + (pad.index + 1) + "_activate"
                    }
                    MouseArea {
                        id: toque

                        property bool preso: false

                        function solta() {
                            if (preso) {
                                preso = false;
                                acao.value = 0;
                            }
                        }

                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        enabled: root.tem
                        onCanceled: solta()
                        onClicked: mouse => {
                            if (mouse.button === Qt.RightButton) {
                                if (root.modo === 0)
                                    root.prep.deletePoint("hot", pad.index);
                                else if (root.modo === 1)
                                    root.prep.deleteMemory(pad.index);
                                else if (root.modo === 3 && pad.index === 5)
                                    root.prep.resetPhrases();
                                return;
                            }
                            if (root.modo === 1) {
                                root.prep.memoryPad(pad.index);
                            } else if (root.modo === 3) {
                                if (pad.index < 5)
                                    root.prep.setPhrase(pad.index + 1);
                                else if (pad.index === 5)
                                    root.prep.cutPhrase();
                                else
                                    root.prep.stepPhrase(pad.index === 6 ? -1 : 1);
                            }
                        }
                        onPressed: mouse => {
                            if (mouse.button === Qt.LeftButton && (root.modo === 0 || root.modo === 2)) {
                                preso = true;
                                acao.value = 1;
                            }
                        }
                        onReleased: solta()
                    }
                }
            }
            PTecla { ativa: root.tem; group: root.deck; height: 34 * root.u; key: "suggest_cues"; text: "SUGGEST CUES"; u: root.u; width: 216 * root.u; x: -2 * root.u; y: 236 * root.u }
            PTecla { group: root.deck; height: 34 * root.u; key: "quantize"; text: "QUANTIZE"; toggle: true; u: root.u; width: 216 * root.u; x: 222 * root.u; y: 236 * root.u }
        }

        // A grade
        Item {
            id: grade

            x: (788 + 2 * root.vao) * root.u

            Rotulo { color: "#e6e6e6"; height: 20 * root.u; tam: 13; text: "BEAT GRID" }
            PTecla { height: 30 * root.u; on: root.prep.wholeTrack; onClicked: root.prep.wholeTrack = true; tam: 11.5; text: "WHOLE TRACK"; u: root.u; width: 110 * root.u; x: 206 * root.u; y: -4 * root.u }
            PTecla { height: 30 * root.u; on: !root.prep.wholeTrack; onClicked: root.prep.wholeTrack = false; tam: 11.5; text: "FROM HERE"; u: root.u; width: 110 * root.u; x: 324 * root.u; y: -4 * root.u }
            // Um clique: 1 ms; segurando repete; botao direito: 5 ms
            PTecla { ativa: root.tem; height: 44 * root.u; onClicked: root.prep.moveGrid(-1); onRightClicked: root.prep.moveGrid(-5); repete: true; tam: 14; text: "◀"; u: root.u; width: 82 * root.u; y: 44 * root.u }
            PTecla { ativa: root.tem; height: 44 * root.u; onClicked: root.prep.moveGrid(1); onRightClicked: root.prep.moveGrid(5); repete: true; tam: 14; text: "▶"; u: root.u; width: 82 * root.u; x: 88 * root.u; y: 44 * root.u }
            PTecla { ativa: root.tem; height: 44 * root.u; onClicked: root.prep.scaleGrid(0.5); tam: 17; text: "½"; u: root.u; width: 82 * root.u; x: 176 * root.u; y: 44 * root.u }
            PTecla { ativa: root.tem; height: 44 * root.u; onClicked: root.prep.scaleGrid(2); tam: 15; text: "×2"; u: root.u; width: 82 * root.u; x: 264 * root.u; y: 44 * root.u }
            PTecla { ativa: root.tem; height: 44 * root.u; onClicked: root.prep.tapGrid(); text: "TAP"; u: root.u; width: 82 * root.u; x: 352 * root.u; y: 44 * root.u }
            Rotulo { height: 16 * root.u; horizontalAlignment: Text.AlignHCenter; text: "MOVE"; width: 170 * root.u; y: 91 * root.u }
            Rotulo { height: 16 * root.u; horizontalAlignment: Text.AlignHCenter; text: "TEMPO"; width: 258 * root.u; x: 176 * root.u; y: 91 * root.u }
            PTecla { ativa: root.tem; height: 48 * root.u; onClicked: root.prep.setGrid(); tam: 14; text: "SET"; u: root.u; width: 82 * root.u; y: 112 * root.u }
            PTecla { ativa: root.tem; cor: "#ff7468"; group: root.deck; height: 48 * root.u; key: "beats_set_bar_start"; luz: "beats_align_running"; negrito: true; tam: 18; text: alinhando.value > 0 ? "ALIGNING…" : "ALIGN"; u: root.u; width: 170 * root.u; x: 88 * root.u; y: 112 * root.u }
            PTecla { ativa: root.tem && podeDesfazer.value > 0; group: root.deck; height: 48 * root.u; key: "beats_undo_adjustment"; tam: 14; text: "UNDO"; u: root.u; width: 82 * root.u; x: 264 * root.u; y: 112 * root.u }
            PTecla { ativa: root.tem; group: root.deck; height: 48 * root.u; key: "bpmlock"; tam: 14; text: "LOCK"; toggle: true; u: root.u; width: 82 * root.u; x: 352 * root.u; y: 112 * root.u }
            Rotulo { height: 16 * root.u; text: root.prep.gridBusy ? "GRID CHECK…" : "GRID CHECK"; y: 174 * root.u }
            Repeater {
                model: root.prep.gridSpots

                PVisor {
                    id: ponto

                    required property int index
                    required property var modelData
                    readonly property int ms: Math.round(modelData.ms)
                    readonly property int luz: Math.max(-3, Math.min(3, Math.round(modelData.ms / 3)))

                    height: 70 * root.u
                    u: root.u
                    width: 104 * root.u
                    x: index * 110 * root.u
                    y: 196 * root.u

                    Rotulo { height: 20 * root.u; text: ponto.index === 0 ? "START" : ponto.modelData.seconds > 0 ? root.tempo(ponto.modelData.seconds, false) : "--"; x: 9 * root.u; y: 6 * root.u }
                    PTexto {
                        anchors.right: parent.right
                        anchors.rightMargin: 8 * root.u
                        font.bold: true
                        height: 20 * root.u
                        tam: 14.5
                        text: !ponto.modelData.measured ? "--" : (ponto.ms > 0 ? "+" : ponto.ms < 0 ? "−" : "") + Math.abs(ponto.ms) + " ms"
                        u: root.u
                        y: 5 * root.u
                    }
                    Row {
                        spacing: 3.4 * root.u
                        x: 9 * root.u
                        y: 38 * root.u

                        Repeater {
                            model: 7

                            Rectangle {
                                required property int index
                                readonly property bool acesa: ponto.modelData.measured && index - 3 === ponto.luz
                                readonly property color tom: Math.abs(index - 3) < 2 ? "#c3e01c" : Math.abs(index - 3) === 2 ? "#f0912f" : "#ff3b2e"

                                color: acesa ? tom : Qt.darker(tom, 6)
                                height: 20 * root.u
                                radius: 2 * root.u
                                width: 9 * root.u
                            }
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: if (root.tem) root.prep.goTo(ponto.modelData.seconds * root.taxa)
                    }
                }
            }
        }

        // O metronomo
        Item {
            x: (1272 + 3 * root.vao) * root.u

            Rotulo { height: 18 * root.u; horizontalAlignment: Text.AlignHCenter; text: "METRONOME"; width: 130 * root.u }
            Image {
                height: 128 * root.u
                smooth: true
                source: Qt.resolvedUrl("../images/prepknob.png")
                sourceSize: Qt.size(Math.round(128 * root.u * Math.max(1, Theme.artPixelRatio)), Math.round(128 * root.u * Math.max(1, Theme.artPixelRatio)))
                width: 128 * root.u
                x: root.u
                y: 24 * root.u
            }
            Flx.Knob { cx: 65; cy: 88; group: "[Preparation]"; k: root.u; key: "metronome_volume"; r: 49; resetParameter: 0.65 }
            Rotulo { height: 16 * root.u; horizontalAlignment: Text.AlignHCenter; text: "VOLUME  " + Math.round(volume.value * 100) + "%"; width: 130 * root.u; y: 148 * root.u }
            PTecla { group: "[Preparation]"; height: 46 * root.u; key: "metronome"; tam: 15; text: "CLICK"; toggle: true; u: root.u; width: 130 * root.u; y: 172 * root.u }
            PTecla { height: 40 * root.u; onClicked: timbre.value = (Math.round(timbre.value) + 1) % 3; text: "TONE " + (Math.round(timbre.value) + 1); u: root.u; width: 130 * root.u; y: 226 * root.u }
        }

        // O nivel
        Item {
            x: (1428 + 4 * root.vao) * root.u

            Rotulo { height: 18 * root.u; horizontalAlignment: Text.AlignHCenter; text: "LEVEL"; width: 82 * root.u }
            PVisor {
                height: 222 * root.u
                u: root.u
                width: 54 * root.u
                x: 14 * root.u
                y: 24 * root.u

                PNivel { height: 208 * root.u; key: "vu_meter_left"; u: root.u; width: 16 * root.u; x: 9 * root.u; y: 8 * root.u }
                PNivel { height: 208 * root.u; key: "vu_meter_right"; u: root.u; width: 16 * root.u; x: 29 * root.u; y: 8 * root.u }
            }
            Rotulo { height: 16 * root.u; horizontalAlignment: Text.AlignHCenter; text: "L"; width: 26 * root.u; x: 18 * root.u; y: 252 * root.u }
            Rotulo { height: 16 * root.u; horizontalAlignment: Text.AlignHCenter; text: "R"; width: 26 * root.u; x: 38 * root.u; y: 252 * root.u }
        }

        // O visor: cues, dados e etiquetas
        Item {
            id: visor

            x: root.width - 238 * root.u

            Repeater {
                model: ["CUES", "INFO", "TAGS"]

                PTecla {
                    required property int index
                    required property string modelData

                    height: 30 * root.u
                    on: root.aba === index
                    onClicked: {
                        root.largaTexto();
                        root.aba = index;
                    }
                    tam: 12
                    text: modelData
                    u: root.u
                    width: 78 * root.u
                    x: index * 80 * root.u
                    y: -4 * root.u
                }
            }
            PVisor {
                height: 230 * root.u
                u: root.u
                width: 238 * root.u
                y: 36 * root.u

                ListView {
                    anchors.fill: parent
                    anchors.topMargin: 4 * root.u
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true
                    model: root.prep.points
                    visible: root.aba === 0

                    delegate: Item {
                        id: cue

                        required property var modelData

                        height: 37 * root.u
                        width: ListView.view.width

                        Rectangle { anchors.bottom: parent.bottom; color: "#242424"; height: 1; width: parent.width }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.prep.goToPoint(cue.modelData.kind, cue.modelData.index)
                        }
                        Rectangle { anchors.verticalCenter: parent.verticalCenter; color: cue.modelData.color; height: 14 * root.u; radius: 3 * root.u; width: height; x: 10 * root.u }
                        PTexto { height: parent.height; tam: 13; text: root.tempo(cue.modelData.seconds, true); u: root.u; x: 32 * root.u }
                        PEntrada {
                            id: nomeCue

                            dica: "Name"
                            height: parent.height
                            maximo: 32
                            onGravou: valor => root.prep.renamePoint(cue.modelData.kind, cue.modelData.index, valor)
                            tam: 13
                            text: cue.modelData.name
                            u: root.u
                            width: (cue.modelData.loop ? 66 : 104) * root.u
                            x: 104 * root.u
                        }
                        PTexto { color: "#c3e01c"; height: parent.height; tam: 10; text: "LOOP"; u: root.u; visible: cue.modelData.loop; x: 176 * root.u }
                        PTexto {
                            color: apaga.containsMouse ? "#ff6a5e" : "#8d8d8d"
                            height: parent.height
                            horizontalAlignment: Text.AlignHCenter
                            tam: 15
                            text: "×"
                            u: root.u
                            width: 26 * root.u
                            x: 210 * root.u

                            MouseArea {
                                id: apaga

                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                hoverEnabled: true
                                onClicked: root.prep.deletePoint(cue.modelData.kind, cue.modelData.index)
                            }
                        }
                    }

                    PTexto {
                        anchors.centerIn: parent
                        color: "#777777"
                        text: "No cues"
                        u: root.u
                        visible: root.prep.points.length === 0
                    }
                }
                Item {
                    anchors.fill: parent
                    visible: root.aba === 1 && root.tem

                    Repeater {
                        model: ["Genre", "Color", "Comment", "File", "Audio", "Added"]

                        PTexto {
                            required property int index
                            required property string modelData

                            color: "#8d8d8d"
                            height: 37 * root.u
                            text: modelData
                            u: root.u
                            x: 12 * root.u
                            y: (4 + index * 37) * root.u
                        }
                    }
                    PEntrada { corDica: "#ffb866"; dica: "Add a genre"; height: 37 * root.u; onGravou: valor => root.prep.setGenre(valor); text: root.info.genre || ""; u: root.u; width: 142 * root.u; x: 88 * root.u; y: 4 * root.u }
                    Item {
                        height: 37 * root.u
                        width: 142 * root.u
                        x: 88 * root.u
                        y: 41 * root.u

                        Rectangle { anchors.verticalCenter: parent.verticalCenter; border.color: "#5a5a5a"; border.width: root.info.color >= 0 ? 0 : 1; color: root.info.color >= 0 ? root.corHex(root.info.color) : "transparent"; height: 16 * root.u; radius: 3 * root.u; width: 40 * root.u }
                        PTexto { color: "#ffb866"; height: parent.height; tam: 13.5; text: root.info.color >= 0 ? "" : "Choose"; u: root.u; x: 48 * root.u }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: menuCor.visible = true }
                    }
                    PEntrada { corDica: "#ffb866"; dica: "Add a comment"; height: 37 * root.u; onGravou: valor => root.prep.setComment(valor); text: root.info.comment || ""; u: root.u; width: 142 * root.u; x: 88 * root.u; y: 78 * root.u }
                    PTexto { elide: Text.ElideMiddle; height: 37 * root.u; tam: 13.5; text: root.info.file || ""; u: root.u; width: 142 * root.u; x: 88 * root.u; y: 115 * root.u }
                    PTexto { height: 37 * root.u; tam: 12.5; text: root.info.audio || ""; u: root.u; width: 146 * root.u; x: 88 * root.u; y: 152 * root.u }
                    PTexto { height: 37 * root.u; tam: 13.5; text: root.info.added || ""; u: root.u; width: 142 * root.u; x: 88 * root.u; y: 189 * root.u }
                }
                Flickable {
                    id: etiquetas

                    anchors.fill: parent
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true
                    contentHeight: (24 + Math.ceil((root.prep.allTags.length + 1) / 2) * 54) * root.u
                    visible: root.aba === 2 && root.tem

                    Repeater {
                        model: etiquetas.visible ? root.prep.allTags.concat(["+"]) : []

                        PTecla {
                            id: etiqueta

                            required property int index
                            required property string modelData
                            readonly property bool nova: index === root.prep.allTags.length

                            height: 44 * root.u
                            on: !nova && root.prep.tags.indexOf(modelData) >= 0
                            onClicked: {
                                if (nova) {
                                    novaEtiqueta.visible = true;
                                    novaEtiqueta.abre();
                                } else {
                                    root.prep.setTag(modelData, !on);
                                }
                            }
                            tam: nova ? 18 : 14
                            text: nova && novaEtiqueta.visible ? "" : modelData
                            u: root.u
                            width: 107 * root.u
                            x: (10 + (index % 2) * 111) * root.u
                            y: (12 + Math.floor(index / 2) * 54) * root.u
                        }
                    }
                    PEntrada {
                        id: novaEtiqueta

                        readonly property int casa: root.prep.allTags.length

                        height: 44 * root.u
                        maximo: 24
                        onEscrevendoChanged: if (!escrevendo) visible = false
                        onGravou: valor => {
                            root.prep.setTag(valor, true);
                        }
                        u: root.u
                        visible: false
                        width: 90 * root.u
                        x: (18 + (casa % 2) * 111) * root.u
                        y: (12 + Math.floor(casa / 2) * 54) * root.u
                        z: 2
                    }
                }
            }
        }
    }

    // ---------------- a lista ----------------
    Item {
        id: navega

        readonly property real larguraLista: root.larg - 386

        height: root.height - y
        width: root.width
        y: root.listaY * root.u

        Risco { height: parent.height; x: (root.larg - 364) * root.u }
        Repeater {
            model: [["TO PREPARE", 0, 146], ["READY", 154, 112], ["ALL", 274, 92]]

            PTecla {
                required property int index
                required property var modelData

                height: 34 * root.u
                on: root.prep.stage === index
                onClicked: root.prep.stage = index
                text: modelData[0] + "  " + [root.prep.prepareCount, root.prep.readyCount, root.prep.allCount][index]
                u: root.u
                width: modelData[2] * root.u
                x: modelData[1] * root.u
            }
        }
        PTecla { height: 34 * root.u; on: menuFonte.visible; onClicked: { menuFonte.listas = root.prep.sources(); menuFonte.visible = true; } text: root.prep.sourceName + " ▾"; u: root.u; width: 150 * root.u; x: 390 * root.u }
        PTecla { height: 34 * root.u; on: root.prep.filtered || menuFiltro.visible; onClicked: menuFiltro.visible = true; text: "FILTER ▾"; u: root.u; width: 104 * root.u; x: 548 * root.u }
        PVisor {
            height: 32 * root.u
            u: root.u
            width: (navega.larguraLista - 990) * root.u
            x: 676 * root.u
            y: root.u

            PEntrada {
                anchors.fill: parent
                anchors.leftMargin: 14 * root.u
                anchors.rightMargin: 10 * root.u
                aoVivo: true
                dica: "Search"
                onGravou: valor => root.prep.search = valor
                tam: 14
                text: root.prep.search
                u: root.u
            }
        }
        PTecla { height: 34 * root.u; onClicked: root.prep.analyzeSelection(); text: "ANALYZE"; u: root.u; width: 120 * root.u; x: (navega.larguraLista - 296) * root.u }
        PTecla { height: 34 * root.u; onClicked: root.prep.toggleSelectionReady(); text: (root.prep.selectionCount > 0 ? root.prep.selectionReady : root.prep.currentReady) ? "NOT READY" : "MARK READY"; u: root.u; width: 168 * root.u; x: (navega.larguraLista - 168) * root.u }

        PVisor {
            id: tabela

            // Onde comeca cada coluna; a largura a mais vai para titulo e artista
            readonly property real mais: navega.larguraLista - 1380
            readonly property var colunas: [["PREVIEW", 11, 206, "added"], ["TITLE", 282, 280 + mais * 0.6, "title"], ["ARTIST", 582 + mais * 0.6, 194 + mais * 0.4, "artist"], ["BPM", 796 + mais, 70, "bpm"], ["KEY", 882 + mais, 56, "key"], ["GRID", 948 + mais, 58, "grid"], ["CUES", 1022 + mais, 50, "cues"], ["RATING", 1088 + mais, 100, "rating"], ["TO DO", 1206 + mais, 164, "todo"]]

            height: parent.height - y - 4 * root.u
            u: root.u
            width: navega.larguraLista * root.u
            y: 44 * root.u

            Repeater {
                model: tabela.colunas

                Rotulo {
                    id: titulo

                    required property var modelData
                    readonly property bool ordena: root.prep.sortKey === modelData[3]

                    color: ordena ? "#ffb866" : "#9a9a9a"
                    height: 29 * root.u
                    text: modelData[0] + (ordena ? (root.prep.sortDescending ? " ▾" : " ▴") : "")
                    width: modelData[2] * root.u
                    x: modelData[1] * root.u

                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.prep.sortBy(titulo.modelData[3]) }
                }
            }
            Rectangle { color: "#2d2d2d"; height: 1; width: parent.width; y: 29 * root.u }
            ListView {
                id: lista

                anchors.fill: parent
                anchors.topMargin: 30 * root.u
                boundsBehavior: Flickable.StopAtBounds
                cacheBuffer: 0
                clip: true
                interactive: false
                model: root.prep.tracks
                // As linhas que saem da tela servem para as que entram
                reuseItems: true

                delegate: Item {
                    id: linha

                    required property int index
                    required property int trackId
                    required property string title
                    required property string artist
                    required property real bpm
                    required property string keyName
                    required property bool keyFits
                    required property int grid
                    required property var cues
                    required property int cueCount
                    required property int rating
                    required property string todo
                    required property bool ready
                    required property url cover
                    required property bool current
                    required property bool selected
                    readonly property color letra: current ? "#ffd0a0" : "#e8e8e8"

                    height: 41 * root.u
                    width: ListView.view.width

                    Rectangle {
                        anchors.fill: parent
                        color: linha.current ? "#35251a" : linha.selected ? "#2a2a2a" : passa.containsMouse ? "#1c1c1c" : "transparent"
                    }
                    Rectangle { anchors.bottom: parent.bottom; color: "#212121"; height: 1; width: parent.width }
                    MouseArea {
                        id: passa

                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: mouse => {
                            root.largaTexto();
                            root.prep.select(linha.index, (mouse.modifiers & Qt.ControlModifier) !== 0, (mouse.modifiers & Qt.ShiftModifier) !== 0);
                        }
                        onDoubleClicked: root.prep.load(linha.trackId)
                    }
                    Mixxx.PreparationOverview {
                        cues: linha.cues
                        height: 28 * root.u
                        trackId: linha.trackId
                        width: 206 * root.u
                        x: 11 * root.u
                        y: 6 * root.u

                        Rectangle {
                            color: "transparent"
                            border.color: "#f0912f"
                            border.width: 1
                            anchors.fill: parent
                            anchors.margins: -2
                            visible: root.prep.previewId === linha.trackId
                        }
                        // Clicar toca dali; de novo com o botao direito, para
                        MouseArea {
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: mouse => mouse.button === Qt.RightButton ? root.prep.stopPreview() : root.prep.preview(linha.trackId, mouse.x / width)
                        }
                    }
                    Rectangle {
                        color: "#242424"
                        height: 32 * root.u
                        radius: 3 * root.u
                        width: height
                        x: 232 * root.u
                        y: 4 * root.u

                        Image {
                            anchors.fill: parent
                            asynchronous: true
                            cache: false
                            fillMode: Image.PreserveAspectCrop
                            source: linha.cover
                            sourceSize: Qt.size(64, 64)
                        }
                    }
                    PTexto { color: linha.letra; height: parent.height; tam: 14.5; text: linha.title; u: root.u; width: tabela.colunas[1][2] * root.u; x: 282 * root.u }
                    PTexto { color: linha.letra; height: parent.height; tam: 14.5; text: linha.artist; u: root.u; width: tabela.colunas[2][2] * root.u; x: tabela.colunas[2][1] * root.u }
                    PTexto { color: linha.letra; height: parent.height; tam: 14.5; text: linha.bpm > 0 ? linha.bpm.toFixed(2) : "--"; u: root.u; x: tabela.colunas[3][1] * root.u }
                    PTexto { color: linha.keyFits ? "#c3e01c" : linha.letra; font.bold: linha.keyFits; height: parent.height; tam: 14.5; text: linha.keyName.split(" (")[0]; u: root.u; width: 60 * root.u; x: tabela.colunas[4][1] * root.u }
                    PTexto { color: linha.grid >= 0 && linha.grid < 85 ? "#ff6a5e" : linha.letra; height: parent.height; tam: 14.5; text: linha.grid < 0 ? "--" : linha.grid + "%"; u: root.u; x: tabela.colunas[5][1] * root.u }
                    PTexto { color: linha.letra; height: parent.height; tam: 14.5; text: linha.cueCount; u: root.u; x: tabela.colunas[6][1] * root.u }
                    // Um texto so por linha: mais leve do que cinco
                    PTexto { color: "#3c3c3c"; font.letterSpacing: 2 * root.u; height: parent.height; tam: 14.5; text: "★★★★★"; u: root.u; x: tabela.colunas[7][1] * root.u }
                    PTexto { color: "#f0912f"; font.letterSpacing: 2 * root.u; height: parent.height; tam: 14.5; text: "★★★★★".substring(0, linha.rating); u: root.u; x: tabela.colunas[7][1] * root.u }
                    PTexto { color: linha.todo === "Check the grid" ? "#ff6a5e" : linha.todo === "No cues" || linha.todo === "Analyze" ? "#f0912f" : linha.todo === "" ? "#c3e01c" : "#bdbdbd"; height: parent.height; tam: 14.5; text: linha.todo === "" ? "Complete" : linha.todo; u: root.u; width: 160 * root.u; x: tabela.colunas[8][1] * root.u }
                }

                // A roda anda tres linhas, sem escorregar
                WheelHandler {
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    onWheel: event => {
                        const fim = Math.max(0, lista.contentHeight - lista.height);
                        lista.contentY = Math.max(0, Math.min(fim, lista.contentY - event.angleDelta.y / 120 * 3 * 41 * root.u));
                    }
                }
                PTexto {
                    anchors.centerIn: parent
                    color: "#777777"
                    tam: 15
                    text: root.prep.stage === 0 && root.prep.search === "" && !root.prep.filtered ? "Nothing to prepare here" : "No tracks found"
                    u: root.u
                    visible: lista.count === 0
                }
            }
            // A barra de rolagem
            Rectangle {
                id: rolagem

                readonly property real curso: lista.height - height

                color: arrasta.pressed ? "#8a8a8a" : "#4a4a4a"
                height: Math.max(24 * root.u, lista.height * Math.min(1, lista.height / Math.max(1, lista.contentHeight)))
                radius: width / 2
                visible: lista.contentHeight > lista.height
                width: 6 * root.u
                x: parent.width - 9 * root.u
                y: lista.y + curso * Math.max(0, Math.min(1, lista.contentY / Math.max(1, lista.contentHeight - lista.height)))

                MouseArea {
                    id: arrasta

                    property real inicio: 0

                    anchors.fill: parent
                    anchors.margins: -5 * root.u
                    onPositionChanged: mouse => {
                        const y = mapToItem(tabela, mouse.x, mouse.y).y - inicio - lista.y;
                        lista.contentY = Math.max(0, Math.min(1, y / Math.max(1, rolagem.curso))) * (lista.contentHeight - lista.height);
                    }
                    onPressed: mouse => inicio = mapToItem(rolagem, mouse.x, mouse.y).y
                }
            }
            // A musica do deck fica a vista
            Connections {
                property int antes: 0

                function onCurrentChanged() {
                    if (antes === root.prep.currentId)
                        return;
                    antes = root.prep.currentId;
                    mostra.restart();
                }

                target: root.prep
            }
            Timer {
                id: mostra

                interval: 30
                onTriggered: {
                    const onde = root.prep.rowOfCurrent();
                    if (onde >= 0)
                        lista.positionViewAtIndex(onde, ListView.Contain);
                }
                running: true
            }
        }

        // ---------------- o que falta e onde guardar ----------------
        Item {
            id: lado

            readonly property var itens: root.prep.checklist
            readonly property int feitos: itens.filter(item => item.done).length
            readonly property real desce: Math.max(0, navega.height / root.u - 364)

            x: root.width - 340 * root.u

            Rotulo { color: "#e6e6e6"; height: 32 * root.u; tam: 13; text: "CHECKLIST"; x: 24 * root.u }
            PTexto { color: lado.feitos === 6 ? "#c3e01c" : "#f0912f"; font.bold: true; height: 32 * root.u; horizontalAlignment: Text.AlignRight; tam: 21; text: lado.feitos + " / 6"; u: root.u; width: 328 * root.u }
            PVisor {
                height: 186 * root.u
                u: root.u
                width: 340 * root.u
                y: 44 * root.u

                Repeater {
                    model: lado.itens

                    Item {
                        id: item

                        required property int index
                        required property var modelData
                        readonly property string valor: {
                            if (!root.tem)
                                return "";
                            switch (index) {
                            case 0: return root.prep.currentGrid < 0 ? "--" : root.prep.currentGrid + "%";
                            case 1: return modelData.done ? String(root.prep.points.filter(p => p.kind === "hot").length) : "None";
                            case 2: return [root.info.key, root.info.genre].filter(t => t).join(", ") || "Empty";
                            case 3: return modelData.done ? root.info.rating + (root.info.rating === 1 ? " star" : " stars") : "None";
                            case 4: return modelData.done ? String(root.prep.tags.length) : "None";
                            default: return modelData.done ? "Written" : "Empty";
                            }
                        }

                        height: 31 * root.u
                        width: 340 * root.u
                        y: index * 31 * root.u

                        Rectangle { anchors.bottom: parent.bottom; color: "#242424"; height: 1; width: parent.width }
                        Rectangle { anchors.centerIn: luz; color: "#33c3e01c"; height: 20 * root.u; radius: height / 2; visible: item.modelData.done; width: height }
                        Rectangle { id: luz; anchors.verticalCenter: parent.verticalCenter; color: item.modelData.done ? "#c9e822" : "#333333"; height: 12 * root.u; radius: height / 2; width: height; x: 14 * root.u }
                        PTexto { height: parent.height; tam: 14.5; text: item.modelData.text; u: root.u; x: 40 * root.u }
                        PTexto { color: item.modelData.done ? "#9a9a9a" : "#ffb866"; height: parent.height; horizontalAlignment: Text.AlignRight; tam: 13.5; text: item.valor; u: root.u; width: 150 * root.u; x: 176 * root.u }
                        // Leva para onde se resolve
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.aba = [0, 0, 1, 1, 2, 1][item.index];
                                if (item.index === 1)
                                    root.modo = 0;
                            }
                        }
                    }
                }
            }
            Rotulo { height: 36 * root.u; text: "SAVE TO"; y: (240 + lado.desce * 0.3) * root.u }
            PTecla { height: 36 * root.u; on: !root.prep.saveToFolder; onClicked: root.prep.saveToFolder = false; tam: 12.5; text: "ORIGINAL"; u: root.u; width: 134 * root.u; x: 64 * root.u; y: (240 + lado.desce * 0.3) * root.u }
            PTecla { height: 36 * root.u; on: root.prep.saveToFolder; onClicked: menuPasta.visible = true; tam: 12.5; text: root.prep.copying > 0 ? "SAVING…" : (root.prep.saveToFolder ? root.prep.folderName.toUpperCase() : "FOLDER") + " ▾"; u: root.u; width: 134 * root.u; x: 206 * root.u; y: (240 + lado.desce * 0.3) * root.u }
            PTecla { height: (76 + lado.desce * 0.4) * root.u; onClicked: root.prep.step(1); tam: 15; text: "SKIP"; u: root.u; width: 92 * root.u; y: navega.height - height - 4 * root.u }
            PTecla { height: (76 + lado.desce * 0.4) * root.u; negrito: true; on: true; onClicked: root.prep.readyAndNext(); tam: 21; text: "READY + NEXT"; u: root.u; width: 238 * root.u; x: 102 * root.u; y: navega.height - height - 4 * root.u }
        }
    }

    // ---------------- os menus ----------------
    component LinhaMenu: Item {
        id: linhaMenu

        property string text: ""
        property string lado: ""
        property bool escolhida: false
        property real recuo: 0

        signal clicked

        height: 32 * root.u
        width: parent ? parent.width : 0

        Rectangle { anchors.fill: parent; color: linhaMenu.escolhida ? "#33251a" : passaMenu.containsMouse ? "#262626" : "transparent" }
        Rectangle { anchors.bottom: parent.bottom; color: "#242424"; height: 1; width: parent.width }
        PTexto { color: linhaMenu.escolhida ? "#ffd0a0" : "#e8e8e8"; height: parent.height; text: linhaMenu.text; u: root.u; width: parent.width - x - (linhaMenu.lado === "" ? 10 : 70) * root.u; x: (14 + linhaMenu.recuo * 16) * root.u }
        PTexto { anchors.right: parent.right; anchors.rightMargin: 12 * root.u; color: "#8d8d8d"; height: parent.height; tam: 12.5; text: linhaMenu.lado; u: root.u }
        MouseArea { id: passaMenu; anchors.fill: parent; cursorShape: Qt.PointingHandCursor; hoverEnabled: true; onClicked: linhaMenu.clicked() }
    }

    PMenu {
        id: menuOnda

        ph: (20 + Theme.waveformPresets.length * 32) * root.u
        pw: 190 * root.u
        px: root.width - pw - 9 * root.u
        py: onda.y + 40 * root.u
        u: root.u

        PVisor {
            anchors.fill: parent
            anchors.margins: 10 * root.u
            u: root.u

            Column {
                width: parent.width

                Repeater {
                    model: Theme.waveformPresets

                    LinhaMenu {
                        required property var modelData

                        escolhida: Theme.waveformPreset.id === modelData.id
                        onClicked: {
                            desenhoOnda.value = modelData.id;
                            menuOnda.visible = false;
                        }
                        text: modelData.name
                    }
                }
            }
        }
    }
    PMenu {
        id: menuFonte

        property var listas: []

        ph: Math.min(330, 20 + listas.length * 32) * root.u
        pw: 280 * root.u
        px: 390 * root.u
        py: navega.y + 40 * root.u
        u: root.u

        PVisor {
            anchors.fill: parent
            anchors.margins: 10 * root.u
            u: root.u

            ListView {
                anchors.fill: parent
                boundsBehavior: Flickable.StopAtBounds
                model: menuFonte.visible ? menuFonte.listas : []

                delegate: LinhaMenu {
                    required property var modelData

                    escolhida: root.prep.source === modelData.id
                    lado: modelData.id === "all" ? "" : modelData.id.startsWith("crate") ? "Crate" : "Playlist"
                    onClicked: {
                        root.prep.source = modelData.id;
                        menuFonte.visible = false;
                    }
                    text: modelData.name
                }
            }
        }
    }
    PMenu {
        id: menuFiltro

        function muda(chave, valor) {
            const filtro = Object.assign({}, root.prep.filter);
            if (valor === undefined)
                delete filtro[chave];
            else
                filtro[chave] = valor;
            root.prep.filter = filtro;
        }

        ph: 300 * root.u
        pw: 372 * root.u
        px: 548 * root.u
        py: navega.y + 40 * root.u
        u: root.u

        Rotulo { height: 32 * root.u; text: "BPM"; x: 16 * root.u; y: 14 * root.u }
        Repeater {
            model: [["bpmMin", "From", 92], ["bpmMax", "To", 184]]

            PVisor {
                required property var modelData

                height: 32 * root.u
                u: root.u
                width: 80 * root.u
                x: modelData[2] * root.u
                y: 14 * root.u

                PEntrada {
                    anchors.fill: parent
                    anchors.leftMargin: 10 * root.u
                    dica: parent.parent.modelData[1]
                    maximo: 5
                    onGravou: valor => {
                        const n = parseFloat(valor.replace(",", "."));
                        menuFiltro.muda(parent.parent.modelData[0], n > 0 ? n : undefined);
                    }
                    text: root.prep.filter[parent.parent.modelData[0]] || ""
                    u: root.u
                }
            }
        }
        Rotulo { height: 32 * root.u; text: "KEY"; x: 16 * root.u; y: 56 * root.u }
        PTecla { height: 32 * root.u; on: root.prep.filter.key === true; onClicked: menuFiltro.muda("key", on ? undefined : true); tam: 12.5; text: "MATCHES THE TRACK"; u: root.u; width: 172 * root.u; x: 92 * root.u; y: 56 * root.u }
        Rotulo { height: 32 * root.u; text: "RATING"; x: 16 * root.u; y: 98 * root.u }
        Estrelas { clica: true; nota: root.prep.filter.rating || 0; onEscolheu: valor => menuFiltro.muda("rating", valor === nota ? undefined : valor); tam: 21; x: 92 * root.u; y: 98 * root.u }
        Rotulo { height: 32 * root.u; text: "COLOR"; x: 16 * root.u; y: 140 * root.u }
        Cores { escolhida: root.prep.filter.color === undefined ? -1 : root.prep.filter.color; onEscolheu: cor => menuFiltro.muda("color", cor === escolhida || cor < 0 ? undefined : cor); x: 92 * root.u; y: 144 * root.u }
        Rotulo { height: 32 * root.u; text: "TAG"; x: 16 * root.u; y: 182 * root.u }
        Flow {
            clip: true
            height: 66 * root.u
            spacing: 5 * root.u
            width: 268 * root.u
            x: 92 * root.u
            y: 184 * root.u

            Repeater {
                model: menuFiltro.visible ? root.prep.allTags : []

                PTecla {
                    required property string modelData

                    height: 30 * root.u
                    on: root.prep.filter.tag === modelData
                    onClicked: menuFiltro.muda("tag", on ? undefined : modelData)
                    tam: 11.5
                    text: modelData
                    u: root.u
                    width: 62 * root.u
                }
            }
        }
        PTecla { ativa: root.prep.filtered; height: 32 * root.u; onClicked: root.prep.filter = ({}); tam: 12.5; text: "CLEAR"; u: root.u; width: 120 * root.u; x: 238 * root.u; y: 258 * root.u }
    }
    component Cores: Row {
        id: cores

        property int escolhida: -1

        signal escolheu(int cor)

        spacing: 6 * root.u

        Repeater {
            model: [-1, 0xc50a08, 0xf2652a, 0xf8d200, 0x42d4f4, 0x0044ff, 0x32be44, 0xaf00cc, 0xf2f2ff]

            Rectangle {
                required property int modelData

                border.color: cores.escolhida === modelData ? "#ffcb94" : "#101010"
                border.width: cores.escolhida === modelData ? 2 : 1
                color: modelData < 0 ? "#2a2a2a" : root.corHex(modelData)
                height: 24 * root.u
                radius: 4 * root.u
                width: height

                PTexto { anchors.centerIn: parent; color: "#9a9a9a"; text: "×"; u: root.u; visible: parent.modelData < 0 }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: cores.escolheu(parent.modelData) }
            }
        }
    }
    PMenu {
        id: menuCor

        ph: 48 * root.u
        pw: 290 * root.u
        px: root.width - pw
        py: corpo.y + 116 * root.u
        u: root.u

        Cores {
            escolhida: root.tem ? root.info.color : -1
            onEscolheu: cor => {
                root.prep.setColor(cor);
                menuCor.visible = false;
            }
            x: 13 * root.u
            y: 12 * root.u
        }
    }
    PMenu {
        id: menuPasta

        property bool criando: false

        onFechou: criando = false
        ph: 190 * root.u
        pw: 340 * root.u
        px: root.width - pw
        py: navega.y + 44 * root.u
        u: root.u

        PVisor {
            height: 128 * root.u
            u: root.u
            width: 320 * root.u
            x: 10 * root.u
            y: 10 * root.u

            ListView {
                anchors.fill: parent
                boundsBehavior: Flickable.StopAtBounds
                model: menuPasta.visible ? root.prep.folders : []

                delegate: LinhaMenu {
                    required property var modelData

                    escolhida: modelData.used
                    onClicked: {
                        root.prep.useFolder(modelData.path);
                        menuPasta.visible = false;
                    }
                    recuo: modelData.level
                    text: modelData.name
                }
            }
        }
        PTecla {
            height: 34 * root.u
            onClicked: {
                menuPasta.criando = true;
                nomePasta.abre();
            }
            tam: 12.5
            text: "NEW FOLDER"
            u: root.u
            visible: !menuPasta.criando
            width: 156 * root.u
            x: 10 * root.u
            y: 148 * root.u
        }
        PTecla { height: 34 * root.u; onClicked: { menuPasta.visible = false; root.prep.chooseFolder(); } tam: 12.5; text: "CHOOSE..."; u: root.u; visible: !menuPasta.criando; width: 156 * root.u; x: 174 * root.u; y: 148 * root.u }
        PVisor {
            height: 32 * root.u
            u: root.u
            visible: menuPasta.criando
            width: 320 * root.u
            x: 10 * root.u
            y: 149 * root.u

            PEntrada {
                id: nomePasta

                anchors.fill: parent
                anchors.leftMargin: 12 * root.u
                dica: "Name of the folder"
                maximo: 60
                onEscrevendoChanged: if (!escrevendo) menuPasta.criando = false
                onGravou: valor => {
                    if (root.prep.newFolder(valor))
                        menuPasta.visible = false;
                }
                u: root.u
            }
        }
    }
}
