// Copyright (c) 2026 Conte Audio Lab
// What opens over the panel: every parameter of a section, the master (with the Wi-Fi Ableton Link uses), the banks,
// the files to save and to load, the ROM and the help. `page` is app.mjs's.
import * as L from "./layout.mjs";
import * as P from "./protocol.mjs";
import { DESTINATIONS, LFO_WAVES, SECTIONS, SOURCES } from "./params.mjs";
import * as R from "./rom.mjs";
import * as W from "./wifi.mjs";

let sheet = null, open = "", redraw = [];
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const three = (n) => String(n).padStart(3, "0");
const signed = (v, lo) => (lo < 0 && v > 0 ? `+${v}` : String(v));

export const sheetOpen = () => open;
export const drawSheet = () => redraw.forEach((f) => f());
export function closeSheet() {
  sheet?.remove();
  sheet = null;
  open = "";
  redraw = [];
}

// h("button.act", {onclick}, "text", node...)
function h(what, props = {}, ...inside) {
  const [tag, ...classes] = what.split("."), n = document.createElement(tag);
  n.className = classes.join(" ");
  Object.entries(props).forEach(([k, v]) => (k in n ? (n[k] = v) : n.setAttribute(k, v)));
  n.append(...inside);
  return n;
}
const column = (title, ...inside) => h("section.group", {}, h("h3", {}, title), ...inside);

export function openSheet(which, page, given) {
  closeSheet();
  open = which;
  const [x, y, w, height] = L.SHEET, body = h("div.body");
  sheet = h(which === "EXTRAS" ? "div.sheet.tight" : "div.sheet", { tabIndex: -1, role: "dialog", "aria-label": which },
    h("header", {}, h("h2", {}, TITLE[which] ?? which), h("button.act", { onclick: () => { closeSheet(); page.redraw(); } }, "Close")), body);
  Object.assign(sheet.style, { left: `${x}px`, top: `${y}px`, width: `${w}px`, height: `${height}px` });
  page.layer.append(sheet);
  (SHEETS[which] ?? section)(body, page, which, given);
  sheet.focus({ preventScroll: true });
  drawSheet();
}

/* ---------------------------------------------------------------- a section's parameters --- */
// a setting: a list of words, or a slider with its number (or `text` of it)
function row(label, [lo, hi], get, put, list, text = (v) => signed(v, lo)) {
  if (list) {
    const s = h("select", { "aria-label": label, onchange: () => put(Number(s.value)) });
    for (let i = lo; i <= Math.max(hi, list.length - 1) && i < list.length; i++) s.add(new Option(list[i], i));
    redraw.push(() => {
      if (get() >= list.length && !s.querySelector(`[value="${get()}"]`)) s.add(new Option(String(get()), get()));
      if (document.activeElement !== s || s.value !== String(get())) s.value = get();
    });
    return h("label.row", {}, h("span", {}, label), s);
  }
  const r = h("input", { type: "range", min: lo, max: hi, "aria-label": label, oninput: () => put(Number(r.value)) }), out = h("output");
  redraw.push(() => { r.value = get(); out.textContent = text(get()); });
  return h("label.row", {}, h("span", {}, label), r, out);
}

function section(body, page, which) {
  for (const [title, rows] of SECTIONS[which])
    body.append(column(title, ...rows.map(([label, name, list]) =>
      row(label, page.range(name), () => page.value(name), (v) => page.set(name, v), list))));
}

function connections(body, page) {                       // the matrix's ten, as the instrument numbers them
  const m = page.matrix(), to = DESTINATIONS.map((d) => d.replace("|", " ").trim());
  const line = (i) => {
    const pick = (s, list) => {
      const n = row(`${s.toLowerCase()} ${i + 1}`, [0, list.length - 1], () => m.get(i, s), (v) => m.put(i, s, v), list);
      return n.lastChild;
    };
    const amount = row(`Amount ${i + 1}`, [-63, 63], () => m.get(i, "AMOUNT"), (v) => m.put(i, "AMOUNT", v));
    redraw.push(() => { amount.querySelector("input").disabled = !m.get(i, "SOURCE"); });
    return h("div.connection", {}, h("b", {}, String(i + 1)), pick("SOURCE", SOURCES), amount, pick("DESTINATION", to));
  };
  body.append(h("section.group.wide", {}, ...Array.from({ length: 10 }, (_, i) => line(i))));
}

