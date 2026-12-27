import QtQuick

// Icones da TRACK IDJ ONYX desenhados em vetor (sem emoji nem fonte), finos e
// nitidos em qualquer escala. As coordenadas vao de 0 a 1 dentro de um
// quadrado centralizado.
Canvas {
    id: root

    property string name: ""
    property color color: "#e6e6e6"
    // Espessura do traco em pixels
    property real stroke: 1.6

    onNameChanged: requestPaint()
    onColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    renderStrategy: Canvas.Immediate
    antialiasing: true

    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();
        const size = Math.min(width, height);
        if (size <= 0) {
            return;
        }
        const ox = (width - size) / 2;
        const oy = (height - size) / 2;
        const P = v => v * size;
        const X = v => ox + v * size;
        const Y = v => oy + v * size;
        ctx.strokeStyle = root.color;
        ctx.fillStyle = root.color;
        ctx.lineWidth = root.stroke;
        ctx.lineCap = "round";
        ctx.lineJoin = "round";

        function line(x0, y0, x1, y1) {
            ctx.beginPath();
            ctx.moveTo(X(x0), Y(y0));
            ctx.lineTo(X(x1), Y(y1));
            ctx.stroke();
        }
        function poly(points, fill) {
            ctx.beginPath();
            ctx.moveTo(X(points[0]), Y(points[1]));
            for (let i = 2; i < points.length; i += 2) {
                ctx.lineTo(X(points[i]), Y(points[i + 1]));
            }
            ctx.closePath();
            if (fill) {
                ctx.fill();
            } else {
                ctx.stroke();
            }
        }
        function rect(x, y, w, h, fill) {
            if (fill) {
                ctx.fillRect(X(x), Y(y), P(w), P(h));
            } else {
                ctx.strokeRect(X(x), Y(y), P(w), P(h));
            }
        }
        function circle(x, y, r, fill) {
            ctx.beginPath();
            ctx.arc(X(x), Y(y), P(r), 0, Math.PI * 2);
            if (fill) {
                ctx.fill();
            } else {
                ctx.stroke();
            }
        }
        function arc(x, y, r, a0, a1) {
            ctx.beginPath();
            ctx.arc(X(x), Y(y), P(r), a0, a1);
            ctx.stroke();
        }

        switch (root.name) {
        case "tag":
            // Etiqueta de cue: retangulo com ponta para baixo
            poly([0.22, 0.2, 0.78, 0.2, 0.78, 0.62, 0.5, 0.82, 0.22, 0.62], true);
            break;
        case "list":
            line(0.22, 0.3, 0.78, 0.3);
            line(0.36, 0.5, 0.78, 0.5);
            line(0.22, 0.7, 0.78, 0.7);
            break;
        case "loop":
            arc(0.5, 0.5, 0.26, Math.PI * 1.15, Math.PI * 1.95);
            arc(0.5, 0.5, 0.26, Math.PI * 0.15, Math.PI * 0.95);
            poly([0.7, 0.3, 0.8, 0.44, 0.64, 0.45], true);
            poly([0.3, 0.7, 0.2, 0.56, 0.36, 0.55], true);
            break;
        case "loopsave":
            // Laco salvo: laco com um "+" na frente
            arc(0.56, 0.5, 0.22, Math.PI * 1.15, Math.PI * 1.95);
            arc(0.56, 0.5, 0.22, Math.PI * 0.15, Math.PI * 0.95);
            poly([0.73, 0.32, 0.81, 0.44, 0.67, 0.45], true);
            line(0.12, 0.5, 0.34, 0.5);
            line(0.23, 0.39, 0.23, 0.61);
            break;
        case "fx":
            // Faisca de efeito
            poly([0.5, 0.14, 0.58, 0.42, 0.86, 0.5, 0.58, 0.58, 0.5, 0.86, 0.42, 0.58, 0.14, 0.5, 0.42, 0.42], true);
            break;
        case "jump":
            poly([0.18, 0.28, 0.46, 0.5, 0.18, 0.72], true);
            poly([0.5, 0.28, 0.78, 0.5, 0.5, 0.72], true);
            line(0.82, 0.28, 0.82, 0.72);
            break;
        case "sampler":
            rect(0.2, 0.2, 0.26, 0.26, true);
            rect(0.54, 0.2, 0.26, 0.26, true);
            rect(0.2, 0.54, 0.26, 0.26, true);
            rect(0.54, 0.54, 0.26, 0.26, true);
            break;
        case "stems":
            rect(0.18, 0.44, 0.12, 0.36, true);
            rect(0.36, 0.22, 0.12, 0.58, true);
            rect(0.54, 0.34, 0.12, 0.46, true);
            rect(0.72, 0.52, 0.12, 0.28, true);
            break;
        case "note":
            // Key lock: nota musical
            rect(0.52, 0.18, 0.1, 0.5, true);
            circle(0.42, 0.7, 0.14, true);
            poly([0.62, 0.18, 0.8, 0.28, 0.8, 0.38, 0.62, 0.3], true);
            break;
        case "chevrons":
            // Slip: duas setas para baixo
            poly([0.16, 0.24, 0.5, 0.56, 0.84, 0.24, 0.84, 0.38, 0.5, 0.7, 0.16, 0.38], true);
            poly([0.3, 0.6, 0.5, 0.78, 0.7, 0.6], true);
            break;
        case "censor":
            // Reverse (censor): seta curva voltando com pontos
            arc(0.46, 0.52, 0.26, Math.PI * 0.6, Math.PI * 1.9);
            poly([0.62, 0.18, 0.8, 0.34, 0.58, 0.38], true);
            circle(0.78, 0.62, 0.045, true);
            circle(0.68, 0.76, 0.045, true);
            circle(0.54, 0.84, 0.045, true);
            line(0.2, 0.84, 0.82, 0.2);
            break;
        case "eject":
            poly([0.5, 0.2, 0.8, 0.56, 0.2, 0.56], true);
            rect(0.2, 0.66, 0.6, 0.12, true);
            break;
        case "prev":
            rect(0.26, 0.24, 0.1, 0.52, true);
            poly([0.78, 0.24, 0.78, 0.76, 0.38, 0.5], true);
            break;
        case "play":
            poly([0.3, 0.2, 0.8, 0.5, 0.3, 0.8], true);
            break;
        case "pause":
            rect(0.28, 0.22, 0.14, 0.56, true);
            rect(0.58, 0.22, 0.14, 0.56, true);
            break;
        case "mic":
            // Microfone (stems de voz)
            ctx.save();
            ctx.translate(X(0.5), Y(0.5));
            ctx.rotate(Math.PI / 4);
            ctx.translate(-X(0.5), -Y(0.5));
            circle(0.5, 0.26, 0.15, true);
            rect(0.45, 0.4, 0.1, 0.42, true);
            ctx.restore();
            break;
        case "mixer":
            rect(0.18, 0.2, 0.64, 0.6, false);
            line(0.36, 0.28, 0.36, 0.72);
            line(0.5, 0.28, 0.5, 0.72);
            line(0.64, 0.28, 0.64, 0.72);
            rect(0.3, 0.52, 0.12, 0.08, true);
            rect(0.44, 0.36, 0.12, 0.08, true);
            rect(0.58, 0.58, 0.12, 0.08, true);
            break;
        case "plus":
            line(0.3, 0.5, 0.7, 0.5);
            line(0.5, 0.3, 0.5, 0.7);
            break;
        case "search":
            circle(0.44, 0.44, 0.22, false);
            line(0.6, 0.6, 0.8, 0.8);
            break;
        case "sun":
            circle(0.5, 0.5, 0.16, true);
            for (let i = 0; i < 8; i++) {
                const a = i * Math.PI / 4;
                line(0.5 + Math.cos(a) * 0.26, 0.5 + Math.sin(a) * 0.26,
                        0.5 + Math.cos(a) * 0.36, 0.5 + Math.sin(a) * 0.36);
            }
            break;
        case "shield":
            poly([0.5, 0.14, 0.8, 0.26, 0.76, 0.56, 0.5, 0.86, 0.24, 0.56, 0.2, 0.26], false);
            circle(0.5, 0.48, 0.08, true);
            break;
        case "moon":
            // Meia lua (niveis de booth e fone)
            arc(0.5, 0.5, 0.3, Math.PI * 0.5, Math.PI * 1.5);
            ctx.beginPath();
            ctx.arc(X(0.5), Y(0.5), P(0.3), Math.PI * 0.5, Math.PI * 1.5);
            ctx.fill();
            arc(0.5, 0.5, 0.3, -Math.PI * 0.5, Math.PI * 0.5);
            break;
        case "gear":
            circle(0.5, 0.5, 0.2, false);
            for (let i = 0; i < 8; i++) {
                const a = i * Math.PI / 4;
                ctx.lineWidth = root.stroke * 2;
                line(0.5 + Math.cos(a) * 0.26, 0.5 + Math.sin(a) * 0.26,
                        0.5 + Math.cos(a) * 0.34, 0.5 + Math.sin(a) * 0.34);
            }
            ctx.lineWidth = root.stroke;
            circle(0.5, 0.5, 0.07, true);
            break;
        case "user":
            circle(0.5, 0.5, 0.36, false);
            circle(0.5, 0.4, 0.12, true);
            ctx.beginPath();
            ctx.arc(X(0.5), Y(0.78), P(0.22), Math.PI, 0);
            ctx.fill();
            break;
        case "stand":
            // Sampler (estande de microfone)
            line(0.3, 0.82, 0.3, 0.3);
            line(0.3, 0.3, 0.7, 0.22);
            rect(0.62, 0.22, 0.16, 0.24, true);
            break;
        case "grid":
            for (let i = 0; i < 4; i++) {
                rect(0.16 + i * 0.18, 0.26, 0.12, 0.48, true);
            }
            break;
        case "crate":
            // Caixa (crate) em laranja e cinza, como o primeiro botao
            break;
        case "playlist":
            rect(0.26, 0.3, 0.5, 0.44, false);
            rect(0.36, 0.2, 0.5, 0.44, false);
            break;
        case "columns":
            rect(0.2, 0.26, 0.2, 0.18, true);
            rect(0.46, 0.3, 0.34, 0.1, true);
            rect(0.2, 0.56, 0.2, 0.18, true);
            rect(0.46, 0.6, 0.34, 0.1, true);
            break;
        case "battery":
            rect(0.12, 0.32, 0.66, 0.36, false);
            rect(0.8, 0.43, 0.06, 0.14, true);
            break;
        case "flat":
            // Simbolo de bemol (tom da faixa)
            line(0.36, 0.14, 0.36, 0.84);
            arc(0.46, 0.66, 0.16, -Math.PI * 0.7, Math.PI * 0.5);
            line(0.36, 0.84, 0.46, 0.82);
            break;
        case "chevronLeft":
            ctx.lineWidth = root.stroke * 1.4;
            line(0.62, 0.26, 0.38, 0.5);
            line(0.38, 0.5, 0.62, 0.74);
            break;
        case "chevronRight":
            ctx.lineWidth = root.stroke * 1.4;
            line(0.38, 0.26, 0.62, 0.5);
            line(0.62, 0.5, 0.38, 0.74);
            break;
        case "caret":
            poly([0.3, 0.4, 0.7, 0.4, 0.5, 0.62], true);
            break;
        }
    }
}
