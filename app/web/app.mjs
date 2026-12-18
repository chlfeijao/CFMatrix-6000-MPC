// Copyright (c) 2026 Conte Audio Lab
// The editor: the panel's controls over the owner's drawing, on a patch held here that follows the FM-1's edit buffer.
import * as C from "./calpreset.mjs";
import * as L from "./layout.mjs";
import * as midi from "./link.mjs";
import * as P from "./protocol.mjs";
import { DESTINATIONS, INDEX, PARAMS, SOURCES, START } from "./params.mjs";
import { drawSegments } from "./segments.mjs";
import { closeSheet, drawSheet, openSheet, sheetOpen } from "./sheets.mjs";

const layer = document.getElementById("layer"), display = document.getElementById("display");
const patch = [...START];
const redraw = [];                                       // one function a control
const rows = [4, 5, 1, 2, 3, 13, 9, 19], columns = [1, 4, 9, 8, 10, 2, 12, 28];   // the matrix's sources, destinations
const names = new Map(), banks = new Map();              // as the FM-1 gives them: a patch's, a bank's
let program = 0, volume = 100, locked = false;           // the volume: the FM-1's, its knob's or this page's, the last moved
let told = "", toldWhole = false, toldTimer = 0;         // what the display says for a while
let lastSigned = null;                                   // the parameter the keypad's ± turns around

const value = (name) => patch[INDEX[name]];
const range = (name) => PARAMS[INDEX[name]].slice(1);
const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));

function place(node, x, y, w, h) {
  Object.assign(node.style, { left: `${x}px`, top: `${y}px` }, w ? { width: `${w}px`, height: `${h}px` } : {});
  layer.append(node);
  return node;
}
function make(tag, cls, label) {
  const n = document.createElement(tag);
  n.className = cls;
  if (label) { n.title = label; n.setAttribute("aria-label", label); }
  return n;
}
function sprite(name, cls = "") {
  const i = make("img", cls);
  i.src = `parts/${name}.png`;
  i.alt = "";
  return i;
}
function words(text, x, y, cls = "") {
  const n = place(make("div", `center ${cls}`), x, y);
  n.textContent = text;
  return n;
}
const three = (n) => String(n).padStart(3, "0");
const WAITING = { [P.BOOT.starting]: "THE FM-1 IS STARTING...", [P.BOOT.loading]: "LOADING THE ROM..." };

function line() {
  if (told && toldWhole) return told;
  if (entry.to !== null) return `STORE IN ${three(entry.to)}? NO/YES`;
  if (entry.storing) return `STORE IN: ${entry.digits.padEnd(3, "_")} (000-199)`;
  if (entry.digits) return `PATCH: ${entry.digits.padEnd(locked ? 2 : 3, "_")}`;
  if (!midi.connected()) return told || "FM-1 NOT CONNECTED";
  if (unit && unit.boot !== P.BOOT.running) return WAITING[unit.boot];
  const name = told || names.get(program);
  return `PATCH: ${three(program)}${name ? ` - ${name}` : ""}`;
}
// what a control shows, written to the page only when it changed
function shows(get, write) {
  let was;
  redraw.push(() => { const v = get(); if (v !== was) { was = v; write(v); } });
}
let asked = 0;
function draw() { asked ||= requestAnimationFrame(paint); }   // once a frame, however much moved
function paint() {
  asked = 0;
  redraw.forEach((f) => f());
  drawSheet();
}
// the display says it for a while: after the patch's number, or the whole line
function tell(text, whole = false, ms = 2000) {
  told = text;
  toldWhole = whole;
  clearTimeout(toldTimer);
  toldTimer = setTimeout(() => { told = ""; draw(); }, ms);
  draw();
}
function set(name, v) {
  const [lo, hi] = range(name), to = clamp(Math.round(v), lo, hi);
  if (to !== value(name)) {
    patch[INDEX[name]] = to;
    edited(INDEX[name]);
  }
  if (lo < 0) lastSigned = name;
  tell(`${name.slice(0, 12 - String(to).length)} ${to}`);
}