/* ---------------------------------------------------------------- the master: Wi-Fi for Link, tuning, vibrato --- */
let asking = Promise.resolve();
// one request at a time: the answer's lines, or null if it never ended
function wifiAsk(page, bytes, ms = 3000) {
  const lines = [];
  const ask = () => page.midi.request(bytes, (b) => {
    const a = W.answerIn(b);
    if (a?.line !== undefined) lines.push(a.line);
    return a?.end ? lines : null;
  }, ms);
  asking = asking.then(ask, ask);
  return asking;
}

function wifi(page) {
  const say = (n, text, kind = "") => { n.textContent = text; n.className = `say ${kind}`; };
  const state = h("p.say", { role: "status" }), told = h("p.say", { role: "status" }), kept = h("ul.kept");
  const ssid = h("input", { type: "text", maxLength: 32, autocomplete: "off", spellcheck: false, placeholder: "Network name" });
  const pass = h("input", { type: "password", maxLength: 63, autocomplete: "new-password", placeholder: "Password" });
  const show = h("button.act", { type: "button", onclick: () => {
    pass.type = pass.type === "password" ? "text" : "password";
    show.textContent = pass.type === "password" ? "Show" : "Hide";
  } }, "Show");
  const found = h("select", { "aria-label": "Networks the FM-1 found", onchange: () => { if (found.value) { ssid.value = found.value; pass.focus(); } } },
    new Option("Networks found", ""));
  const scan = h("button.act", { onclick: () => guarded(scan, look) }, "Search");
  const join = h("button.act.main", {}, "Join");
  const link = h("button.act", { onclick: async () => {
    const s = await page.midi.request(P.ask.link(!page.unit?.link), P.stateIn).catch(() => null);
    if (s) page.unit = s;
    page.redraw();
    await sleep(500);
    await status();
  } });
  redraw.push(() => {
    link.textContent = page.unit?.link ? "On" : "Off";
    link.classList.toggle("held", Boolean(page.unit?.link));
    link.setAttribute("aria-pressed", Boolean(page.unit?.link));
  });

  async function guarded(button, work) {
    if (!page.midi.connected()) { say(told, "The FM-1 is not connected", "bad"); return; }
    button.disabled = true;
    try { await work(); } catch (e) { say(told, e.message, "bad"); } finally { button.disabled = false; }
  }
  async function status() {
    const lines = await wifiAsk(page, W.frame(W.OP.status)), s = lines ? W.statusIn(lines[0] ?? "") : null;
    say(state, W.describe(s), s?.state === "connected" ? "ok" : s?.state === "failed" ? "bad" : "");
    return s;
  }
  async function networks() {
    const lines = await wifiAsk(page, W.frame(W.OP.saved));
    if (!lines?.length) { kept.replaceChildren(h("li", {}, lines ? "None yet" : "No answer")); return; }
    kept.replaceChildren(...lines.map((name, i) => h("li", {}, h("span", {}, name), h("button.act", { onclick: async () => {
      if (!confirm(`Forget ${name}? The FM-1 joins it again only after you join it here.`)) return;
      await wifiAsk(page, W.forgetFrame(i));
      await networks();
    } }, "Forget"))));
  }
  // the Wi-Fi left as Link has it: off again after a search or a join this page turned it on for
  async function on(work) {
    const wasOff = (await status())?.state === "off";
    if (wasOff) {
      await wifiAsk(page, W.frame(W.OP.on));
      for (let t = 0; t < 40 && ["off", "starting"].includes((await status())?.state); t++) await sleep(250);   // (it refuses a search until it is on)
    }
    try { return await work(); } finally {
      if (wasOff && !page.unit?.link) { await wifiAsk(page, W.frame(W.OP.off)); await status(); }
    }
  }
  async function look() {
    say(told, "Looking for networks…");
    const all = await on(async () => {
      await wifiAsk(page, W.frame(W.OP.scan));
      for (let tries = 0; tries < 4; tries++) {
        await sleep(2500);
        const nets = ((await wifiAsk(page, W.frame(W.OP.found))) ?? []).map(W.foundIn).filter(Boolean);
        if (nets.length) return nets;
      }
      return [];
    });
    const nets = all.filter((n, i) => all.findIndex((o) => o.ssid === n.ssid) === i);
    found.replaceChildren(new Option(nets.length ? "Pick a network" : "None found", ""),
      ...nets.map((n) => new Option(`${n.ssid} · ${n.rssi} dBm${n.secured ? "" : " · open"}`, n.ssid)));
    say(told, nets.length ? `${nets.length} found` : "None found: is the router's 2.4 GHz band on?", nets.length ? "" : "bad");
  }
  async function enterNetwork() {
    const name = ssid.value, secret = pass.value;
    if (!name) { say(told, "Type or pick the network's name", "bad"); return; }
    say(told, `Joining ${name}…`);
    const s = await on(async () => {
      await wifiAsk(page, W.joinFrame(name, secret === "" ? null : secret));   // (none: a kept network's)
      pass.value = "";
      for (let t = 0; t < 30; t++) {
        await sleep(1000);
        const now = await status();
        if (now?.state === "connected" || now?.state === "failed") return now;
      }
      return null;
    });
    if (s?.state === "connected") say(told, `Joined, and kept in the FM-1: ${name}.${page.unit?.link ? "" : " Turn Ableton Link on to use it."}`, "ok");
    else say(told, s ? `Not joined: ${s.why || "the network did not answer"}` : "No answer in 30 s: try again", "bad");
    await networks();
  }
  if (page.midi.connected()) status().then(networks).catch((e) => say(told, e.message, "bad"));
  else say(state, "Connect the FM-1 to set its Wi-Fi");
  return column("Ableton Link over Wi-Fi",
    h("div.row", {}, h("span", {}, "Ableton Link"), link), state,
    h("div.row", {}, h("span", {}, "Networks"), found, scan),
    h("form.group", { onsubmit: (e) => { e.preventDefault(); if (!join.disabled) guarded(join, enterNetwork); } },
      h("label.row", {}, h("span", {}, "Name"), ssid),
      h("div.row", {}, h("label", { htmlFor: "wifi-pass" }, "Password"), Object.assign(pass, { id: "wifi-pass" }), show),
      h("div.row", {}, h("span", {}, ""), join)), told,
    h("p.fine", {}, "The FM-1 uses 2.4 GHz networks. The password goes to the FM-1 by USB and is not kept on this computer; for a network " +
      "already kept, leave it empty. To keep Link on after a restart, save the settings on the FM-1."),
    h("h3", {}, "Networks kept in the FM-1"), kept);
}

