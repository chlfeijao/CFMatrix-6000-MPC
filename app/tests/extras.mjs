// Copyright (c) 2026 Conte Audio Lab
// The presets' extras: the files (web/calpreset.mjs); with a simulator (node tests/extras.mjs MATRIX6000_HOST FLASH.bin, run
// where its files may go), also on the OS: a flash from before there were extras, SAVE on the panel, the recall, a power cut,
// the options, a sound another editor wrote over, and a bank through a .calpreset into another FM-1.
import { spawnSync } from "node:child_process";
import { readFileSync, writeFileSync } from "node:fs";
import { crc32 } from "node:zlib";
import * as C from "../web/calpreset.mjs";
import { INDEX, START } from "../web/params.mjs";
import * as P from "../web/protocol.mjs";

let failed = 0;
function check(what, got, want) {
  const g = JSON.stringify(got), w = JSON.stringify(want);
  if (g !== w) { failed++; console.log(`FAIL ${what}: ${g?.slice(0, 400)}, want ${w?.slice(0, 400)}`); }
}
const join = (messages) => Uint8Array.from(messages.flatMap((m) => [...m]));
const X = P.EXTRA;
const DEFAULTS = [0, 1, 120, 3, 50, 0, 16, 4, 0, 36, 16, 3, 2, 48, 12, 5, 0, 55, 16, 0, 0, 60, 3, 50, 0, 0, 0, 0];
const some = (k) => ({ on: [0, 1, 4, 5][k % 4], values: [k % 5, 1 + (k % 4), 40 + 2 * k, k % 6, 10 + (k % 90), k % 2,
  ...[0, 1, 2, 3].flatMap((t) => [1 + ((k + 7 * t) % 32), (k + t) % (2 + ((k + 7 * t) % 32)), k % (1 + ((k + 7 * t) % 32)), (k + 31 * t) % 128]),
  (k + 1) % 6, 100 - (k % 90), k % 12, k % 10, (k + 3) % 10, k % 6] });
const sound = (k) => { const p = [...START]; p[INDEX["VCF FREQ"]] = k; p[INDEX["DCO2 DETUNE"]] = (k % 63) - 31; return p; };

const three = [0, 1, 2].map((n) => ({ n, patch: sound(n), extras: n === 1 ? null : some(n) }));
const file = join(C.calpreset(three));
check("a .calpreset there and back", C.read(file), { synth: "MATRIX 6000", newer: false, presets: three });
check("a .syx has the sound alone", C.read(join(C.syx(three))), { synth: null, newer: false, presets: three.map((p) => ({ ...p, extras: null })) });
check("its sounds for what knows nothing of the extras", P.messagesIn(file).map(P.patchIn).filter(Boolean).map((p) => p.n), [0, 1, 2]);
const other = [...file];
other.splice(6, 6, ...[..."DCO-2!"].map((c) => c.charCodeAt(0)));
check("another synth's", C.read(Uint8Array.from(other)).synth, "DCO-2! 6000");
check("an answer", P.presetIn(Uint8Array.from([0xf0, 0x7d, 0x44, 0x4d, 8, 1, 2, 1, ...P.extrasBytes(some(9)), 0xf7])), { n: 130, extras: some(9) });

const [, , host, flash] = process.argv;
const hex = (m) => `sysex ${[...m].map((v) => v.toString(16).padStart(2, "0")).join(" ")}`;
function run(name, script) {                             // the messages the FM-1 sent
  writeFileSync(`${name}.syx`, "");
  writeFileSync(`${name}.txt`, `${[...script.slice(0, 1), "power", "wait 6000", "expect booted 1", `sysex_log ${name}.syx`, ...script.slice(1)].join("\n")}\n`);
  const r = spawnSync(host, [`${name}.txt`, "."], { encoding: "utf8" });
  if (r.status) { failed++; console.log(`FAIL ${name}:`, r.stdout.split("\n").filter((l) => /FAIL/.test(l)).slice(0, 12).join("\n"), r.stderr.slice(-800)); }
  return P.messagesIn(new Uint8Array(readFileSync(`${name}.syx`)));
}
const go = (n) => [`midi c0 ${(n % 100).toString(16)}`, "wait 700", `expect program ${n}`];
const select = (n) => [hex(P.bank(Math.floor(n / 100))), "wait 40", ...go(n)];
const set = (...pairs) => pairs.map(([n, v]) => hex(P.setExtra(n, v)));

