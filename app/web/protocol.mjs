// Copyright (c) 2026 Conte Audio Lab
// The bytes between the page and the FM-1: Oberheim's SysEx (F0 10 06 ..., which the OS answers, docs/rea.md) and the
// editor's own (F0 7D 44 4D ..., app.c). Pure: no MIDI port, no page.
import { INDEX, PARAMS } from "./params.mjs";

export const PATCH_N = PARAMS.length, FIRST = 8;         // bytes 0-7 are the name
const PATCH_LENGTH = 5 + 2 * PATCH_N + 2, MASTER_N = 172, MASTER_LENGTH = 5 + 2 * MASTER_N + 2;

/* the OS's numbers for a remote edit (op 06); the matrix has its own message (op 0B) */
const ENV = ["DELAY", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "AMPLITUDE", "AMP BY VELOCITY", "TRIGGER", "MODE", "LFO TRIGGER"];
const lfo = (n, by) => ["SPEED", `SPEED BY ${by}`, "WAVESHAPE", "RETRIGGER", "AMPLITUDE", `AMP BY RAMP${n}`, "TRIGGER", "LAG",
  "SAMPLE SOURCE"].map((s) => `LFO${n} ${s}`);
const NUMBERS = {
  0: ["DCO1 FREQ", "DCO1 FREQ BY LFO1", "SYNC MODE", "DCO1 PW", "DCO1 PW BY LFO2", "DCO1 WAVESHAPE", "DCO1 WAVE ENABLE",
    "DCO1 FIXED MODS", "DCO1 PORTAMENTO", "DCO1 CLICK"],
  10: ["DCO2 FREQ", "DCO2 FREQ BY LFO1", "DCO2 DETUNE", "DCO2 PW", "DCO2 PW BY LFO2", "DCO2 WAVESHAPE", "DCO2 WAVE ENABLE",
    "DCO2 FIXED MODS", "DCO2 KEYBOARD", "DCO2 CLICK"],
  20: ["MIX", "VCF FREQ", "VCF FREQ BY ENV1", "VCF FREQ BY PRESSURE", "VCF RESONANCE", "VCF FIXED MODS", "VCF KEYBOARD",
    "VCA1", "VCA1 BY VELOCITY", "VCA2 BY ENV2", "VCF FM", "VCF FM BY ENV3", "VCF FM BY PRESSURE"],
  33: ["TRACK SOURCE", "TRACK POINT1", "TRACK POINT2", "TRACK POINT3", "TRACK POINT4", "TRACK POINT5"],
  40: ["RAMP1 RATE", "RAMP1 MODE", "RAMP2 RATE", "RAMP2 MODE", "PORTAMENTO RATE", "PORTAMENTO BY VELOCITY", "LAG MODE",
    "LEGATO", "KEYBOARD MODE"],
  50: ENV.map((s) => `ENV1 ${s}`), 60: ENV.map((s) => `ENV2 ${s}`), 70: ENV.map((s) => `ENV3 ${s}`),
  80: lfo(1, "PRESSURE"), 90: lfo(2, "KEYBOARD"),
};
export const PARAM_OF = Object.fromEntries(Object.entries(NUMBERS)
  .flatMap(([first, names]) => names.map((name, i) => [name, Number(first) + i])));

const oberheim = (...data) => Uint8Array.from([0xf0, 0x10, 0x06, ...data, 0xf7]);
const editor = (...data) => Uint8Array.from([0xf0, 0x7d, 0x44, 0x4d, ...data, 0xf7]);
const program = (n) => [n >> 7, n & 127];

/* ---------------------------------------------------------------- to the FM-1 --- */
export const ask = {
  state: () => editor(2),
  names: (n) => editor(3, ...program(n)),
  link: (on) => editor(4, on ? 1 : 0),
  extras: () => editor(7),
  sound: () => editor(5),                                // the edit buffer as it is now
  edit: () => oberheim(4, 4, 0),                         // the same from the OS, after what it still has to do
  patch: (n) => oberheim(4, 1, n),                       // of the bank in use
  master: () => oberheim(4, 3, 0),
  preset: (n) => editor(8, ...program(n)),               // its extras; IN_USE: the ones in use
};
// the arpeggiator, the sequencer, the chords and the keys' octave, by number (app.c EX_*, ui/perform.h PF_*)
export const EXTRA = { mode: 0, range: 1, tempo: 2, div: 3, gate: 4, latch: 5, track: 6, seqDiv: 22, seqGate: 23, key: 24, scale: 25,
  type: 26, voicing: 27, octave: 28, arp: 29, seq: 30, chord: 31, kept: 32, clock: 33, preset: 34, ignore: 35 };
