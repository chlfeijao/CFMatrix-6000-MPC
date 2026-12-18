// Copyright (c) 2026 Conte Audio Lab
// Where each control is on the panel, in the pixels of the owner's drawing (2720 x 1530; tools/panel_art.py).
export const CROP = [218, 210, 2502, 1422];
export const KNOB = 68;                                  // parts/knob.png, its pointer up
export const KNOBS = [
  ["DCO1 FREQ", 439, 631], ["DCO1 WAVESHAPE", 564, 631], ["DCO1 PW", 690, 631],
  ["DCO1 FREQ BY LFO1", 439, 776], ["DCO1 PW BY LFO2", 564, 776],
  ["DCO2 FREQ", 991, 631], ["DCO2 DETUNE", 1116, 631],
  ["DCO2 WAVESHAPE", 858, 776], ["DCO2 PW", 975, 776], ["DCO2 FREQ BY LFO1", 1092, 776], ["DCO2 PW BY LFO2", 1209, 776],
  ["VCF FM BY ENV3", 1355, 631], ["VCF FM BY PRESSURE", 1481, 631], ["MIX", 1608, 631], ["VCF FM", 1737, 631],
  ["VCA1", 1865, 631], ["RAMP1 RATE", 1355, 776], ["RAMP2 RATE", 1481, 776], ["VCA1 BY VELOCITY", 1737, 776],
  ["VCA2 BY ENV2", 1865, 776],
  ["VCF RESONANCE", 2201, 631], ["VCF FREQ BY ENV1", 2329, 631], ["VCF FREQ BY PRESSURE", 2201, 776],
  ["VCF KEYBOARD", 2352, 776],
  ["LFO1 SPEED", 435, 1326], ["LFO1 AMPLITUDE", 551, 1326], ["LFO2 SPEED", 897, 1326], ["LFO2 AMPLITUDE", 1013, 1326],
  ["PORTAMENTO RATE", 2110, 1009],
];
// switches: their LED; a press steps through the values
export const TOGGLES = [["SYNC MODE", 689, 756], ["DCO2 KEYBOARD", 1221, 612], ["VCF FIXED MODS", 2432, 611],
  ["LFO1 TRIGGER", 649, 1305], ["LFO2 TRIGGER", 1111, 1305]];
export const UNISON = [2233, 988];
// lit cells: the parameter's bit (mask) at a place, the hit area running over its name
export const CELLS = [
  ["DCO1 WAVE ENABLE", 2, 281, 600], ["DCO1 WAVE ENABLE", 1, 281, 625], ["DCO1 CLICK", 1, 281, 649],
  ["DCO1 PORTAMENTO", 1, 281, 673],
  ["DCO2 WAVE ENABLE", 2, 833, 600], ["DCO2 WAVE ENABLE", 1, 833, 625], ["DCO2 WAVE ENABLE", 4, 833, 649],
  ["DCO2 CLICK", 1, 833, 673],
];
export const RAMP_MODES = [["RAMP1 MODE", 1576, 758], ["RAMP2 MODE", 1576, 782]];
export const CUTOFF = { x: 2051, top: 614, foot: 783 };
export const VOLUME = { x: 1977, top: 1002, foot: 1144 };
export const VOICE_MODE = { x: 2339, y: 1008, step: 18 };
export const LFO_WAVES = { x: [266, 728], y: 1260, step: 19.4 };
export const ENVS = [[412, 640], [676, 889], [924, 1138]];
export const ENV_Y = [979, 1075];
export const MATRIX = { x: 1392, y: 1041, dx: 61.8, dy: 45, w: 54, h: 37, names: 1244, heads: 988 };
export const DISPLAY = [1386, 319, 1897, 367];
export const FIRMWARE = [2365, 415];
export const LINK = [2330, 241];
export const TABS = { x: 1965, y: 324, w: 98, h: 40 };
// buttons drawn on the panel: x, y, width, height
export const BUTTONS = { "+": [1374, 394, 80, 43], "-": [1469, 394, 80, 43], ENTER: [1564, 394, 87, 43], STORE: [1666, 394, 88, 43],
  "BANK LOCK": [1779, 394, 128, 43], LOAD: [1961, 394, 79, 43], SAVE: [2055, 394, 78, 43], DUMP: [2148, 394, 82, 43],
  "STORE ": [2058, 1261, 58, 51], "±": [2190, 1261, 58, 51], NO: [2026, 1319, 58, 51], "◁": [2091, 1319, 58, 51],
  "▷": [2157, 1319, 58, 51], YES: [2223, 1319, 58, 51], PATCHES: [2335, 1121, 95, 51], BANKS: [2335, 1199, 95, 51],
  MASTER: [2335, 1279, 95, 51] };
export const DIGITS = { x: 2058, y: 1084, dx: 66, dy: 59, w: 58, h: 51, rows: ["789", "456", "123", " 0 "] };
export const PILL = [2184, 221, 293, 39];
export const EXTRAS = [1876, 221, 293, 39];               // beside it, in the same shape
export const TAB_NAMES = ["PATCH", "MASTER", "BANKS", "ROM", "HELP"];
// the sections' blue bars: each opens all of its parameters
export const BARS = { "DCO 1": [351, 501, 384, 25], "DCO 2": [876, 501, 367, 25], "Mix, FM & ramps": [1546, 501, 366, 25],
  VCF: [2035, 501, 418, 25], Envelopes: [421, 878, 720, 25], LFOs: [341, 1159, 800, 25], Matrix: [1485, 878, 384, 25],
  Master: [2247, 878, 206, 25] };
export const SHEET = [241, 476, 2237, 924];