/* ---------------------------------------------------------------- an FM-1 as the firmware before the extras left it --- */
const COPIES = [0xb0000, 0xb9000], RAM_DATA = 0x100, RAM = 0x8000, RECORD = 80, EXTRAS_AT = [0xc2000, 0xca000], SETTINGS = 0xfc000;
function before() {
  const image = readFileSync(flash);
  image.fill(0xff, ...EXTRAS_AT);
  const settings = Buffer.alloc(8 + 28);                 // its settings_t: "MTX2", the octave, Link, two bytes never used
  settings.writeUInt32LE(0x3258544d, 0);
  settings.writeInt8(1, 4);
  Buffer.from([2, 3, 4, 95, 1, 70]).copy(settings, 8);   // arp_cfg_t: mode, range, div, gate, latch, bpm
  settings.writeUInt8(133, 13);
  settings.writeUInt8(0, 12);
  Buffer.from([8, 3, 1, 40, 16, 3, 2, 48, 12, 5, 0, 55, 16, 0, 0, 60, 2, 60, 5, 1, 2, 3]).copy(settings, 14);
  image.fill(0xff, SETTINGS, SETTINGS + 0x2000);
  const head = Buffer.alloc(32, 0xff);                   // device/storage.c's record
  head.writeUInt32LE(0x30583058, 0);
  head.writeUInt32LE(0, 4);
  head.writeUInt32LE(7, 8);
  head.writeUInt32LE(settings.length, 12);
  head.writeUInt32LE(crc32(settings), 16);
  head.writeUInt32LE(crc32(head.subarray(0, 28)), 28);
  head.copy(image, SETTINGS);
  settings.copy(image, SETTINGS + 256);
  for (const at of COPIES) {                             // the player's own patches: bank 1's, the other way around
    if (image.readUInt32LE(at) !== 0x3252584d) continue;
    const ram = image.subarray(at + RAM_DATA, at + RAM_DATA + RAM), bank = Buffer.from(ram.subarray(0x4000, 0x4000 + 100 * RECORD));
    for (let n = 0; n < 100; n++) bank.copy(ram, 0x4000 + n * RECORD, (99 - n) * RECORD, (100 - n) * RECORD);
    image.writeUInt32LE(crc32(ram), at + 8);
    image.writeUInt32LE(crc32(image.subarray(at, at + 12)), at + 12);
  }
  writeFileSync("extras-before.bin", image);
}
const everyPatch = [0, 1].flatMap((b) => [hex(P.bank(b)), "wait 300",
  ...Array.from({ length: 100 }, (_, n) => [hex(P.ask.patch(n)), "wait 250"]).flat()]);
const sounds = (got) => got.map(P.patchIn).filter(Boolean).map((p) => p.patch.slice(P.FIRST).join());

// the presets that come with extras (presets/presets.tsv): {n, arp, chord, tempo}
const LISTED = readFileSync(new URL("../presets/presets.tsv", import.meta.url), "utf8").split("\n").filter((l) => /^\d/.test(l))
  .map((l) => l.split("\t")).filter((f) => f[3])
  .map(([n, , , e]) => ({ n: Number(n), arp: Number(/\barp\b/.test(e)), chord: Number(/\bchord\b/.test(e)), tempo: Number(/\b2=(\d+)/.exec(e)?.[1] ?? 120) }));

