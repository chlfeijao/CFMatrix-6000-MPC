// Copyright (c) 2026 Conte Audio Lab
// web/rom.mjs: what a file is, and the loader's frames; with the simulator (node tests/rom.mjs HOST
// MATRIX_DATA, run where its files may go), also the player's way from a release: our own OS at once, the player's
// loaded in its place, then the patch ROM, a patch kept through all of it, a load cut short, a ROM removed (ours plays
// again), and a power cut.
import { spawnSync } from "node:child_process";
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import * as P from "../web/protocol.mjs";
import * as R from "../web/rom.mjs";
import { START } from "../web/params.mjs";

let failed = 0;
function check(what, got, want) {
  const g = JSON.stringify(got), w = JSON.stringify(want);
  if (g !== w) { failed++; console.log(`FAIL ${what}: ${g?.slice(0, 300)}, want ${w?.slice(0, 300)}`); }
}
const answer = (code, arg) => Uint8Array.from([0xf0, 0x7d, 0x44, 0x4d, 6, code, arg & 127, (arg >> 7) & 127, (arg >> 14) & 127, 0, 0xf7]);
check("zlib's CRC-32", R.crc32(new TextEncoder().encode("123456789")), 0xcbf43926);
check("7 bytes in 8", R.pack(Uint8Array.from([0x80, 1, 0xff, 4, 5, 6, 7, 0x88])), [5, 0, 1, 0x7f, 4, 5, 6, 7, 1, 8]);
const blank = [R.SIZE[0], R.SIZE[1], 100].map((n) => new Uint8Array(n));
check("files for the OS", blank.map((b) => R.identify(b, R.SLOT.os).ok), [false, false, false]);
check("files for the patches", blank.map((b) => { const f = R.identify(b, R.SLOT.patches); return [f.ok, f.ask ?? false]; }),
  [[false, false], [true, true], [false, false]]);
check("the status", R.statusIn(R.answerIn(answer(0, 9))), [{ own: true, builtin: false }, { own: false, builtin: true }]);
check("another message", R.answerIn(P.ask.state()), null);

// an FM-1 that takes the frames, loses the second answer, then one that refuses the end
async function loadWith(reply) {
  let sent = 0;
  const said = [];
  await R.load(async (f) => { said.push(f[5]); return reply(f, sent++); }, 1, blank[1]).catch((e) => said.push(e.message));
  return said;
}
const next = (f) => (f[5] === 2 ? (f[6] | (f[7] << 7) | (f[8] << 14)) + 256 : 0);
const lost = await loadWith((f, i) => (i === 1 ? null : i === 2 ? R.answerIn(answer(2, 256)) : R.answerIn(answer(0, next(f)))));
check("an answer lost: the piece again, then on", [lost.length, lost.slice(0, 4), lost.at(-1)], [259, [1, 2, 2, 2], 3]);
check("a piece lost", (await loadWith((f, i) => R.answerIn(answer(i === 3 ? 2 : 0, 256)))).length, 5);
check("a wrong version", (await loadWith((f) => R.answerIn(answer(f[5] === 3 ? 5 : 0, 0)))).at(-1), "The FM-1 does not run this version");
check("no answer", (await loadWith(() => null)).slice(-2), [1, "The FM-1 stopped answering"]);

