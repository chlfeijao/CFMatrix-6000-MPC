// Copyright (c) 2026 Conte Audio Lab
// web/protocol.mjs: the frames and answers; with a simulator (node tests/protocol.mjs MATRIX6000_HOST FLASH.bin, run where
// its files may go), also every parameter set by the page's own frames and read back from the OS, the sum the page
// follows, a patch stored, selected and loaded, the master, and Link.
import { spawnSync } from "node:child_process";
import { readFileSync, writeFileSync } from "node:fs";
import { INDEX, PARAMS, START } from "../web/params.mjs";
import * as P from "../web/protocol.mjs";

let failed = 0;
function check(what, got, want) {
  const g = JSON.stringify(got), w = JSON.stringify(want);
  if (g !== w) { failed++; console.log(`FAIL ${what}: ${g?.slice(0, 300)}, want ${w?.slice(0, 300)}`); }
}
const bytes = (u8) => [...u8];
const reply = (...b) => Uint8Array.from([0xf0, 0x7d, 0x44, 0x4d, ...b, 0xf7]);
const chars = (s) => [...s].map((c) => c.charCodeAt(0));

const negative = [...START];
negative[INDEX["DCO2 DETUNE"]] = -31;
check("a patch there and back", P.patchIn(P.toStore(57, negative)), { n: 57, patch: negative });
check("a patch's length", P.toEdit(START).length, 275);
const broken = P.toStore(1, START);
broken[40] ^= 1;
check("a broken patch", P.patchIn(broken), null);
check("a signed edit", bytes(P.edit(negative, INDEX["DCO2 DETUNE"])), [0xf0, 0x10, 6, 6, 12, 0x61, 0xf7]);
check("the name's bytes", P.edit(START, 0), null);
check("every parameter has a number, the matrix and the name apart",
  PARAMS.slice(P.FIRST).filter(([n]) => !/^MOD\d/.test(n) && !(n in P.PARAM_OF)).length, 0);
check("select, unlocked", P.select(312, false).map(bytes), [[0xf0, 0x10, 6, 0x0a, 3, 0xf7], [0xc0, 12], [0xf0, 0x10, 6, 0x0c, 0xf7]]);
check("select, locked", P.select(312, true).length, 2);
check("the state", P.stateIn(reply(2, 1, 73, 1, 2, 3, 41, 0, 2, 99, 5, ...chars("0.1 DEV"))),
  { program: 201, locked: true, sum: 259, page: 0, octave: 0, volume: 99, banks: 5, arp: true, seq: false, chords: false, link: true, boot: 2, version: "0.1 DEV" });
check("no patch shown", P.stateIn(reply(2, 127, 127, 0, 0, 0, 0, 0, 2, 0, 5, ...chars("1"))).program, null);
check("names", P.namesIn(reply(3, 1, 73, ...chars("SYNTH\nBASS"))), { n: 201, bank: "SYNTH", name: "BASS" });
check("an extra set", bytes(P.setExtra(P.EXTRA.tempo, 240)), [0xf0, 0x7d, 0x44, 0x4d, 7, 2, 1, 112, 0xf7]);
check("the extras", P.extrasIn(reply(7, ...Array.from({ length: 36 }, (_, i) => [i >> 5, i]).flat())).slice(30), [30, 31, 160, 161, 162, 163]);
check("a track's steps", [P.hits(8, 3, 0), P.hits(8, 3, 1), P.hits(4, 0, 0), P.hits(4, 4, 3)].map((h) => h.map(Number).join("")),
  ["10010010", "01001001", "0000", "1111"]);
const file = Uint8Array.from([1, ...P.toStore(1, START), 9, ...P.toStore(2, negative), 0xf0, 3]);
check("a file's patches", P.messagesIn(file).map((m) => P.patchIn(m)?.n), [1, 2]);
const deep = [...START], shallow = [...START];
deep[INDEX["ENV2 DELAY"]] = 40;
shallow[INDEX["ENV2 DELAY"]] = 8;
check("a stored delay", [P.sameSound(deep, shallow), P.sameSound(START, shallow), P.sameSound(START, negative)], [true, false, false]);