if (host) {
  before();
  const was = sounds(run("extras-was", [`flash_load ${flash}`, ...everyPatch]));
  const updated = run("extras-updated", ["flash_load extras-before.bin", "expect kept 1", "expect octave 1", "expect bpm 133", hex(P.ask.extras()),
    ...Array.from({ length: 200 }, (_, n) => hex(P.ask.preset(n))), ...everyPatch]), now = sounds(updated);
  check("the patches of before", [now.length, now.slice(0, 100).join("|") === was.slice(0, 100).join("|"),
    now.slice(100).reverse().join("|") === was.slice(100).join("|")], [200, true, true]);
  // (bank 1 is turned around there: its presets are no longer ours, and only bank 0's have the extras they came with)
  check("the extras they came with", updated.map(P.presetIn).filter((p) => p?.extras).map((p) => p.n), LISTED.filter(({ n }) => n < 100).map(({ n }) => n));
  const kept = updated.map(P.extrasIn).find(Boolean);
  check("the settings of before", [kept[X.tempo], kept[X.range], kept[X.track + 3], kept[X.seqGate], kept[X.voicing], kept[X.octave], kept[X.kept],
    kept[X.ignore]], [133, 3, 40, 60, 3, 3, 1, 0]);

  /* -------------------------------------------------------------- SAVE, the recall and a power cut --- */
  const saved = run("extras-panel", [`flash_load ${flash}`, "expect program 101", "expect preset 0", "expect bpm 120",
    // SAVE first shows where, the preset in use; PRESET, ALGO and SEL change it, HOME leaves, and so does time
    "tap SAVE", "wait 50", "shot save-where.png", "expect save_to 101",
    "turn PRESET 4", "wait 50", "expect save_to 105", "shot save-to.png", "turn ALGO 1", "wait 50", "expect save_to 115", "tap SEL", "wait 50",
    "expect save_to 15", "tap HOME", "wait 100", "expect save_to -1", "expect program 101", "tap SAVE", "wait 11000", "expect save_to -1",
    // an arpeggio set up on 101, saved in 005 on its page: the last turn of a knob goes with it
    "tap ARP", "wait 50", ...set([X.tempo, 171], [X.mode, 3], [X.latch, 1]), "spin K1 -30", "tap SAVE", "turn PRESET 4", "tap SEL", "wait 50",
    "shot save-to-page.png", "tap SAVE", "wait 2500", "expect program 5", "expect preset 2", "expect arp 1", "expect bpm 171", hex(P.ask.edit()), "wait 300",
    // left, the player's own are there again: what was set up for the preset stays in it
    ...go(6), "expect preset 0", "expect arp 0", "expect bpm 120",
    // chords and a sequence in 157, through the editor; PLAY stays the player's
    ...set([X.chord, 1], [X.key, 9], [X.tempo, 180], [X.track + 1, 11]), "tap PLAY", "wait 100", "expect seq 1",
    hex(P.save(157)), "wait 2500", "expect program 157", "expect preset 2", "expect chord 1", "expect seq 1",
    ...select(5), "expect arp 1", "expect chord 0", "expect bpm 171", "expect seq 1", "tap PLAY", "wait 100", "expect seq 0",
    ...select(157), "expect seq 0", "expect chord 1", "expect arp 0", "expect bpm 180",
    // changed and not saved: the screen knows, and choosing it again brings the preset back
    ...set([X.tempo, 185]), "expect preset 1", ...go(157), "expect bpm 180", "expect preset 2",
    // a bank select alone lands on that bank's 057, which has none; with a program change behind it, 057's are never taken
    hex(P.bank(0)), "wait 1000", "expect program 57", "expect chord 0", "expect bpm 120", ...select(157),
    hex(P.bank(0)), "wait 40", "midi c0 5", ...Array.from({ length: 40 }, () => ["wait 20", "expect bpm >150"]).flat(), "expect arp 1", "expect bpm 171",
    "wait 25000", "expect unkept 0", "flash_dump extras-saved.bin", hex(P.ask.preset(5)), hex(P.ask.preset(157)), hex(P.ask.preset(6)),
    "power", "wait 6000", "expect program 5", "expect arp 1", "expect bpm 171", "expect preset 2", hex(P.ask.edit()), "wait 300", ...select(157), "expect chord 1",
    "expect arp 0", "expect seq 0", "expect bpm 180", ...select(301), "expect chord 0", "expect arp 0", "expect bpm 120"]);
  const [atSave, atPower] = saved.map(P.patchIn).filter(Boolean).slice(-2);
  check("the sound after a power cut", P.sameSound(atSave.patch, atPower.patch), true);
  const [five, other157, six] = saved.map(P.presetIn).filter(Boolean).map((p) => p.extras);
  check("005's extras", [five.on, five.values], [1, DEFAULTS.map((v, i) => ({ [X.mode]: 3, [X.tempo]: 171, [X.latch]: 1 }[i] ?? v))]);
  check("157's extras", [other157.on, other157.values[X.key], other157.values[X.track + 1], other157.values[X.tempo]], [4, 9, 11, 180]);
  check("006 has none", six, null);
  check("the editor told when it is saved", saved.map(P.savedIn).filter(Boolean), [{ n: 157, ok: true }]);

  /* -------------------------------------------------------------- the instrument's own settings, the option, other editors --- */
  const kept2 = run("extras-options", ["flash_load extras-saved.bin", "expect program 5", "expect arp 1",
    // GLOBAL keeps the player's own, not the preset's in use
    "tap GLO", "wait 50", "tap SAVE", "wait 100", "expect save_to -1", "expect bpm 171",
    "turn SELECT 2", "turn ALGO -1", "wait 100", "shot global-presets.png", "expect arp 0", "expect bpm 120", ...select(157), "expect chord 0", "expect bpm 120",
    // ignored, a preset saved again keeps the extras it had
    "tap HOME", "spin K1 -20", "wait 400", "tap SAVE", "wait 50", "tap SAVE", "wait 2500", "expect program 157", "expect chord 0", hex(P.ask.preset(157)),
    "tap GLO", "wait 50", "tap SAVE", "wait 3000", "power", "wait 6000", "expect arp 0", "expect chord 0", "expect bpm 120",
    ...set([X.ignore, 0]), "wait 100", "expect program 157", "expect chord 1", "expect bpm 180", ...select(5), "expect arp 1",
    // a sound another editor writes over 005: the extras were the old one's
    hex(P.toStore(5, sound(9))), "wait 500", "expect preset 0", ...go(6), ...go(5), "expect arp 0", "expect bpm 120", hex(P.ask.preset(5)),
    // a file's messages given to the FM-1 raw, by a program that sends what it finds: the sounds, and nothing else
    ...C.calpreset([{ n: 7, patch: sound(50), extras: some(3) }]).flatMap((m) => [hex(m), "wait 300"]), hex(P.ask.preset(7)), hex(P.ask.patch(7)), "wait 300"]);
  const options = kept2.map(P.presetIn).filter(Boolean);
  check("157's extras after a SAVE with them ignored", P.sameExtras(options[0].extras, other157), true);
  check("the old sound's extras, and a raw file's", [options[1].extras, options[2].extras], [null, null]);
  check("a raw file's sound", P.sameSound(kept2.map(P.patchIn).filter(Boolean).at(-1).patch, sound(50)), true);

  /* -------------------------------------------------------------- a bank through a .calpreset, as the page does it --- */
  const bankOut = Array.from({ length: 100 }, (_, n) => ({ n, patch: sound(n), extras: n % 5 === 4 ? null : some(n) }));
  const put = (presets, b) => [hex(P.bank(b)), "wait 300", ...presets.flatMap(({ n, patch, extras }) =>
    [hex(P.toStore(n, patch)), "wait 120", hex(P.ask.patch(n)), "wait 250", hex(P.toPreset(b * 100 + n, extras))])];
  const ask = (b) => [hex(P.bank(b)), "wait 300", ...Array.from({ length: 100 }, (_, n) => [hex(P.ask.patch(n)), "wait 250", hex(P.ask.preset(b * 100 + n))]).flat()];
  const bankIn = (got) => {
    const patches = got.map(P.patchIn).filter(Boolean).slice(-100), extras = got.map(P.presetIn).filter(Boolean).slice(-100);
    return patches.map((p, i) => ({ ...p, extras: extras[i].extras }));
  };
  const made = bankIn(run("extras-bank", [`flash_load ${flash}`, ...put(bankOut, 0), ...ask(0)]));
  writeFileSync("bank0.calpreset", join(C.calpreset(made)));
  const read = C.read(new Uint8Array(readFileSync("bank0.calpreset")));
  const back = bankIn(run("extras-loaded", ["flash_load extras-saved.bin", ...put(read.presets, 1), ...ask(1), "wait 15000", "expect unkept 0",
    "power", "wait 6000", ...ask(1), ...select(197), "expect arp 1", "expect chord 0", "expect bpm 234"]));
  check("the bank loaded", [back.length, back.filter((p, i) => P.sameSound(p.patch, bankOut[i].patch) && P.sameExtras(p.extras, bankOut[i].extras)).length],
    [100, 100]);
}
if (failed) { console.log(`${failed} failed`); process.exit(1); }
console.log(`extras.mjs: all passed${host ? ", on the OS too" : ""}`);
