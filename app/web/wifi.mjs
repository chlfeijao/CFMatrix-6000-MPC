// Copyright (c) 2026 Conte Audio Lab
// The FM-1's Wi-Fi over USB (fm1-base's device/main_fm1.c wifi_frame, the frames tools/fm1_remote.py's `wifi` sends):
// F0 7D 4C 57 op ... F7, text as nibbles (each byte high then low); the answer a line a frame,
// F0 7D 4C 57 10 <text> F7, then F0 7D 4C 57 11 F7.

export const OP = { on: 1, off: 2, scan: 3, status: 4, saved: 5, forget: 6, join: 7, found: 8 };
const HEAD = [0xf0, 0x7d, 0x4c, 0x57];

const nibbles = (text) => [...new TextEncoder().encode(text)].flatMap((b) => [b >> 4, b & 15]);

export function frame(op, data = []) {
  return Uint8Array.from([...HEAD, op, ...data, 0xf7]);
}

// joins SSID with PASSWORD; no password (null): a kept one's, or an open network
export function joinFrame(ssid, password) {
  return frame(OP.join, [...nibbles(ssid), ...(password === null ? [] : [0, 0, ...nibbles(password)])]);
}

export const forgetFrame = (i) => frame(OP.forget, [i & 0x7f]);

// an incoming message: {line} for a line of text, {end: true} at the answer's end, null for anything else
export function answerIn(b) {
  if (b.length < 6 || b[0] !== 0xf0 || b[b.length - 1] !== 0xf7 || HEAD.some((v, i) => b[i] !== v)) return null;
  if (b[4] === 0x11) return { end: true };
  if (b[4] === 0x10) return { line: String.fromCharCode(...b.slice(5, -1)) };
  return null;
}

const STATES = new Set(["off", "starting", "on", "joining", "address", "connected", "failed"]);

// the status line: "<state> <ssid> <a.b.c.d> <rssi> rx <n>/s <r> <why>" (the ssid "-" when none; it may hold spaces)
export function statusIn(line) {
  const m = /^(\S+) (.+) (\d+\.\d+\.\d+\.\d+) (-?\d+) rx \d+\/s -?\d+ ?(.*)$/.exec(line);
  if (!m || !STATES.has(m[1])) return null;
  return { state: m[1], ssid: m[2] === "-" ? "" : m[2], ip: m[3], rssi: Number(m[4]), why: m[5] };
}

// a scan's line: "<rssi> <secured 0|1> ch<channel> <ssid>"
export function foundIn(line) {
  const m = /^(-?\d+) ([01]) ch(\d+) (.+)$/.exec(line);
  return m ? { rssi: Number(m[1]), secured: m[2] === "1", channel: Number(m[3]), ssid: m[4] } : null;
}

// what the state says to a player
export function describe(s) {
  if (!s) return "No answer: is the firmware running?";
  switch (s.state) {
    case "off": return "Wi-Fi off (Ableton Link turns it on)";
    case "starting": return "Wi-Fi starting…";
    case "on": return "Wi-Fi on, not joined";
    case "joining": return `Joining ${s.ssid}…`;
    case "address": return `Joined ${s.ssid}, asking for an address…`;
    case "connected": return `Connected to ${s.ssid} · ${s.ip} · ${s.rssi} dBm`;
    case "failed": return `Not joined${s.ssid ? ` to ${s.ssid}` : ""}${s.why ? `: ${s.why}` : ""}`;
    default: return s.state;
  }
}