// a vertical drag, the wheel or the arrows: get() and put(v) the value, span the pixels its range takes
// (a setting of a few steps: 24 pixels each)
function turns(node, [lo, hi], get, put, span = Math.min(240, (hi - lo) * 24)) {
  let from, start;
  node.tabIndex = 0;
  node.setAttribute("role", "slider");
  node.setAttribute("aria-valuemin", lo);
  node.setAttribute("aria-valuemax", hi);
  node.addEventListener("pointerdown", (e) => { from = e.clientY; start = get(); node.setPointerCapture(e.pointerId); });
  node.addEventListener("pointermove", (e) => {
    if (node.hasPointerCapture(e.pointerId)) put(start + ((from - e.clientY) * (hi - lo)) / span);
  });
  node.addEventListener("wheel", (e) => { e.preventDefault(); put(get() - Math.sign(e.deltaY)); }, { passive: false });
  node.addEventListener("keydown", (e) => {
    const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 10, PageDown: -10 }[e.key];
    if (d) { e.preventDefault(); put(get() + d); }
  });
  shows(get, (v) => node.setAttribute("aria-valuenow", v));
}

function knobs() {
  for (const [name, x, y] of L.KNOBS) {
    const [lo, hi] = range(name), n = make("div", "knob", name);
    const cap = sprite("knob");
    n.append(cap);
    place(n, x - L.KNOB / 2, y - L.KNOB / 2, L.KNOB, L.KNOB);
    turns(n, [lo, hi], () => value(name), (v) => set(name, v));
    shows(() => value(name), (v) => { cap.style.transform = `rotate(${-146 + (292 * (v - lo)) / (hi - lo)}deg)`; });
  }
}

function faders() {
  const fader = (part, w, h, at, label, span, get, put) => {
    const n = make("div", "fader", label);
    n.append(sprite(part));
    place(n, at.x - w / 2, at.foot - h / 2, w, h);
    turns(n, span, get, put, 170);
    shows(get, (v) => { n.style.transform = `translateY(${-((at.foot - at.top) * v) / span[1]}px)`; });
  };
  fader("cutoff-cap", 76, 38, L.CUTOFF, "VCF FREQ", range("VCF FREQ"), () => value("VCF FREQ"), (v) => set("VCF FREQ", v));
  fader("volume-cap", 45, 36, L.VOLUME, "VOLUME", [0, 127], () => volume, (v) => {
    volume = clamp(Math.round(v), 0, 127);
    volumeAt = performance.now();
    if (midi.connected()) midi.send(P.volume(volume));
    tell(`VOLUME ${volume}`);
  });
}

function switches() {
  const toggle = (label, x, y, on, press) => {
    const b = place(make("button", "", label), x - 22, y - 18, 44, 72), led = sprite("led-on", "lit");
    Object.assign(led.style, { position: "absolute", left: "11.5px", top: "7.5px" });
    b.append(led);
    b.addEventListener("click", press);
    shows(on, (v) => { b.classList.toggle("on", v); b.setAttribute("aria-pressed", v); });
  };
  for (const [name, x, y] of L.TOGGLES)
    toggle(name, x, y, () => value(name) > 0, () => set(name, value(name) < range(name)[1] ? value(name) + 1 : 0));
  toggle("UNISON", ...L.UNISON, () => value("KEYBOARD MODE") === 2, () => set("KEYBOARD MODE", value("KEYBOARD MODE") === 2 ? 0 : 2));
  for (const [name, mask, x, y] of L.CELLS) {
    const b = place(make("button", "cell", name), x - 15, y - 11.5, 118, 23);
    b.append(sprite("row-on", "lit"));
    b.addEventListener("click", () => set(name, value(name) ^ mask));
    shows(() => (value(name) & mask) > 0, (v) => { b.classList.toggle("on", v); b.setAttribute("aria-pressed", v); });
  }
  const MODES = ["Single", "Multi", "Ext", "Ext gated"];
  for (const [i, [name, x, y]] of L.RAMP_MODES.entries()) {
    const b = place(make("button", "cell", name), x - 15, y - 11.5, 110, 23);
    b.append(sprite("row-on", "lit"));
    const t = words("", 0, 0, "small");
    b.addEventListener("click", () => set(name, (value(name) + 1) % 4));
    Object.assign(t.style, { left: `${x + 22}px`, top: `${y}px`, transform: "translateY(-50%)", pointerEvents: "none" });
    shows(() => value(name), (v) => { b.classList.toggle("on", v > 0); t.textContent = `${i + 1} ${MODES[v]}`; });
  }
  const nub = place(sprite("mode-nub"), L.VOICE_MODE.x, L.VOICE_MODE.y);
  shows(() => value("KEYBOARD MODE"), (v) => { nub.style.transform = `translateX(${L.VOICE_MODE.step * v}px)`; });
  for (let i = 0; i < 4; i++)
    place(make("button", "", `KEYBOARD MODE ${i}`), 2290 + i * 42, 958, 40, 76).addEventListener("click", () => set("KEYBOARD MODE", i));
}

