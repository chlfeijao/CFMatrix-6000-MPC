// Copyright (c) 2026 Conte Audio Lab
// The green fourteen-segment display (the FM-1's own: ui/panel.c), drawn leaning on a canvas.
const [A, B, C, D, E, F, G, H, I, J, K, L, M, N] = Array.from({ length: 14 }, (_, i) => 1 << i);
const DIGITS = [A | B | C | D | E | F, B | C, A | B | D | E | G | H, A | B | C | D | H, B | C | F | G | H,
  A | C | D | F | G | H, A | C | D | E | F | G | H, A | B | C, A | B | C | D | E | F | G | H, A | B | C | D | F | G | H];
const LETTERS = [A | B | C | E | F | G | H, A | B | C | D | H | J | M, A | D | E | F, A | B | C | D | J | M,
  A | D | E | F | G | H, A | E | F | G, A | C | D | E | F | H, B | C | E | F | G | H, A | D | J | M, B | C | D | E,
  E | F | G | K | N, D | E | F, B | C | E | F | I | K, B | C | E | F | I | N, A | B | C | D | E | F,
  A | B | E | F | G | H, A | B | C | D | E | F | N, A | B | E | F | G | H | N, A | C | D | F | G | H, A | J | M,
  B | C | D | E | F, E | F | K | L, B | C | E | F | L | N, I | K | L | N, I | K | M, A | D | K | L];
const OTHERS = { "-": G | H, "+": G | H | J | M, "/": K | L, "#": B | C | D | G | H | J | M, "%": C | F | K | L, "*": G | H | I | J | K | L | M | N,
  "(": K | N, ")": I | L, "[": A | D | E | F, "^": L | N, "_": D, "=": D | G | H, "?": A | B | H | M, "!": J, "'": J, '"': F | J,
  $: A | C | D | F | G | H | J | M };
// each segment's ends in a cell 10 x 20
const LINES = [[1, 0, 9, 0], [10, 1, 10, 9], [10, 11, 10, 19], [1, 20, 9, 20], [0, 11, 0, 19], [0, 1, 0, 9], [1, 10, 4.4, 10],
  [5.6, 10, 9, 10], [1.4, 1.6, 4, 8.6], [5, 1.6, 5, 8.8], [8.6, 1.6, 6, 8.6], [1.4, 18.4, 4, 11.4], [5, 11.2, 5, 18.4],
  [8.6, 18.4, 6, 11.4]];

const mask = (c) => (c >= "0" && c <= "9" ? DIGITS[c - "0"] : c >= "A" && c <= "Z" ? LETTERS[c.charCodeAt(0) - 65] : OTHERS[c] ?? 0);

// a character with its glow, drawn once and kept: the glow is what costs
const kept = new Map();
function character(c, w, h) {
  const key = `${c} ${w} ${h}`;
  if (kept.has(key)) return kept.get(key);
  const n = Object.assign(document.createElement("canvas"), { width: w, height: h }), g = n.getContext("2d");
  const cw = (w / 2) * 0.66, ch = h * 0.62, top = (h - ch) / 2, m = mask(c);   // (as wide again as its cell: the glow)
  const at = (u, v) => [w * 0.25 + (w / 2) * 0.17 + (u / 10) * cw + (1 - v / 20) * cw * 0.14, top + (v / 20) * ch];
  g.lineCap = "round";
  g.lineWidth = h * 0.056;
  for (const lit of [false, true]) {
    g.strokeStyle = lit ? "#5dff7c" : "#0d3316";
    g.shadowColor = "#25e04e";
    g.shadowBlur = lit ? h * 0.12 : 0;
    g.beginPath();
    LINES.forEach(([a, b, x, y], k) => {
      if (Boolean(m & (1 << k)) !== lit) return;
      g.moveTo(...at(a, b));
      g.lineTo(...at(x, y));
    });
    g.stroke();
    if (lit && c === ":") for (const v of [6, 14]) { g.beginPath(); g.moveTo(...at(5, v)); g.lineTo(...at(5, v + 0.6)); g.stroke(); }
  }
  kept.set(key, n);
  return n;
}

export function drawSegments(canvas, text, cells) {
  const g = canvas.getContext("2d"), pitch = canvas.width / (cells + 0.6);
  g.clearRect(0, 0, canvas.width, canvas.height);
  for (let i = 0; i < cells; i++)
    g.drawImage(character(text[i] ?? " ", Math.round(pitch * 2), canvas.height), (i + 0.48 - 0.17 - 0.5) * pitch, 0);
}
