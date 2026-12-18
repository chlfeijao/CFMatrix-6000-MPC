// Copyright (c) 2026 Conte Audio Lab
// The Matrix-1000 patch's 134 bytes in the SysEx's order (tools/patch.py PARAMS): name, lowest and highest value.
const u = (bits) => [0, 2 ** bits - 1];
const s = [-63, 63];
const named = (n, list) => list.map(([name, ...range]) => [`${n} ${name}`, ...range]);

const LFO = [["SPEED", ...u(6)], ["TRIGGER", ...u(2)], ["LAG", ...u(1)], ["WAVESHAPE", 0, 6], ["RETRIGGER", ...u(5)],
  ["SAMPLE SOURCE", 0, 20], ["AMPLITUDE", ...u(6)]];
const ENV = [["TRIGGER", ...u(3)], ["DELAY", ...u(6)], ["ATTACK", ...u(6)], ["DECAY", ...u(6)], ["SUSTAIN", ...u(6)],
  ["RELEASE", ...u(6)], ["AMPLITUDE", ...u(6)], ["LFO TRIGGER", ...u(2)], ["MODE", ...u(2)]];
const FIXED = ["DCO1 FREQ BY LFO1", "DCO1 PW BY LFO2", "DCO2 FREQ BY LFO1", "DCO2 PW BY LFO2", "VCF FREQ BY ENV1",
  "VCF FREQ BY PRESSURE", "VCA1 BY VELOCITY", "VCA2 BY ENV2", "ENV1 AMP BY VELOCITY", "ENV2 AMP BY VELOCITY",
  "ENV3 AMP BY VELOCITY", "LFO1 AMP BY RAMP1", "LFO2 AMP BY RAMP2", "PORTAMENTO BY VELOCITY", "VCF FM BY ENV3",
  "VCF FM BY PRESSURE", "LFO1 SPEED BY PRESSURE", "LFO2 SPEED BY KEYBOARD"];

export const PARAMS = [
  ...Array.from({ length: 8 }, (_, i) => [`NAME${i}`, ...u(6)]),
  ["KEYBOARD MODE", ...u(2)],
  ["DCO1 FREQ", ...u(6)], ["DCO1 WAVESHAPE", ...u(6)], ["DCO1 PW", ...u(6)], ["DCO1 FIXED MODS", ...u(2)],
  ["DCO1 WAVE ENABLE", ...u(2)],
  ["DCO2 FREQ", ...u(6)], ["DCO2 WAVESHAPE", ...u(6)], ["DCO2 PW", ...u(6)], ["DCO2 FIXED MODS", ...u(2)],
  ["DCO2 WAVE ENABLE", ...u(3)], ["DCO2 DETUNE", -31, 31], ["MIX", ...u(6)],
  ["DCO1 PORTAMENTO", ...u(2)], ["DCO1 CLICK", ...u(1)], ["DCO2 KEYBOARD", ...u(2)], ["DCO2 CLICK", ...u(1)],
  ["SYNC MODE", ...u(2)],
  ["VCF FREQ", ...u(7)], ["VCF RESONANCE", ...u(6)], ["VCF FIXED MODS", ...u(2)], ["VCF KEYBOARD", ...u(2)],
  ["VCF FM", ...u(6)], ["VCA1", ...u(6)], ["PORTAMENTO RATE", ...u(6)], ["LAG MODE", ...u(2)], ["LEGATO", ...u(1)],
  ...named("LFO1", LFO), ...named("LFO2", LFO),
  ...named("ENV1", ENV), ...named("ENV2", ENV), ...named("ENV3", ENV),
  ["TRACK SOURCE", 0, 20], ...Array.from({ length: 5 }, (_, i) => [`TRACK POINT${i + 1}`, ...u(6)]),
  ["RAMP1 RATE", ...u(6)], ["RAMP1 MODE", ...u(2)], ["RAMP2 RATE", ...u(6)], ["RAMP2 MODE", ...u(2)],
  ...FIXED.map((n) => [n, ...s]),
  ...Array.from({ length: 10 }, (_, i) => [[`MOD${i} SOURCE`, 0, 20], [`MOD${i} AMOUNT`, ...s],
    [`MOD${i} DESTINATION`, 0, 32]]).flat(),
];
export const INDEX = Object.fromEntries(PARAMS.map(([name], i) => [name, i]));

export const SOURCES = ["unused", "ENV 1", "ENV 2", "ENV 3", "LFO 1", "LFO 2", "Vibrato", "Ramp 1", "Ramp 2", "Key",
  "Portamento", "Tracking", "Gate", "Vel", "Rel Vel", "Pressure", "Pedal 1", "Pedal 2", "Lever 1", "Mod Wheel", "Lever 3"];