function lfoWaves() {
  L.LFO_WAVES.x.forEach((x, k) => {
    const name = `LFO${k + 1} WAVESHAPE`, lit = place(sprite("row-on"), x - 2, 0);
    for (let i = 0; i < 7; i++)
      place(make("button", "", `${name} ${i}`), x - 4, L.LFO_WAVES.y + i * L.LFO_WAVES.step - 9.5, 116, 19)
        .addEventListener("click", () => set(name, i));
    shows(() => value(name), (v) => { lit.style.top = `${L.LFO_WAVES.y + v * L.LFO_WAVES.step - 11.5}px`; });
  });
}

// delay, attack, decay, a held sustain and the release; the times share the width, each a share of its own value
function envelopes() {
  const NS = "http://www.w3.org/2000/svg", COLORS = ["#1689d8", "#ff8226", "#ff8226"];
  L.ENVS.forEach(([x0, x1], k) => {
    const p = (s) => `ENV${k + 1} ${s}`, w = x1 - x0 - 30, [top, foot] = L.ENV_Y, h = foot - top;
    const svg = document.createElementNS(NS, "svg"), add = (tag, attrs) => {
      const n = document.createElementNS(NS, tag);
      Object.entries(attrs).forEach(([a, v]) => n.setAttribute(a, v));
      svg.append(n);
      return n;
    };
    svg.setAttribute("class", "env");
    place(svg, x0 + 15, top, w, h);
    const color = COLORS[k], area = add("path", { fill: color, "fill-opacity": 0.16 });
    const gate = add("path", { stroke: "#8e8f92", "stroke-width": 2.5 });
    const line = add("path", { fill: "none", stroke: color, "stroke-width": 4, "stroke-linejoin": "round" });
    const shape = () => {                                // the times wider when they are short: the curve fills its graph
      const times = value(p("DELAY")) * 0.7 + value(p("ATTACK")) + value(p("DECAY")) + value(p("RELEASE")) * 0.9;
      const unit = (w * 0.86 - 20) / Math.max(times, 90);
      const a = value(p("DELAY")) * unit * 0.7, b = a + 6 + value(p("ATTACK")) * unit, c = b + 6 + value(p("DECAY")) * unit;
      const d = c + w * 0.14, e = d + 8 + value(p("RELEASE")) * unit * 0.9;
      const peak = h * (1 - (0.35 + (0.65 * value(p("AMPLITUDE"))) / 63)), hold = h - ((h - peak) * value(p("SUSTAIN"))) / 63;
      return [[a, h], [b, peak], [c, hold], [d, hold], [e, h]];
    };
    const DRAG = [["DELAY", null], ["ATTACK", "AMPLITUDE"], ["DECAY", "SUSTAIN"], [null, "SUSTAIN"], ["RELEASE", null]];
    const dots = DRAG.map(([across, up]) => {
      const c = add("circle", { r: 7.5, fill: color });
      let from;
      c.addEventListener("pointerdown", (ev) => { from = [ev.clientX, ev.clientY, across && value(p(across)), up && value(p(up))]; c.setPointerCapture(ev.pointerId); });
      c.addEventListener("pointermove", (ev) => {
        if (!c.hasPointerCapture(ev.pointerId)) return;
        if (up) set(p(up), from[3] + (from[1] - ev.clientY) * 1.2);
        if (across) set(p(across), from[2] + (ev.clientX - from[0]) * 1.6);
      });
      return c;
    });
    shows(() => ["DELAY", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "AMPLITUDE"].map((s) => value(p(s))).join(), () => {
      const q = shape(), fall = `C ${q[3][0] + (q[4][0] - q[3][0]) * 0.25} ${h * 0.9} ${q[3][0] + (q[4][0] - q[3][0]) * 0.6} ${h} ${q[4][0]} ${h}`;
      const path = `M 0 ${h} L ${q.slice(0, 4).map((v) => v.join(" ")).join(" L ")} ${fall}`;
      line.setAttribute("d", path);
      area.setAttribute("d", `${path} Z`);
      gate.setAttribute("d", `M 0 0 V ${h} M ${q[3][0]} ${q[3][1]} V ${h}`);
      dots.forEach((c, i) => { c.setAttribute("cx", q[i][0]); c.setAttribute("cy", q[i][1]); });
    });
  });
}

