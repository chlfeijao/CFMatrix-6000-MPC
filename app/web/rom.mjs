// Copyright (c) 2026 Conte Audio Lab
// The player's ROMs: what a file is, and the loader's frames (ui/romload.h). Pure: no MIDI port, no page.
export const SLOT = { os: 0, patches: 1 };
export const SIZE = [0x8000, 0x10000];
const CHUNK = 256, HEAD = [0x7d, 0x44, 0x4d, 6];
const CODES = ["", "The FM-1 did not understand the page", "A piece was lost on the way", "The FM-1 could not write its memory",
  "The ROM did not arrive whole", "The FM-1 does not run this version", "The load was interrupted"];
const OUT_OF_ORDER = 2;

const CRC_TABLE = Uint32Array.from({ length: 256 }, (_, n) => {
  for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1;
  return n >>> 0;
});
export function crc32(bytes) {
  let c = ~0;
  for (const b of bytes) c = CRC_TABLE[(c ^ b) & 0xff] ^ (c >>> 8);
  return ~c >>> 0;
}

/* ---------------------------------------------------------------- what a file is --- */
const RUNS = 0x0b56bf5c;                                 // 1.11, ui/romload.c OS_KNOWN
const OTHERS = { 0x1d263c62: "1.03", 0xe8cc9770: "1.13", 0xd3b33511: "1.14", 0xb94371dd: "1.16", 0x82399b85: "1.20", 0xbe088f43: "1.21" };
const SIX = [0x77d76aec, 0x7134123c, 0x728d045d];         // the Matrix-6's and 6R's
const FACTORY_PATCHES = 0x63cafe10;
export const PATCH_OK = { factory: "The factory patches, banks 2 to 9" };

// for a slot: {ok, text}; a patch ROM that is not the factory's can be loaded, if the player says so: {ok, ask, text}
export function identify(bytes, slot) {
  const crc = crc32(bytes), os = bytes.length === SIZE[SLOT.os], patches = bytes.length === SIZE[SLOT.patches];
  if (slot === SLOT.os) {
    if (crc === RUNS) return { ok: true, text: "Operating system 1.11" };
    if (crc in OTHERS) return { ok: false, text: `This is version ${OTHERS[crc]}: the FM-1 runs 1.11` };
    if (SIX.includes(crc)) return { ok: false, text: "This is a Matrix-6's ROM: the FM-1 runs the Matrix-1000's 1.11" };
    if (patches) return { ok: false, text: "This has the size of the patch ROM (64 KB): load it below" };
    return { ok: false, text: os ? "Not the 1.11 ROM, or a bad copy of it" : `Not an OS ROM: it has ${bytes.length} bytes, not 32768` };
  }
  if (crc === FACTORY_PATCHES) return { ok: true, text: PATCH_OK.factory };
  if (patches) return { ok: true, ask: true, text: "Not the factory's patch ROM" };
  return { ok: false, text: `Not a patch ROM: it has ${bytes.length} bytes, not 65536` };
}

/* ---------------------------------------------------------------- the frames --- */
const num7 = (v, n) => Array.from({ length: n }, (_, i) => Math.floor(v / 2 ** (7 * i)) & 0x7f);
const frame = (...body) => Uint8Array.from([0xf0, ...HEAD, ...body, 0xf7]);

// 7 bytes in 8: the first holds their top bits (bit i: byte i's), then their low 7 bits
export function pack(bytes) {
  const out = [];
  for (let i = 0; i < bytes.length; i += 7) {
    const group = [...bytes.subarray(i, i + 7)];
    out.push(group.reduce((top, b, k) => top | ((b >> 7) << k), 0), ...group.map((b) => b & 0x7f));
  }
  return out;
}

export const statusFrame = () => frame(4);
export const removeFrame = (slot) => frame(5, slot);
// a load, in order: each {frame, next} sent after the last one's answer, which wants offset `next`
export function* frames(slot, image) {
  yield { frame: frame(1, slot), next: 0 };
  for (let off = 0; off < image.length; off += CHUNK) {
    const part = image.subarray(off, off + CHUNK);
    yield { frame: frame(2, ...num7(off, 4), ...num7(part.length, 2), ...pack(part)), next: off + part.length };
  }
  yield { frame: frame(3, ...num7(crc32(image), 5)), next: image.length };
}

// the FM-1's answer: {code, arg}, or null for another message
export function answerIn(b) {
  if (b.length !== 11 || b[0] !== 0xf0 || HEAD.some((v, i) => b[1 + i] !== v)) return null;
  return { code: b[5], arg: b[6] | (b[7] << 7) | (b[8] << 14) | (b[9] << 21) };
}
// the status as [{own, builtin}, ...], a slot each
export const statusIn = ({ arg }) => SIZE.map((_, s) => ({ own: (arg >> s & 1) > 0, builtin: (arg >> (SIZE.length + s) & 1) > 0 }));

// request(bytes) -> an answer or null; a frame with no answer goes once more (it may have been taken: then the FM-1
// says it wants the next offset already)
export async function load(request, slot, image, progress = () => {}) {
  for (const { frame: f, next } of frames(slot, image)) {
    const a = (await request(f)) ?? (await request(f));
    if (!a) throw new Error("The FM-1 stopped answering");
    if (a.code && !(a.code === OUT_OF_ORDER && a.arg === next)) throw new Error(CODES[a.code] ?? `Error ${a.code}`);
    progress(next / image.length);
  }
}