// two lines each, as the drawing's heads
export const DESTINATIONS = ["unused", "DCO 1|Freq", "DCO 1|PW", "DCO 1|Shape", "DCO 2|Freq", "DCO 2|PW", "DCO 2|Shape",
  "|Mix", "VCF|FM", "VCF|Freq", "VCF|Res", "|VCA 1", "|VCA 2", "ENV 1|Delay", "ENV 1|Attack", "ENV 1|Decay",
  "ENV 1|Release", "ENV 1|Amp", "ENV 2|Delay", "ENV 2|Attack", "ENV 2|Decay", "ENV 2|Release", "ENV 2|Amp", "ENV 3|Delay",
  "ENV 3|Attack", "ENV 3|Decay", "ENV 3|Release", "ENV 3|Amp", "LFO 1|Speed", "LFO 1|Amp", "LFO 2|Speed", "LFO 2|Amp",
  "Porta|Time"];

// a patch of our own to show before the FM-1 sends its own
export const START = (() => {
  const p = PARAMS.map(([, lo]) => Math.max(0, lo));
  const set = (o) => Object.entries(o).forEach(([k, v]) => { p[INDEX[k]] = v; });
  set({ "DCO1 FREQ": 24, "DCO1 PW": 31, "DCO1 WAVE ENABLE": 3, "DCO2 FREQ": 36, "DCO2 PW": 24, "DCO2 WAVE ENABLE": 2,
    "DCO2 DETUNE": 4, MIX: 31, "DCO2 KEYBOARD": 1, "VCF FREQ": 62, "VCF RESONANCE": 18, "VCF KEYBOARD": 2, "VCF FM": 6,
    VCA1: 63, "VCF FREQ BY ENV1": 38, "VCA1 BY VELOCITY": 24, "VCA2 BY ENV2": 63, "LFO1 SPEED": 34, "LFO1 AMPLITUDE": 20,
    "LFO2 SPEED": 22, "LFO2 WAVESHAPE": 4, "LFO2 AMPLITUDE": 40, "DCO1 PW BY LFO2": 18, "DCO2 PW BY LFO2": -14,
    "ENV1 ATTACK": 12, "ENV1 DECAY": 34, "ENV1 SUSTAIN": 30, "ENV1 RELEASE": 24, "ENV1 AMPLITUDE": 60,
    "ENV2 ATTACK": 6, "ENV2 DECAY": 20, "ENV2 SUSTAIN": 44, "ENV2 RELEASE": 30, "ENV2 AMPLITUDE": 63,
    "ENV3 DELAY": 10, "ENV3 ATTACK": 18, "ENV3 DECAY": 24, "ENV3 SUSTAIN": 16, "ENV3 RELEASE": 12, "ENV3 AMPLITUDE": 63,
    "RAMP1 RATE": 40, "RAMP2 RATE": 20 });
  [[4, 12, 1], [4, 8, 4], [1, 21, 9], [3, 16, 8], [13, 30, 12], [9, 42, 9], [19, 25, 1], [19, 25, 4]].forEach(([a, v, d], i) =>
    set({ [`MOD${i} SOURCE`]: a, [`MOD${i} AMOUNT`]: v, [`MOD${i} DESTINATION`]: d }));
  return p;
})();

/* ---------------------------------------------------------------- the panel's sections, every parameter --- */
// the settings' words as the FM-1's own pages write them (ui/patch.c); tests/check_params.py compares the two
const ONOFF = ["Off", "On"], LEVERS = ["Off", "Bender", "Vibrato", "Both"], KEYB = ["Off", "Porta", "Keyboard", "Both"];
const TRIG = ["Single", "Multi", "Ext", "Ext gated"];
export const LFO_WAVES = ["Triangle", "Saw up", "Saw down", "Square", "Random", "Noise", "Sampled"];
const env = (n) => [`Envelope ${n}`, [["Delay", `ENV${n} DELAY`], ["Attack", `ENV${n} ATTACK`], ["Decay", `ENV${n} DECAY`],
  ["Sustain", `ENV${n} SUSTAIN`], ["Release", `ENV${n} RELEASE`], ["Level", `ENV${n} AMPLITUDE`],
  ["Level by velocity", `ENV${n} AMP BY VELOCITY`],
  ["Trigger", `ENV${n} TRIGGER`, ["Single", "S reset", "Multi", "M reset", "Ext", "E reset", "Ext M", "Ext M rst"]],
  ["Mode", `ENV${n} MODE`, ["Normal", "DADR", "Free run", "DADR free"]],
  ["LFO trigger", `ENV${n} LFO TRIGGER`, ["Off", "Gated", "LFO 1", "LFO gated"]]]];