const EXTRAS_N = 36;
export const PRESET = { none: 0, changed: 1, same: 2 };  // EXTRA.preset: the extras in use against the preset's
export const setExtra = (n, v) => editor(7, n, ...program(v));   // answered with them all, as ask.extras
export function extrasIn(b) {
  return isEditor(b, 7) && b.length === 6 + 2 * EXTRAS_N
    ? Array.from({ length: EXTRAS_N }, (_, i) => (b[5 + 2 * i] << 7) | b[6 + 2 * i]) : null;
}
// a preset's extras, {on: 1 the arpeggiator + 4 the chords, values: the first 28 of EXTRA}
export const IN_USE = 0x3fff, PRESET_VALUES = 28;
export const extrasBytes = ({ on, values }) => [on, ...values.flatMap(program)];
export const extrasFrom = (b) => (b.length === 1 + 2 * PRESET_VALUES
  ? { on: b[0], values: Array.from({ length: PRESET_VALUES }, (_, i) => (b[1 + 2 * i] << 7) | b[2 + 2 * i]) } : null);
export const toPreset = (n, extras) => editor(8, ...program(n), ...(extras ? [1, ...extrasBytes(extras)] : [0]));
export const presetIn = (b) => (isEditor(b, 8) && b.length === 9 + 1 + 2 * PRESET_VALUES
  ? { n: (b[5] << 7) | b[6], extras: b[7] ? extrasFrom(b.slice(8, -1)) : null } : null);
export const sameExtras = (a, b) => a?.on === b?.on && String(a?.values) === String(b?.values);
// the edit buffer and the extras in use into preset n, 000-199, which plays then; answered when it is done
export const save = (n) => editor(9, ...program(n));
export const savedIn = (b) => (isEditor(b, 9) && b.length === 9 ? { n: (b[5] << 7) | b[6], ok: b[7] > 0 } : null);
// seq.c seq_hit: whether a track plays on a step
export function hits(steps, pulses, rotate) {
  return Array.from({ length: steps }, (_, s) => (((s + steps - rotate) % steps) * pulses) % steps < pulses);
}
export const volume = (v) => Uint8Array.from([0xb0, 7, v]);
export const bank = (b) => oberheim(0x0a, b);            // and the bank lock on
export const unlock = () => oberheim(0x0c);

// patch n played, the bank lock left as it was; SETTLE ms between them, or the OS unlocks before it changes the program
export const SETTLE = 40;
export function select(n, locked) {
  return [bank(Math.floor(n / 100)), Uint8Array.from([0xc0, n % 100]), ...(locked ? [] : [unlock()])];
}

// what an edit of byte i sends: a parameter, or the whole of its matrix connection; null: the name's
export function edit(patch, i) {
  const [name] = PARAMS[i], mod = /^MOD(\d) /.exec(name);
  if (mod) {
    const k = Number(mod[1]), v = (s) => patch[INDEX[`MOD${k} ${s}`]] & 127;
    return oberheim(0x0b, k, v("SOURCE"), v("AMOUNT"), v("DESTINATION"));
  }
  return name in PARAM_OF ? oberheim(6, PARAM_OF[name], patch[i] & 127) : null;
}

// how long the OS takes over an edit, in ms, so that a drag does not queue up behind itself (ui/patch.c patch_pace:
// 98 to 114 with six notes held where it compiles the modulations again, 27 at most elsewhere)
const COMPILED = / BY |^MOD\d| FIXED MODS$| WAVE ENABLE$| CLICK$|^DCO1 PORTAMENTO$|^DCO2 KEYBOARD$|^VCF KEYBOARD$|^VCA1$|^LAG MODE$|^LEGATO$/;
export const pace = (i) => (PARAMS[i][0] !== "VCA2 BY ENV2" && COMPILED.test(PARAMS[i][0]) ? 130 : 30);