const slots = Array.from({ length: 10 }, (_, i) => i);
const slotOf = (src, dst) => slots.find((i) => value(`MOD${i} SOURCE`) === src && value(`MOD${i} DESTINATION`) === dst);

function matrix() {
  const M = L.MATRIX;
  columns.forEach((_, c) => {
    const n = place(make("button", "head", "Destination: press for the next"), M.x + c * M.dx - 32, M.heads - 21);
    n.addEventListener("click", () => { do columns[c] = (columns[c] % 32) + 1; while (columns.indexOf(columns[c]) !== columns.lastIndexOf(columns[c])); draw(); });
    shows(() => columns[c], () => n.replaceChildren(...DESTINATIONS[columns[c]].split("|").map((t) => Object.assign(document.createElement("span"), { textContent: t }))));
  });
  rows.forEach((_, r) => {
    const y = M.y + r * M.dy, n = place(make("button", "source", "Source: press for the next"), M.names, y - 18.5);
    n.addEventListener("click", () => { do rows[r] = (rows[r] % 20) + 1; while (rows.indexOf(rows[r]) !== rows.lastIndexOf(rows[r])); draw(); });
    shows(() => SOURCES[rows[r]], (v) => { n.textContent = v; });
    columns.forEach((__, c) => {
      const cell = place(make("div", "mod", "Amount"), M.x + c * M.dx - M.w / 2, y - M.h / 2, M.w, M.h);
      const get = () => { const i = slotOf(rows[r], columns[c]); return i === undefined ? 0 : value(`MOD${i} AMOUNT`); };
      turns(cell, [-63, 63], get, (v) => {
        let i = slotOf(rows[r], columns[c]);
        v = clamp(Math.round(v), -63, 63);
        if (i === undefined && v) {                      // a free connection of the ten
          i = slots.find((k) => !value(`MOD${k} SOURCE`));
          if (i === undefined) { tell("MATRIX FULL"); return; }
          patch[INDEX[`MOD${i} SOURCE`]] = rows[r];
          patch[INDEX[`MOD${i} DESTINATION`]] = columns[c];
        }
        if (i === undefined) return;
        patch[INDEX[`MOD${i} AMOUNT`]] = v;
        if (!v) patch[INDEX[`MOD${i} SOURCE`]] = patch[INDEX[`MOD${i} DESTINATION`]] = 0;
        edited(INDEX[`MOD${i} SOURCE`]);
        tell(`MOD${i + 1} ${v}`);
      });
      shows(get, (v) => { cell.textContent = v > 0 ? `+${v}` : v; cell.classList.toggle("used", v !== 0); });
    });
  });
}

/* ---------------------------------------------------------------- the FM-1 --- */
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const dirty = new Set();                                 // bytes to send, a matrix connection by its first
let unit = null;                                         // the FM-1's last state (protocol.mjs stateIn)
let volumeAt = 0;
let flushing = 0, editedAt = 0, choseAt = 0, busy = false, polling = false, looking = false;

function edited(i) {
  editedAt = performance.now();
  if (!midi.connected()) return;
  dirty.add(i);
  if (!flushing) flush();
}
function flush() {                                       // one, and the next when the OS is done with it
  flushing = 0;
  if (!midi.connected()) { dirty.clear(); return; }
  const [i] = dirty;
  if (i === undefined) return;
  dirty.delete(i);
  const m = P.edit(patch, i);
  if (m) midi.send(m);
  flushing = setTimeout(flush, P.pace(i));               // (an edit that comes meanwhile waits for it too)
}