async function readMaster(page) {
  return page.midi.request(P.ask.master(), P.masterIn, 3000).catch(() => null);
}
function tuning(page) {
  const told = h("p.say", { role: "status" }), M = P.MASTER, changes = new Map();
  let data = null, timer = 0, writing = false;
  async function write() {
    if (writing) { timer = setTimeout(write, 300); return; }
    writing = true;
    const mine = [...changes];
    const now = await readMaster(page);                  // (the rest as it is now: the bank lock is in there too)
    if (now) {
      mine.forEach(([at, v]) => { now[at] = v & 255; });
      page.midi.send(P.toMaster(now));
      const back = (await readMaster(page)) ?? [];
      const ok = mine.every(([at, v]) => back[at] === (v & 255));
      mine.forEach(([at, v]) => { if (changes.get(at) === v) changes.delete(at); });
      told.textContent = ok ? "Set in the FM-1" : "Not set: try again";
      told.className = ok ? "say ok" : "say bad";
      if (back.length) data = back.map((v, i) => changes.get(i) ?? v);
    } else {
      told.textContent = "The FM-1 did not answer";
      told.className = "say bad";
    }
    writing = false;
    page.redraw();
  }
  const set = (label, at, span, list) => {
    const r = row(label, span, () => (data ? P.signed(data[at]) : 0), (v) => {
      if (!data) return;
      data[at] = v & 255;
      changes.set(at, v);
      told.textContent = "";
      clearTimeout(timer);
      timer = setTimeout(write, 500);
      page.redraw();
    }, list);
    const input = r.lastChild.tagName === "OUTPUT" ? r.children[1] : r.lastChild;
    redraw.push(() => { input.disabled = !data; });
    return r;
  };
  const FROM = ["Off", "Mod wheel", "Pedal 1"], WAVES = LFO_WAVES.slice(0, 6);
  const group = column("Tuning and vibrato", set("Master tune", M.tune, [-32, 31]), set("Transpose, semitones", M.transpose, [-24, 24]),
    set("Vibrato speed", M.speed, [0, 63]), set("Speed by", M.speedSource, [0, 2], FROM), set("Speed amount", M.speedAmount, [0, 63]),
    set("Vibrato wave", M.wave, [0, 5], WAVES), set("Vibrato depth", M.amplitude, [0, 63]), set("Depth by", M.ampSource, [0, 2], FROM),
    set("Depth amount", M.ampAmount, [0, 63]), told);
  if (page.midi.connected()) readMaster(page).then((d) => { data = d; if (!d) told.textContent = "The FM-1 did not answer"; page.redraw(); });
  return group;
}