const lfo = (n, by, word) => [`LFO ${n}`, [["Speed", `LFO${n} SPEED`], [`Speed by ${word}`, `LFO${n} SPEED BY ${by}`],
  ["Level", `LFO${n} AMPLITUDE`], [`Level by ramp ${n}`, `LFO${n} AMP BY RAMP${n}`], ["Wave", `LFO${n} WAVESHAPE`, LFO_WAVES],
  ["Trigger", `LFO${n} TRIGGER`, ["Free", "Single", "Multi", "Ext"]], ["Retrigger point", `LFO${n} RETRIGGER`],
  ["Lag", `LFO${n} LAG`, ONOFF], ["Sampled source", `LFO${n} SAMPLE SOURCE`, SOURCES]]];
const VOICE = ["Voice", [["Key mode", "KEYBOARD MODE", ["Reassign", "Rotate", "Unison", "Rob"]], ["Portamento", "PORTAMENTO RATE"],
  ["Portamento by velocity", "PORTAMENTO BY VELOCITY"], ["Portamento mode", "LAG MODE", ["Speed", "Time", "Expo", "Expo 2"]],
  ["Legato", "LEGATO", ONOFF]]];
export const SECTIONS = {
  "DCO 1": [["DCO 1", [["Frequency", "DCO1 FREQ"], ["Shape", "DCO1 WAVESHAPE"], ["Width", "DCO1 PW"],
    ["Waves", "DCO1 WAVE ENABLE", ["Off", "Pulse", "Saw", "Pulse+Saw"]], ["Pitch by LFO 1", "DCO1 FREQ BY LFO1"],
    ["Width by LFO 2", "DCO1 PW BY LFO2"], ["Sync", "SYNC MODE", ["Off", "Soft", "Medium", "Hard"]],
    ["Levers", "DCO1 FIXED MODS", LEVERS], ["Portamento", "DCO1 PORTAMENTO", ONOFF], ["Click", "DCO1 CLICK", ONOFF]]]],
  "DCO 2": [["DCO 2", [["Frequency", "DCO2 FREQ"], ["Detune", "DCO2 DETUNE"], ["Shape", "DCO2 WAVESHAPE"], ["Width", "DCO2 PW"],
    ["Waves", "DCO2 WAVE ENABLE", ["Off", "Pulse", "Saw", "Pulse+Saw", "Noise", "Pul+Noise", "Saw+Noise", "All"]],
    ["Pitch by LFO 1", "DCO2 FREQ BY LFO1"], ["Width by LFO 2", "DCO2 PW BY LFO2"], ["Levers", "DCO2 FIXED MODS", LEVERS],
    ["Keyboard", "DCO2 KEYBOARD", KEYB], ["Click", "DCO2 CLICK", ONOFF]]]],
  "Mix, FM & ramps": [["Levels", [["Mix", "MIX"], ["VCA 1", "VCA1"], ["VCA 1 by velocity", "VCA1 BY VELOCITY"],
    ["VCA 2 by envelope 2", "VCA2 BY ENV2"], ["VCF FM", "VCF FM"], ["VCF FM by envelope 3", "VCF FM BY ENV3"],
    ["VCF FM by pressure", "VCF FM BY PRESSURE"]]],
  ["Ramps & tracking", [["Ramp 1", "RAMP1 RATE"], ["Ramp 1 trigger", "RAMP1 MODE", TRIG], ["Ramp 2", "RAMP2 RATE"],
    ["Ramp 2 trigger", "RAMP2 MODE", TRIG], ["Tracking of", "TRACK SOURCE", SOURCES],
    ...[1, 2, 3, 4, 5].map((i) => [`Tracking point ${i}`, `TRACK POINT${i}`])]]],
  VCF: [["VCF", [["Frequency", "VCF FREQ"], ["Resonance", "VCF RESONANCE"], ["Frequency by envelope 1", "VCF FREQ BY ENV1"],
    ["Frequency by pressure", "VCF FREQ BY PRESSURE"], ["Keyboard", "VCF KEYBOARD", KEYB], ["Levers", "VCF FIXED MODS", LEVERS],
    ["FM", "VCF FM"], ["FM by envelope 3", "VCF FM BY ENV3"], ["FM by pressure", "VCF FM BY PRESSURE"]]]],
  Envelopes: [env(1), env(2), env(3)],
  LFOs: [lfo(1, "PRESSURE", "pressure"), lfo(2, "KEYBOARD", "keyboard"), VOICE],
};