async function name(n) {
  if (names.has(n)) return;
  const got = await midi.request(P.ask.names(n), (b) => { const a = P.namesIn(b); return a?.n === n ? a : null; });
  if (!got) return;
  names.set(n, got.name);
  banks.set(Math.floor(n / 100), got.bank);
  if (n === program) draw();
}
async function takeEdit() {
  const asked = performance.now(), got = await midi.request(P.ask.sound(), P.soundIn);
  if (!got || editedAt > asked) return;
  got.forEach((v, i) => { patch[i] = v; });
}

async function follow(state) {                           // the FM-1's patch, lock and sound, where they moved
  const now = performance.now(), before = unit?.boot;
  unit = state;
  if (state.boot !== P.BOOT.running) return;
  if (before !== state.boot) names.clear();
  if (now - choseAt > 700) {                             // (not halfway through a choice made here)
    locked = state.locked;
    program = state.program ?? program;
  }
  if (now - volumeAt > 700) volume = state.volume;
  if (!dirty.size && !flushing && now - editedAt > 500 && state.sum !== P.sumOf(patch)) await takeEdit();
  await name(program);
}
async function poll() {
  if (polling) return;
  polling = true;
  let missed = 0;
  while (midi.connected()) {
    try {
      const state = busy ? null : await midi.request(P.ask.state(), P.stateIn, 1000);
      if (state) { missed = 0; await follow(state); draw(); }
      else if (!busy && ++missed > 4) midi.lost();
    } catch (e) {
      if (midi.connected()) throw e;                     // (unplugged between two requests)
    }
    await sleep(100);
  }
  polling = false;
  unit = null;
  draw();
}

async function connect() {
  if (midi.connected() || looking) return;
  looking = true;
  tell("LOOKING FOR THE FM-1...", true, 10000);
  try {
    const state = await midi.find(P.ask.state(), P.stateIn, (here) => { if (here) connect(); else { unit = null; tell("FM-1 UNPLUGGED", true); } });
    looking = false;
    if (!state) { tell("FM-1 NOT FOUND", true, 4000); return; }
    tell("FM-1 CONNECTED", true, 1200);
    names.clear();
    editedAt = 0;
    await follow(state);
  } catch (e) {
    tell(e.message, true, 5000);
  } finally {
    looking = false;
  }
  draw();
  poll();
}

/* ---------------------------------------------------------------- the buttons --- */
const entry = { digits: "", storing: false, to: null, timer: 0 };
const ready = () => {
  if (!midi.connected()) { tell("FM-1 NOT CONNECTED", true); return false; }
  return !unit || unit.boot === P.BOOT.running;          // (the display says what it waits for)
};

function clearEntry() {
  Object.assign(entry, { digits: "", storing: false, to: null });
  clearTimeout(entry.timer);
}
function choose(n) {
  clearEntry();
  if (!ready()) return;
  const all = (unit?.banks ?? 10) * 100;
  program = ((n % all) + all) % all;
  told = "";
  choseAt = performance.now();
  dirty.clear();
  editedAt = 0;
  play();
  name(program);
  draw();
}
async function play() {                                  // the patch chosen last
  const mine = choseAt;
  for (const m of P.select(program, locked)) {
    if (mine !== choseAt || !midi.connected()) return;
    midi.send(m);
    await sleep(P.SETTLE);
  }
}
const typed = (digits) => (locked ? program - (program % 100) : 0) + Number(digits);
function step(d) {                                       // with the bank locked, within its hundred
  const base = program - (program % 100);
  choose(locked ? base + (((program - base + d) % 100) + 100) % 100 : program + d);
}
function digit(d) {
  if (!ready()) return;
  clearTimeout(entry.timer);
  entry.timer = setTimeout(() => { clearEntry(); draw(); }, 10000);
  told = "";
  if (entry.to !== null) { entry.to = null; entry.digits = ""; }
  entry.digits += d;
  if (entry.storing && entry.digits.length === 3) {
    if (Number(entry.digits) < 200) entry.to = Number(entry.digits);
    else { entry.digits = ""; tell("ONLY 000 TO 199 STORE", true); }
  } else if (!entry.storing && entry.digits.length === (locked ? 2 : 3)) {
    choose(typed(entry.digits));
    return;
  }
  draw();
}
function enter() {
  if (entry.to !== null) storeIn(entry.to);
  else if (entry.digits && !entry.storing) choose(typed(entry.digits));
}
function storeKey() {
  if (!ready()) return;
  const was = entry.storing;
  clearEntry();
  entry.storing = !was;
  told = "";
  draw();
}
const stored = (n) => midi.request(P.ask.patch(n % 100), (b) => { const p = P.patchIn(b); return p?.n === n % 100 ? p.patch : null; });