const [, , host, flash] = process.argv;
if (host) {
  const script = [`flash_load ${flash}`, "power", "wait 6000", "expect booted 1", "sysex_log page.syx"];
  const send = (...messages) => messages.forEach((m) => script.push(
    `${m[0] === 0xf0 ? "sysex" : "midi"} ${bytes(m).map((v) => v.toString(16).padStart(2, "0")).join(" ")}`));
  const wait = (ms) => script.push(`wait ${ms}`);
  const choose = (n, locked) => P.select(n, locked).forEach((m) => { send(m); wait(P.SETTLE); });
  // every value at random within its range, twice: no value can be right by having been there
  let seed = 6000;
  const random = (lo, hi) => { seed = (seed * 1103515245 + 12345) % 2147483648; return lo + ((seed >> 8) % (hi - lo + 1)); };
  const sounds = [0, 1].map(() => PARAMS.map(([name, lo, hi]) => (/^NAME/.test(name) ? 0
    : random(/^MOD\d (SOURCE|DESTINATION)/.test(name) ? 1 : lo, hi))));
  choose(305, false);
  wait(700);
  for (const sound of sounds) {
    PARAMS.forEach(([name], i) => {
      if (i < P.FIRST || /^MOD\d (AMOUNT|DEST)/.test(name)) return;
      send(P.edit(sound, i));
      wait(P.pace(i));                                   // as the page does: with that, nothing waits at the end
    });
    send(P.ask.edit());
    wait(200);
    send(P.ask.state(), P.ask.sound());
  }
  send(P.save(157));                                     // as STORE does
  wait(1500);
  send(P.bank(1), P.ask.patch(57));
  wait(500);
  choose(204, false);
  wait(700);
  send(P.ask.state());
  choose(157, true);
  wait(700);
  send(P.ask.state(), P.ask.edit());
  wait(300);
  send(P.unlock());
  send(P.toEdit(sounds[0]));                             // as LOAD does, one patch
  wait(400);
  send(P.ask.edit());
  wait(300);
  send(P.bank(0), P.toStore(8, sounds[0]), P.ask.patch(8));   // and a bank's
  wait(600);
  send(P.ask.master());
  wait(600);
  send(P.volume(40));                                    // the page's volume, then MASTER, which takes it over
  wait(50);
  send(P.ask.state());
  script.push("master 4096");
  wait(50);
  send(P.ask.state());
  wait(50);
  const run = (name) => {
    writeFileSync(`${name}.txt`, `${script.join("\n")}\n`);
    const r = spawnSync(host, [`${name}.txt`, "."], { encoding: "utf8" });
    if (r.status) { console.log(r.stdout.slice(-2000), r.stderr.slice(-2000)); process.exit(1); }
    return P.messagesIn(new Uint8Array(readFileSync("page.syx")));
  };
  const master = run("page").map(P.masterIn).find(Boolean);
  check("a master dump", master?.length, 172);
  const changed = [...(master ?? [])];
  Object.assign(changed, { [P.MASTER.transpose]: 244, [P.MASTER.tune]: 5, [P.MASTER.speed]: 33, [P.MASTER.wave]: 3 });
  send(P.toMaster(changed), P.ask.master());
  wait(2500);
  send(P.ask.link(true));
  wait(50);
  send(P.ask.link(false));
  wait(50);
  const got = run("page"), patches = got.map(P.patchIn).filter(Boolean), states = got.map(P.stateIn).filter(Boolean);
  const apart = (a, b) => PARAMS.flatMap(([name], i) => (i >= P.FIRST && a?.patch[i] !== b[i] ? [`${name} ${a?.patch[i]}/${b[i]}`] : []));
  const direct = got.map(P.soundIn).filter(Boolean);
  check("patches answered", patches.length, 6);
  sounds.forEach((sound, i) => {
    check(`every parameter set, ${i + 1}`, apart(patches[i], sound), []);
    check(`the edit buffer read past the OS, ${i + 1}`, apart({ patch: direct[i] }, sound), []);
    check(`the sum, ${i + 1}`, states[i]?.sum, P.sumOf(sound));
  });
  check("STORE's answer", got.map(P.savedIn).filter(Boolean), [{ n: 157, ok: true }]);
  check("stored", [patches[2]?.n, P.sameSound(patches[2].patch, sounds[1])], [57, true]);
  check("selected", states.slice(2, 4).map((s) => [s.program, s.locked]), [[204, false], [157, true]]);
  check("the stored one played", [P.sameSound(patches[3].patch, sounds[1]), states[3].sum === P.sumOf(patches[3].patch)], [true, true]);
  check("the volume, the page's and MASTER's", states.slice(4, 6).map((s) => s.volume), [40, 127]);
  check("loaded", apart(patches[4], sounds[0]), []);
  check("loaded into a bank", [patches[5]?.n, P.sameSound(patches[5].patch, sounds[0])], [8, true]);
  check("the master written", got.map(P.masterIn).filter(Boolean)[1], changed);
  check("Link on and off", states.slice(6).map((s) => s.link), [true, false]);
}
if (host) {                                              // the extras: set here, turned on the FM-1, kept over a power cut
  const X = P.EXTRA, hex = (m) => `sysex ${bytes(m).map((v) => v.toString(16).padStart(2, "0")).join(" ")}`;
  const want = { [X.mode]: 3, [X.range]: 4, [X.tempo]: 171, [X.div]: 5, [X.gate]: 85, [X.latch]: 1, [X.track + 4]: 12, [X.track + 5]: 5,
    [X.track + 6]: 11, [X.track + 15]: 99, [X.seqDiv]: 1, [X.seqGate]: 35, [X.key]: 9, [X.scale]: 6, [X.type]: 4, [X.voicing]: 5, [X.octave]: 3 };
  const script = [`flash_load ${flash}`, "power", "wait 6000", "sysex_log extras.syx", hex(P.ask.extras()),
    ...Object.entries(want).map(([n, v]) => hex(P.setExtra(Number(n), v))), "expect bpm 171", "expect octave 1",
    hex(P.setExtra(X.tempo, 30)), hex(P.setExtra(X.key, 12)), hex(P.setExtra(X.octave, 9)),       // past their ranges
    hex(P.setExtra(X.arp, 1)), "wait 50", "expect arp 1", hex(P.setExtra(X.seq, 1)), "wait 50", "expect seq 1",
    hex(P.setExtra(X.chord, 1)), "wait 50", "expect chord 1", hex(P.setExtra(X.kept, 1)),
    hex(P.setExtra(X.arp, 0)), hex(P.setExtra(X.seq, 0)), hex(P.setExtra(X.chord, 0)), "wait 50", "expect arp 0", "expect seq 0", "expect chord 0",
    "press ARP", "wait 100", "turn SELECT 2", "wait 50", "turn ALGO 1", "wait 50", hex(P.ask.extras()),
    "power", "wait 6000", hex(P.ask.extras())];
  writeFileSync("extras.txt", `${script.join("\n")}\n`);
  const r = spawnSync(host, ["extras.txt", "."], { encoding: "utf8" });
  if (r.status) { failed++; console.log("FAIL the extras:", r.stdout.slice(-1500), r.stderr.slice(-500)); }
  const all = P.messagesIn(new Uint8Array(readFileSync("extras.syx"))).map(P.extrasIn).filter(Boolean), wanted = Object.keys(want);
  const kept = all.findIndex((e) => e[X.arp] && e[X.seq] && e[X.chord]);
  check("the extras set", wanted.map((n) => all[kept]?.[n]), wanted.map((n) => (Number(n) === X.octave ? 4 : want[n])));
  check("kept only when told", [all[0][X.kept], all[kept][X.kept], all[kept + 1][X.kept]], [1, 0, 1]);
  check("turned on the FM-1", [all.at(-2)[X.arp], all.at(-2)[X.tempo], all.at(-2)[X.kept]], [1, 172, 0]);
  check("after a power cut", [X.arp, X.tempo, X.track + 5, X.voicing, X.octave, X.kept].map((n) => all.at(-1)[n]), [0, 171, 5, 5, 4, 1]);
}
if (failed) { console.log(`${failed} failed`); process.exit(1); }
console.log(`protocol.mjs: all passed${host ? ", the OS's answers too" : ""}`);