/* ---------------------------------------------------------------- data in nibbles, low then high --- */
function packed(head, data) {
  const bytes = data.map((v) => v & 255), sum = bytes.reduce((a, v) => a + v, 0);
  return oberheim(...head, ...bytes.flatMap((v) => [v & 15, v >> 4]), sum & 127);
}
function unpacked(b) {
  const data = [];
  for (let i = 5; i + 3 < b.length; i += 2) data.push((b[i] & 15) | ((b[i + 1] & 15) << 4));
  const sum = data.reduce((a, v) => a + v, 0) & 127;
  return sum === b[b.length - 2] ? data : null;
}
const ours = (b, length) => b.length === length && b[0] === 0xf0 && b[1] === 0x10 && b[2] === 6 && b[length - 1] === 0xf7;

export const toRestore = (b) => editor(0x0b, b);          // bank 0 or 1 as it came from the factory; answered with the same
export const toStore = (n, patch) => packed([1, n], patch);      // into place n of the bank in use
export const toEdit = (patch) => packed([0x0d, 0], patch);       // into the edit buffer
export const toMaster = (data) => packed([3, 3], data);

// a single patch: {n, patch}, the values signed where the parameter is; null for another message or a broken one
export function patchIn(b) {
  if (!ours(b, PATCH_LENGTH) || (b[3] !== 1 && b[3] !== 0x0d)) return null;
  const data = unpacked(b);
  return data && { n: b[4], patch: signs(data) };
}
const signs = (data) => data.map((v, i) => (PARAMS[i][1] < 0 && v > 127 ? v - 256 : v));
export function soundIn(b) {
  return isEditor(b, 5) && b.length === 6 + 2 * PATCH_N ? signs(PARAMS.map((_, i) => b[5 + 2 * i] | (b[6 + 2 * i] << 4))) : null;
}
export function masterIn(b) {
  return ours(b, MASTER_LENGTH) && b[3] === 3 ? unpacked(b) : null;
}

/* ---------------------------------------------------------------- the editor's answers --- */
const isEditor = (b, op) => b.length > 5 && b[0] === 0xf0 && b[1] === 0x7d && b[2] === 0x44 && b[3] === 0x4d && b[4] === op;
const text = (b) => String.fromCharCode(...b);

export const BOOT = { starting: 1, running: 2, loading: 4 };   // app.c BOOT_*
export function stateIn(b) {
  if (!isEditor(b, 2) || b.length < 16) return null;
  const n = (b[5] << 7) | b[6], on = b[10];
  return { program: n === 0x3fff ? null : n, locked: b[7] > 0, sum: (b[8] << 7) | b[9], page: b[11], octave: b[12] - 2, volume: b[13], banks: b[14],
    arp: (on & 1) > 0, seq: (on & 2) > 0, chords: (on & 4) > 0, link: (on & 8) > 0, boot: on >> 4, version: text(b.slice(15, -1)) };
}
export function namesIn(b) {
  if (!isEditor(b, 3)) return null;
  const [bankName, name] = text(b.slice(7, -1)).split("\n");
  return { n: (b[5] << 7) | b[6], bank: bankName, name: name ?? "" };
}

// app.c's edit_sum, of the sound the page holds
export function sumOf(patch) {
  return patch.reduce((a, v, i) => (i < FIRST ? a : a + (i + 1) * (v & 255)), 0) & 0x3fff;
}

// whether a stored patch sounds as the one sent: the record keeps five bits of ENV 2's delay, and nothing of a
// matrix connection without a source
export function sameSound(a, b) {
  const kept = (p) => p.slice(FIRST).map((v, k) => {
    const name = PARAMS[k + FIRST][0], mod = /^MOD\d/.exec(name);
    if (mod && !p[INDEX[`${mod[0]} SOURCE`]]) return 0;
    return name === "ENV2 DELAY" ? v & 31 : v;
  });
  return kept(a).join() === kept(b).join();
}

// a file's SysEx messages, F0 to F7
export function messagesIn(bytes) {
  const found = [];
  let from = -1;
  bytes.forEach((v, i) => {
    if (v === 0xf0) from = i;
    else if (v === 0xf7 && from >= 0) { found.push(bytes.slice(from, i + 1)); from = -1; }
  });
  return found;
}

/* ---------------------------------------------------------------- the master's bytes --- */
export const MASTER = { speed: 1, speedSource: 2, speedAmount: 3, wave: 4, amplitude: 5, ampSource: 6, ampAmount: 7, tune: 8,
  transpose: 34 };
export const signed = (v) => (v > 127 ? v - 256 : v);