/* ---------------------------------------------------------------- the banks --- */
function bankList(body, page) {
  let b = Math.floor(page.program / 100);
  const count = page.unit?.banks ?? 10;                  // (5 of its own; 10 with the player's patch ROM)
  const restore = h("button.act", { onclick: () => {
    if (confirm(`Put the factory's hundred presets back into bank ${b}? What is there now is lost (DUMP saves it first).`)) page.restoreBank(b).then(() => fill());
  } });
  const heads = Array.from({ length: count }, (_, i) => h("button.act", { onclick: () => { b = i; fill(); page.redraw(); } }));
  const cells = Array.from({ length: 100 }, (_, i) => h("button.patch", { onclick: () => page.choose(b * 100 + i) }));
  redraw.push(() => {
    restore.hidden = b > 1;
    restore.textContent = `Restore the factory's bank ${b}`;
    heads.forEach((n, i) => { n.textContent = page.banks.get(i) ? `${i} ${page.banks.get(i)}` : `Bank ${i}`; n.classList.toggle("held", i === b); });
    cells.forEach((n, i) => {
      n.replaceChildren(h("b", {}, String(b * 100 + i).padStart(3, "0")), ` ${page.names.get(b * 100 + i) ?? ""}`);
      n.classList.toggle("held", page.program === b * 100 + i);
    });
  });
  async function fill() {
    const mine = b, here = sheet;
    if (!page.midi.connected()) return;
    for (let i = 0; i < 100 && mine === b && here === sheet; i++) {
      await page.name(mine * 100 + i);
      if (i % 10 === 9 && here === sheet) drawSheet();
    }
  }
  async function start() {                               // the banks' names, then the patches'
    const here = sheet;
    for (let i = 0; i < count && here === sheet && page.midi.connected(); i++) await page.name(i * 100);
    if (here === sheet) { drawSheet(); await fill(); }
  }
  body.append(h("div.banks", {}, ...heads), h("div.patches", {}, ...cells), h("div.row", {}, restore));
  start().catch((e) => page.tell(e.message, true));
}

function bankLoad(body, page, _, file) {
  const count = file.presets.length, extras = file.presets.filter((p) => p.extras).length;
  const go = (b) => h("button.act", { onclick: () => {
    if (!confirm(`Write ${count} patches over those of bank ${b}? What is there now is lost (DUMP saves it first).`)) return;
    closeSheet();
    page.loadBank(file, b);
  } }, `Into bank ${b}`);
  body.append(column(`${count} patches in the file`, h("p", {}, "The FM-1 stores patches in banks 0 and 1. Each goes to its own number there."),
    h("p", {}, file.synth === null ? "A .syx file: the sounds alone." : `${extras || "None"} of them with an arpeggio, a sequence or chords of ${extras === 1 ? "its" : "their"} own.`),
    h("div.row", {}, go(0), go(1))));
}

// SAVE's and DUMP's file: with the extras or the sound alone
function saveFile(body, page, which) {
  const bank = which === SAVE_BANK, as = (kind, cls) => h(cls, { onclick: () => { closeSheet(); page.redraw(); (bank ? page.dumpBank : page.saveSound)(kind); } }, `Save as .${kind}`);
  const what = bank ? `bank ${Math.floor(page.program / 100)}, its hundred patches` : "this patch as it sounds now";
  body.append(
    column("Sound and extras", h("p", {}, `For this editor: ${what}, with the arpeggiator, the sequencer, the chords and the tempo.`),
      h("div.row", {}, as("calpreset", "button.act.main"))),
    column("Sound alone", h("p", {}, `For other editors and the original Matrix-1000: ${what}, in Oberheim's own format.`),
      h("div.row", {}, as("syx", "button.act"))));
}

