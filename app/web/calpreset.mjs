// Copyright (c) 2026 Conte Audio Lab
// The preset files. A .calpreset, the same format for all of Conte Audio Lab's synths, is SysEx messages in a row:
//   F0 7D 43 41 4C version name.. F7        the first: "CAL", and the synth it is for
//   the synth's own patch message           a preset's sound (here Oberheim's, as in a .syx)
//   F0 7D 44 4D 10 number on value(2).. F7  its extras, when it has any (app.c 08's on and values)
// So what reads only the sound skips the others, as the Matrix-1000's OS does (tests/extras.mjs). A .syx has the sound alone.
import * as P from "./protocol.mjs";

export const SYNTH = "MATRIX 6000";
const VERSION = 1, HEAD = [0x7d, 0x43, 0x41, 0x4c], EXTRAS = [0x7d, 0x44, 0x4d, 0x10];
const starts = (b, with_) => with_.every((v, i) => b[i + 1] === v);

const header = () => Uint8Array.from([0xf0, ...HEAD, VERSION, ...[...SYNTH].map((c) => c.charCodeAt(0)), 0xf7]);
const extrasOut = (n, e) => Uint8Array.from([0xf0, ...EXTRAS, n, ...P.extrasBytes(e), 0xf7]);

// presets: [{n, patch, extras}], n the place in a bank, extras null or {on, values}
export const calpreset = (presets) => [header(), ...presets.flatMap(({ n, patch, extras }) =>
  [P.toStore(n, patch), ...(extras ? [extrasOut(n, extras)] : [])])];
export const syx = (presets) => presets.map(({ n, patch }) => P.toStore(n, patch));

// either file's presets, and the synth a .calpreset is for (null: a .syx); newer: made by a later version of this format
export function read(bytes) {
  const file = { synth: null, newer: false, presets: [] };
  for (const b of P.messagesIn(bytes)) {
    const sound = P.patchIn(b), last = file.presets.at(-1);
    if (sound) file.presets.push({ ...sound, extras: null });
    else if (starts(b, HEAD)) { file.synth = String.fromCharCode(...b.slice(6, -1)); file.newer = b[5] > VERSION; }
    else if (starts(b, EXTRAS) && last?.n === b[5]) last.extras = P.extrasFrom(b.slice(6, -1));
  }
  return file;
}