const [, , host, material] = process.argv;
if (host) {
  const raw = (f) => new Uint8Array(readFileSync(join(material, "roms/raw", f)));
  const os = raw("M1000-CAT27256P-17_v111.BIN"), patches = raw("M1000-IC_C2DB.BIN");
  check("the ROMs", [R.identify(os, 0), R.identify(patches, 1)].map((f) => [f.ok, f.ask ?? false]), [[true, false], [true, false]]);
  for (const f of ["M1000-CAT27256P-17_v103.BIN", "M1000-CAT27256P-17_v113.BIN", "M1000-CAT27256P-17_v116.BIN", "Matrix-1000 v1.21.bin", "m6r_211.bin"])
    check(`${f} for the OS`, [R.identify(raw(f), 0).ok, /Not the 1.11|bytes/.test(R.identify(raw(f), 0).text)], [false, false]);

  const hex = (m) => `${m[0] === 0xf0 ? "sysex" : "midi"} ${[...m].map((v) => v.toString(16).padStart(2, "0")).join(" ")}`;
  const run = (name, script) => {
    writeFileSync(`${name}.txt`, `sysex_log ${name}.syx\n${script.flat(Infinity).join("\n")}\n`);
    const r = spawnSync(host, [`${name}.txt`, "."], { encoding: "utf8" });
    if (r.status) { failed++; console.log(`FAIL ${name}:`, r.stdout.slice(-1500), r.stderr.slice(-1500)); }
    return P.messagesIn(new Uint8Array(readFileSync(`${name}.syx`)));
  };
  const load = (slot, image) => [...R.frames(slot, image)].map((f) => hex(f.frame));
  const choose = (n) => P.select(n, false).map((m) => [hex(m), `wait ${P.SETTLE}`]);
  const sound = [choose(205), "wait 700", hex(P.ask.sound()), "wait 50"];
  const mine = [...START];
  mine[26] = 99;
  const kept = [hex(P.ask.patch(8)), "wait 300"];
  const all = run("rom", [
    "wait 2500", "expect booted 1", hex(P.ask.state()), hex(R.statusFrame()), sound, hex(P.bank(0)), "wait 100",
    load(0, os).slice(0, 60), "wait 100", "expect boot 4", "shot rom-loading.png", "wait 6000", "expect booted 1",   // the cable out
    load(0, os), "wait 2500", "expect booted 1", hex(R.statusFrame()),
    hex(P.bank(0)), "wait 50", hex(P.toStore(8, mine)), "wait 400",
    load(1, patches), "wait 1500", "expect booted 1", hex(P.bank(0)), "wait 100", kept, hex(R.statusFrame()), sound,
    load(1, patches).slice(0, 9), "wait 7000", "expect booted 1", hex(R.statusFrame()),          // the patch ROM's load cut
    load(1, patches), "wait 30000",                                                              // (the RAM kept meanwhile)
    "power", "wait 3000", "expect booted 1", "expect kept 1", hex(P.bank(0)), "wait 100", kept, sound,
    hex(R.removeFrame(0)), "wait 1000", "expect booted 1", hex(P.bank(0)), "wait 100", kept, sound, hex(R.statusFrame()),
    "power", "wait 3000", "expect booted 1", hex(P.bank(0)), "wait 100", kept]);
  const status = all.map(R.answerIn).filter(Boolean), stored = all.map(P.patchIn).filter(Boolean), sounds = all.map(P.soundIn).filter(Boolean);
  const state = P.stateIn(all[0]);
  check("no ROM: our own OS plays", [state?.boot, state?.program, state?.version.length > 0], [P.BOOT.running, 0, true]);
  check("no frame refused", status.filter((a) => a.code).length, 0);
  const slots = status.filter((a, i) => a.arg < 16 && status[i - 1] && a.arg !== 0);
  check("the slots in use", slots.map((a) => a.arg), [13, 15, 13, 14]);
  check("a patch of the player's through the loads and the power cut", stored.map((p) => [p.n, P.sameSound(p.patch, mine)]), [[8, true], [8, true], [8, true], [8, true]]);
  // 205: our own preset at first, then the player's patch ROM's, read by 1.11 and by our OS alike
  check("the patch ROM's 205", [sounds.length, sounds[1].join() === sounds[2].join(), sounds[2].join() === sounds[3].join(),
    sounds[0].join() === sounds[1].join()], [4, true, true, false]);
}
if (failed) { console.log(`${failed} failed`); process.exit(1); }
console.log(`rom.mjs: all passed${host ? ", from our own OS to the player's and back in the simulator too" : ""}`);