/* ---------------------------------------------------------------- the player's ROMs --- */
function rom(body, page) {
  let slots = null, working = false;
  const ask = (bytes) => page.midi.request(bytes, R.answerIn, 3000);
  const version = h("p", {}), note = h("p.fine", {});
  async function status() {
    const a = page.midi.connected() ? await ask(R.statusFrame()) : null;
    slots = a && R.statusIn(a);
    page.redraw();
  }
  const slot = (title, n, what, none, text) => {
    const state = h("p", {}), told = h("p.say", { role: "status" }), bar = h("progress", { max: 1, hidden: true, "aria-label": "Loading" });
    const say = (t, kind = "") => { told.textContent = t; told.className = `say ${kind}`; };
    const file = h("input", { type: "file", accept: ".bin,.rom", hidden: true, onchange: async () => {
      const [f] = file.files, image = new Uint8Array(await f.arrayBuffer());
      file.value = "";
      const found = R.identify(image, n);
      if (!found.ok) { say(found.text, "bad"); return; }
      if (found.ask && !confirm(`${f.name} is not the factory's patch ROM. Load it all the same?`)) return;
      say(`${found.text}: loading…`);
      bar.hidden = false;
      await work(say, async () => {
        await R.load(ask, n, image, (done) => { bar.value = done; page.tell(`LOADING THE ROM ${Math.floor(done * 100)}%`, true, 5000); });
        return `${found.text}: loaded, and kept in the FM-1`;
      });
      bar.hidden = true;
    } });
    const choose = h("button.act.main", { onclick: () => file.click() }, "Choose the file…");
    const remove = h("button.act", { onclick: () => {
      const after = slots[n].builtin ? "The FM-1 goes back to the one in its firmware." : none;
      if (confirm(`Remove your ${what} from the FM-1? ${after}`)) work(say, async () => {
        const a = await ask(R.removeFrame(n));
        if (!a || a.code) throw new Error("Not removed: try again");
        return "Removed";
      });
    } }, "Remove");
    redraw.push(() => {
      const s = slots?.[n];
      state.textContent = !s ? "" : s.own ? "In use: yours, loaded here" : s.builtin ? "In use: the one in this firmware" : `None. ${none}`;
      state.className = s && (s.own || s.builtin) ? "ok" : "bad";
      choose.disabled = !s || working;
      remove.disabled = working;
      remove.hidden = !s?.own;
    });
    return column(title, h("p", {}, text), state, h("div.row", {}, choose, remove, file), bar, told);
  };
  async function work(say, what) {                       // one at a time, without the page's own polling between
    working = true;
    page.redraw();
    await page.alone(async () => {
      try { say(await what(), "ok"); } catch (e) { say(e.message, "bad"); }
      page.tell("", true, 0);
      await status().catch(() => {});
    });
    working = false;
    page.redraw();
  }
  redraw.push(() => {
    version.textContent = page.unit ? `Firmware ${page.unit.version}` : "Connect the FM-1 to load ROMs into it";
    if (page.unit && !slots && !working) { working = true; status().finally(() => { working = false; page.redraw(); }); }
    if (!page.unit) slots = null;
  });
  body.append(
    h("section.group.wide", {}, version),
    slot("Operating system", R.SLOT.os, "operating system", "",
      "The firmware has its own, which plays as the original does. To run the original, load the program ROM of your own Matrix-1000, version 1.11: a file of 32 KB."),
    slot("Patches of banks 2 to 9", R.SLOT.patches, "patch ROM", "",
      "Its patch ROM, if you have it: a file of 64 KB. Its eight banks are added after the firmware's two; banks 0 and 1 stay as they are."),
    h("section.group.wide", {}, note));
  note.textContent = "The files go from this computer to the FM-1 by USB, nowhere else. The sound stops while one loads; your patches stay.";
}