async function alone(work) {                             // without the page's own polling between
  while (dirty.size) await sleep(20);
  busy = true;
  try { return await work(); } catch (e) { tell(e.message, true, 4000); return null; } finally { busy = false; }
}
// a preset's extras, asked for or just set
const extrasOf = (bytes, n) => midi.request(bytes, (b) => { const p = P.presetIn(b); return p?.n === n ? p : null; });

// the sound and the extras in use into preset n: the FM-1 does it, checks it and plays n
async function storeIn(n) {
  clearEntry();
  tell(`STORING IN ${three(n)}...`, true, 10000);
  const done = await alone(async () => {
    const answer = await midi.request(P.save(n), (b) => { const a = P.savedIn(b); return a?.n === n ? a : null; }, 8000);
    if (!answer?.ok) return false;
    program = n;
    choseAt = performance.now();
    await sleep(5 * P.SETTLE);
    if (!locked) midi.send(P.unlock());
    return true;
  });
  names.delete(n);
  tell(done ? `STORED IN ${three(n)}` : `NOT STORED IN ${three(n)}`, true, 3000);
  if (midi.connected()) name(program);
}

function download(messages, file) {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob(messages, { type: "application/octet-stream" }));
  a.download = file;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}
const FILES = { calpreset: C.calpreset, syx: C.syx };    // by the file's extension
async function saveSound(kind) {                         // as it is now, with the extras in use
  if (!ready()) return;
  const n = program, label = (names.get(n) ?? "").replace(/[^\w#+-]+/g, "_"), sound = [...patch];
  const extras = kind === "calpreset" ? (await alone(() => extrasOf(P.ask.preset(P.IN_USE), P.IN_USE)))?.extras : null;
  if (extras === undefined) { tell("THE FM-1 DID NOT ANSWER", true, 4000); return; }
  download(FILES[kind]([{ n: n % 100, patch: sound, extras }]), `matrix6000-${three(n)}${label ? `-${label}` : ""}.${kind}`);
  tell("SAVED IN THE COMPUTER", true);
}
async function dumpBank(kind) {
  if (!ready()) return;
  const b = Math.floor(program / 100), extras = kind === "calpreset";
  const got = await alone(async () => {
    midi.send(P.bank(b));
    const all = [], ask = async (what) => (await what()) ?? (await what());
    for (let n = 0; n < 100; n++) {
      const at = b * 100 + n, sound = await ask(() => stored(n)), own = extras ? await ask(() => extrasOf(P.ask.preset(at), at)) : { extras: null };
      if (!sound || !own) throw new Error(`NO ANSWER AT ${three(at)}`);
      all.push({ n, patch: sound, extras: own.extras });
      tell(`DUMP OF BANK ${b}: ${n + 1}/100`, true, 5000);
    }
    return all;
  });
  if (!locked && midi.connected()) midi.send(P.unlock());
  if (!got) return;
  download(FILES[kind](got), `matrix6000-bank${b}.${kind}`);
  tell(`BANK ${b} IN THE COMPUTER`, true, 3000);
}
function saveAs(which) {                                 // which file: the sheet asks
  if (!ready()) return;
  if (sheetOpen() === which) closeSheet();
  else openSheet(which, page);
  draw();
}

function load() {
  if (!ready()) return;
  const input = Object.assign(document.createElement("input"), { type: "file", accept: ".calpreset,.syx" });
  input.addEventListener("change", async () => {
    const file = C.read(new Uint8Array(await input.files[0].arrayBuffer())), found = file.presets;
    if (file.synth !== null && file.synth !== C.SYNTH) { tell(`A FILE FOR THE ${file.synth}`, true, 5000); return; }
    if (file.newer) { tell("MADE BY A NEWER EDITOR", true, 5000); return; }
    if (!found.length) { tell("NO PATCH IN THE FILE", true, 4000); return; }
    if (found.length > 1) { openSheet("Load a bank", page, file); tell(`${found.length} PATCHES IN THE FILE`, true); return; }
    const [{ patch: sound, extras }] = found;
    const ok = await alone(async () => {
      midi.send(P.toEdit(sound));
      await sleep(400);
      await takeEdit();
      if (!P.sameSound(patch, sound)) return false;
      return !extras || P.sameExtras((await extrasOf(P.toPreset(P.IN_USE, extras), P.IN_USE))?.extras, extras);
    });
    tell(ok ? "LOADED: STORE KEEPS IT" : "NOT LOADED: TRY AGAIN", true, 4000);
  });
  input.click();
}
// a file's presets into bank 0 or 1, each read back; a .syx says nothing of the extras, a .calpreset also which have none
async function loadBank({ synth, presets }, b) {
  const wrong = await alone(async () => {
    let bad = 0;
    midi.send(P.bank(b));
    for (const [i, { n, patch: sound, extras }] of presets.entries()) {
      const at = b * 100 + n;
      let ok = false;
      for (let tries = 0; tries < 2 && !ok; tries++) {
        midi.send(P.toStore(n, sound));
        const got = await stored(n);
        ok = got !== null && P.sameSound(got, sound);
        if (ok && synth !== null) {
          const set = await extrasOf(P.toPreset(at, extras), at);
          ok = set !== null && (extras ? P.sameExtras(set.extras, extras) : set.extras === null);
        }
      }
      bad += ok ? 0 : 1;
      names.delete(at);
      tell(`TO BANK ${b}: ${i + 1}/${presets.length}`, true, 5000);
    }
    return bad;
  });
  choose(b * 100 + presets[0].n);
  if (wrong === null) return;
  tell(wrong ? `${wrong} PATCHES NOT STORED` : `${presets.length} PATCHES IN BANK ${b}`, true, 4000);
}

async function restoreBank(b) {                          // bank 0 or 1 as it came from the factory
  const done = await alone(() => midi.request(P.toRestore(b), (m) => (bytesEqual(m, P.toRestore(b)) ? true : null), 2000));
  for (let n = 0; n < 100; n++) names.delete(b * 100 + n);
  if (done) choose(b * 100);
  tell(done ? `BANK ${b} IS THE FACTORY'S AGAIN` : "NOT RESTORED: TRY AGAIN", true, 4000);
}
const bytesEqual = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);

function flip() {                                        // the last signed parameter's sign
  if (lastSigned) set(lastSigned, -value(lastSigned));
}
function tab(which) {
  if (which === "PATCH" || sheetOpen() === which) closeSheet();
  else openSheet(which, page);
  draw();
}
const PRESS = {
  "+": () => step(1), "-": () => step(-1), ENTER: enter, STORE: storeKey, "STORE ": storeKey, "±": flip,
  "BANK LOCK": () => { if (ready()) { midi.send(locked ? P.unlock() : P.bank(Math.floor(program / 100))); locked = !locked; draw(); } },
  LOAD: load, SAVE: () => saveAs("Save the preset"), DUMP: () => saveAs("Save the bank"),
  NO: () => { if (entry.storing) { clearEntry(); draw(); } else step(-10); },
  YES: () => { if (entry.storing) enter(); else step(10); },
  "◁": () => step(-1), "▷": () => step(1),
  PATCHES: () => tab("PATCH"), BANKS: () => tab("BANKS"), MASTER: () => tab("MASTER"),
};
const TITLES = { "+": "Next patch", "-": "Previous patch", ENTER: "Enter", STORE: "Store the patch in bank 0 or 1", "STORE ": "Store",
  "BANK LOCK": "Bank lock", LOAD: "Load a .calpreset or .syx file", SAVE: "Save this patch as a file", DUMP: "Save the whole bank as a file",
  NO: "No; ten patches back", YES: "Yes; ten patches on", "◁": "Previous patch", "▷": "Next patch", "±": "Turn the last amount's sign around",
  PATCHES: "The panel", BANKS: "The banks' patches", MASTER: "Wi-Fi, tuning and vibrato" };

function buttons() {
  const hit = (label, [x, y, w, h], press) => {
    const b = place(make("button", "key", label), x, y, w, h);
    b.addEventListener("click", press);
    return b;
  };
  for (const [k, at] of Object.entries(L.BUTTONS)) {
    const b = hit(TITLES[k], at, PRESS[k]);
    if (k === "BANK LOCK") shows(() => locked, (v) => { b.classList.toggle("held", v); b.setAttribute("aria-pressed", v); });
    if (k.startsWith("STORE")) shows(() => entry.storing, (v) => b.classList.toggle("held", v));
  }
  const D = L.DIGITS;
  D.rows.forEach((r, j) => [...r].forEach((d, i) => { if (d !== " ") hit(d, [D.x + i * D.dx, D.y + j * D.dy, D.w, D.h], () => digit(d)); }));
  for (const [section, at] of Object.entries(L.BARS))
    hit(`${section}: all of its parameters`, at, () => { openSheet(section === "Master" ? "MASTER" : section, page); draw(); });
}

function head() {
  const [x0, y0, x1, y1] = L.DISPLAY;
  place(display, x0, y0, x1 - x0, y1 - y0);
  shows(line, (v) => { drawSegments(display, v.toUpperCase(), 26); display.setAttribute("aria-label", `Display: ${v}`); });
  const lit = place(make("div", "tab-on"), L.TABS.x, L.TABS.y, L.TABS.w - 4, L.TABS.h);
  shows(() => Math.max(0, L.TAB_NAMES.indexOf(sheetOpen())), (i) => { lit.style.left = `${L.TABS.x + L.TABS.w * i}px`; });
  L.TAB_NAMES.forEach((t, i) => place(make("button", "key", t), L.TABS.x + i * L.TABS.w, L.TABS.y, L.TABS.w - 4, L.TABS.h)
    .addEventListener("click", () => tab(t)));
  const firmware = words("", ...L.FIRMWARE, "small"), status = words("", ...L.LINK, "status");
  shows(() => (unit ? `FIRMWARE ${unit.version}` : "FIRMWARE"), (v) => { firmware.textContent = v; });
  shows(() => (midi.connected() ? `<b>CONNECTED:</b> <i>${unit?.link ? "MIDI + LINK" : "MIDI IN/OUT"}</i>` : "NOT CONNECTED: <i>CLICK HERE</i>"),
    (v) => { status.innerHTML = v; });
  const pill = make("button", "key", "Connect the FM-1");
  place(pill, L.PILL[0], L.PILL[1], L.PILL[2], L.PILL[3]);
  pill.addEventListener("click", connect);
  const extras = place(make("button", "key pill", "The arpeggiator, the sequencer, the chords and the octave"), ...L.EXTRAS);
  extras.addEventListener("click", () => tab("EXTRAS"));
  const playing = () => [["arp", "ARP"], ["seq", "SEQ"], ["chords", "CHORD"]].filter(([k]) => unit?.[k]).map(([, t]) => t).join(" ");
  shows(playing, (v) => { extras.innerHTML = v ? `<b>EXTRAS:</b> <i>${v}</i>` : "EXTRAS"; });
  shows(() => sheetOpen() === "EXTRAS", (v) => { extras.classList.toggle("open", v); extras.setAttribute("aria-expanded", v); });
}

// what the sheets (sheets.mjs) use of the page
const page = { layer, value, range, set, turns, choose, name, names, banks, loadBank, restoreBank, saveSound, dumpBank, storeIn, tell, connect, midi, alone,
  matrix: () => ({ get: (i, s) => value(`MOD${i} ${s}`), put: (i, s, v) => {
    const at = (t) => INDEX[`MOD${i} ${t}`];
    patch[at(s)] = v;
    if (!patch[at("SOURCE")]) patch[at("AMOUNT")] = patch[at("DESTINATION")] = 0;
    else if (!patch[at("DESTINATION")]) patch[at("DESTINATION")] = 1;
    edited(at("SOURCE"));
    draw();
  } }),
  get unit() { return unit; }, set unit(u) { unit = u; }, get program() { return program; }, redraw: draw };

function fit() {
  const z = Math.min(innerWidth / 2284, 1);
  document.documentElement.style.setProperty("--zoom", z);
}

head(); knobs(); faders(); switches(); lfoWaves(); envelopes(); matrix(); buttons();
addEventListener("resize", fit);
addEventListener("keydown", (e) => { if (e.key === "Escape" && sheetOpen()) { closeSheet(); draw(); } });
fit();
draw();
if (await midi.allowed()) connect();
