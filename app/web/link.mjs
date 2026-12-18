// Copyright (c) 2026 Conte Audio Lab
// The Web MIDI ports of the FM-1, and requests that wait for their answer.

// the FM-1's port names (fm1-base's tools/fm1ports.py): felucca-bsp calls its USB-MIDI port "Felucca"
const PORT = /Felucca|FM-?1|Matrix ?6000/i;
const waiters = [];
let access = null, input = null, output = null;

export const connected = () => output !== null;

export function send(...messages) {
  if (!output) throw new Error("The FM-1 is not connected");
  for (const m of messages) output.send(m);
}

// sends, then resolves with the first incoming message `match` returns something for, or null after ms
export function request(message, match, ms = 1500) {
  return new Promise((resolve, reject) => {
    const w = { match, done: (v) => { clearTimeout(timer); waiters.splice(waiters.indexOf(w), 1); resolve(v); } };
    const timer = setTimeout(() => w.done(null), ms);
    waiters.push(w);
    try { send(message); } catch (e) { w.done(null); reject(e); }
  });
}

function incoming(e) {
  for (const w of [...waiters]) {
    const v = w.match(e.data);
    if (v !== null && v !== undefined) w.done(v);
  }
}

function attach(i, o) {
  if (input) input.onmidimessage = null;
  input = i;
  output = o;
  if (input) input.onmidimessage = incoming;
}

// whether the page may use MIDI without asking
export async function allowed() {
  try { return (await navigator.permissions.query({ name: "midi", sysex: true })).state === "granted"; } catch { return false; }
}

// the port that answers `message`: its answer, or null; plugged(yes) is told of ports that come and go
export async function find(message, match, plugged) {
  if (!navigator.requestMIDIAccess) throw new Error("NO WEB MIDI: USE CHROME");
  if (!access) {
    try { access = await navigator.requestMIDIAccess({ sysex: true }); } catch { throw new Error("MIDI NOT ALLOWED"); }
    access.onstatechange = (e) => {
      if (!PORT.test(e.port.name)) return;
      if (e.port.state === "disconnected" && (e.port.id === output?.id || e.port.id === input?.id)) { attach(null, null); plugged(false); }
      else if (e.port.state === "connected" && !output) plugged(true);
    };
  }
  const inputs = [...access.inputs.values()];
  for (const o of [...access.outputs.values()].filter((p) => p.state === "connected" && PORT.test(p.name))) {
    const i = inputs.find((p) => p.name === o.name) ?? inputs.find((p) => PORT.test(p.name));
    if (!i) continue;
    attach(i, o);
    const answer = await request(message, match);
    if (answer) return answer;
  }
  attach(null, null);
  return null;
}

export const lost = () => attach(null, null);