/* ---------------------------------------------------------------- the extras: arpeggiator, sequencer, chords, octave --- */
const X = P.EXTRA, NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const DIVISIONS = ["1/4", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32"];
const ARP_MODES = ["Up", "Down", "Up and down", "As played", "Random"];
const SCALES = ["Major", "Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Harmonic minor", "Melodic minor", "Parallel major",
  "Parallel minor"];
const CHORDS = ["Triad", "Seventh", "Ninth", "Eleventh", "Add 9", "Sixth", "Sus 2", "Sus 4", "Power", "Fourths"];
const VOICINGS = ["Close", "1st inversion", "2nd inversion", "Open", "With bass", "Auto"];
const CLOCKS = ["The FM-1's own", "From MIDI clock", "From Ableton Link"];

function extras(body, page) {
  let now = null;                                        // the FM-1's settings by number (protocol.mjs EXTRA)
  const here = sheet, changes = new Map(), controls = [];
  const get = (n) => now?.[n] ?? 0;
  const put = (n, v) => {
    if (!now) return;
    now[n] = v;
    changes.set(n, v);
    page.redraw();
  };
  // one request at a time: a change if there is one (of a drag, the newest), else a look at the FM-1's own
  async function follow() {
    while (here === sheet) {
      const [change] = changes;
      if (change) changes.delete(change[0]);
      const ready = page.midi.connected() && page.unit?.boot === P.BOOT.running;
      const got = ready ? await page.midi.request(change ? P.setExtra(...change) : P.ask.extras(), P.extrasIn).catch(() => null) : null;
      if (got) changes.forEach((v, n) => { got[n] = v; });
      if (got || !ready) { now = got; page.redraw(); }
      for (let t = 0; t < 10 && !changes.size && here === sheet; t++) await sleep(20);
    }
  }
  const set = (label, n, span, list, text) => {
    const r = row(label, span, () => get(n), (v) => put(n, v), list, text);
    controls.push(r.querySelector("input, select"));
    return r;
  };
  const toggle = (label, n, words = ["Off", "On"]) => {
    const b = h("button.act", { "aria-label": label, onclick: () => put(n, get(n) ? 0 : 1) });
    controls.push(b);
    redraw.push(() => { b.textContent = words[get(n) ? 1 : 0]; b.classList.toggle("held", get(n) > 0); b.setAttribute("aria-pressed", get(n) > 0); });
    return h("div.row", {}, h("span", {}, label), b);
  };
  const steps = (label, n, span) => {                    // a gate in fives, as the FM-1's knobs turn it
    const r = set(label, n, span, undefined, (v) => `${v}%`);
    r.querySelector("input").step = 5;
    return r;
  };
  const track = (k) => {
    const n = (i) => X.track + 4 * k + i, name = "ABCD"[k], pattern = h("div.pattern", { role: "img" });
    const cells = [["Steps", [1, 32]], ["Notes", [0, 32]], ["Turned by", [0, 31]], ["Note", [0, 127]]].map(([label, span], i) =>
      set(`${label}, track ${name}`, n(i), span, undefined, i === 3 ? (v) => `${NOTES[v % 12]}${Math.floor(v / 12) - 1}` : String));
    cells.forEach((c, i) => { c.firstChild.textContent = ["Steps", "Notes", "Turned by", "Note"][i]; });
    redraw.push(() => {
      const s = get(n(0)) || 1;
      cells[1].querySelector("input").max = s;
      cells[2].querySelector("input").max = s - 1;
      const on = P.hits(s, get(n(1)), get(n(2)));
      pattern.setAttribute("aria-label", `Track ${name}: ${get(n(1))} notes in ${s} steps`);
      if (pattern.dataset.on !== String(on)) { pattern.dataset.on = on; pattern.replaceChildren(...on.map((v) => h(v ? "i.hit" : "i"))); }
    });
    // fewer steps: what does not fit them goes with them, as on the FM-1
    cells[0].querySelector("input").addEventListener("input", () => {
      const s = get(n(0));
      if (now) { now[n(1)] = Math.min(now[n(1)], s); now[n(2)] = Math.min(now[n(2)], s - 1); page.redraw(); }
    });
    return h("div.track", {}, h("b", {}, name), ...cells, pattern);
  };
  const clock = h("output.wide-out"), kept = h("p.say", { role: "status" }), keep = h("button.act", { onclick: () => put(X.kept, 1) }, "Keep as the FM-1's own");
  const saved = h("p.say", { role: "status" }), save = h("button.act.main", { onclick: () => {
    const n = page.program;
    if (confirm(`Save the sound and these settings over preset ${three(n)}?`)) page.storeIn(n);
  } });
  const presetSays = (n) => {
    if (get(X.ignore)) return "The presets' own are ignored: saving keeps the ones each has";
    if (n >= 200) return `${three(n)} cannot be written over: STORE saves it with these in 000 to 199`;
    return { [P.PRESET.none]: `Preset ${three(n)} has none of its own`, [P.PRESET.changed]: `Changed since preset ${three(n)} was saved`,
      [P.PRESET.same]: `Saved in preset ${three(n)}` }[get(X.preset)];
  };
  redraw.push(() => {
    clock.textContent = CLOCKS[get(X.clock)];
    controls.forEach((c) => { c.disabled = !now; });
    save.disabled = !now || page.program >= 200;
    save.textContent = `Save preset ${three(page.program)}`;
    saved.textContent = now ? presetSays(page.program) : "Connect the FM-1 to see and change these";
    saved.classList.toggle("ok", Boolean(now) && !get(X.ignore) && page.program < 200 && get(X.preset) === P.PRESET.same);
    keep.disabled = !now || get(X.kept) > 0;
    kept.textContent = !now ? "" : get(X.kept) ? "The FM-1's own, for presets with none: kept" : "The FM-1's own, for presets with none: changed, lost at power off unless kept";
  });
  body.append(
    column("Arpeggiator", toggle("Arpeggiator", X.arp), set("Order", X.mode, [0, 4], ARP_MODES), set("Octaves", X.range, [1, 4]),
      set("Division", X.div, [0, 5], DIVISIONS), steps("Note length", X.gate, [10, 100]), toggle("Latch", X.latch)),
    column("Chords", toggle("One-key chords", X.chord), set("Key", X.key, [0, 11], NOTES), set("Scale", X.scale, [0, 9], SCALES),
      set("Chord", X.type, [0, 9], CHORDS), set("Voicing", X.voicing, [0, 5], VOICINGS)),
    column("Tempo and keys", set("Tempo", X.tempo, [40, 240]), h("div.row", {}, h("span", {}, "Clock"), clock),
      set("Keys' octave", X.octave, [0, 4], undefined, (v) => signed(v - 2, -2)),
      toggle("Ignore presets' own", X.ignore), h("div.row", {}, save, keep), saved, kept),
    h("section.group.wide", {}, h("h3", {}, "Sequencer"),
      h("div.trio", {}, toggle("Sequencer", X.seq, ["Play", "Stop"]), set("Division", X.seqDiv, [0, 5], DIVISIONS), steps("Note length", X.seqGate, [10, 100])),
      ...[0, 1, 2, 3].map(track)));
  follow();
}

const HELP = [["Connect", "Plug the FM-1 in by USB, open this page in Chrome and click NOT CONNECTED at the top right."],
  ["Knobs and faders", "Drag up or down, turn the wheel over them, or use the arrow keys."],
  ["All of a section's parameters", "Click its blue bar."],
  ["Volume", "The page's fader and the FM-1's knob are one: the last moved counts."],
  ["Patches", "Type three digits, or use + and -, ◁ and ▷ (one) and ◁◁ and ▷▷ (ten). BANKS lists them by name."],
  ["Bank lock", "With it on, two digits choose a patch of the same bank."],
  ["Store", "STORE, three digits from 000 to 199, then YES. The sound and the extras go together, over the preset that was there."],
  ["Files", "SAVE keeps this patch, DUMP the whole bank: as .calpreset with the extras, or as .syx with the sound alone. LOAD reads both."],
  ["ROM", "Not needed to play. Loads the operating system and the patch ROM of your own Matrix-1000 into the FM-1, or removes them."],
  ["Matrix", "Click a source or a destination for the next one; drag a cell for its amount. Ten connections at most."],
  ["Extras", "EXTRAS, at the top: the arpeggiator, the sequencer, one-key chords, the tempo and the keys' octave. While the sequencer runs it follows the key you play or, with the arpeggiator on, the chord. Each preset keeps its own; choosing it brings them back, and the sequencer waits for PLAY."],
  ["Ableton Link", "MASTER: search for your network, type its password and join; then turn Ableton Link on."]];
function help(body) {
  body.append(h("dl", {}, ...HELP.flatMap(([t, d]) => [h("dt", {}, t), h("dd", {}, d)])));
}

const SAVE_PRESET = "Save the preset", SAVE_BANK = "Save the bank";
const TITLE = { MASTER: "Master", BANKS: "Banks", ROM: "ROM", HELP: "Help", EXTRAS: "Arpeggiator, sequencer and chords", Matrix: "Modulation matrix" };
const SHEETS = { MASTER: (body, page) => body.append(wifi(page), tuning(page)), BANKS: bankList, ROM: rom, HELP: help, EXTRAS: extras,
  Matrix: connections, "Load a bank": bankLoad, [SAVE_PRESET]: saveFile, [SAVE_BANK]: saveFile };
