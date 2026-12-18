// Copyright (c) 2026 Conte Audio Lab
// web/wifi.mjs against the frames fm1-base's wifi_frame takes and the lines it sends (as an FM-1 sent them).
import { frame, joinFrame, forgetFrame, answerIn, statusIn, foundIn, describe, OP } from "../web/wifi.mjs";

let failed = 0;
function check(what, got, want) {
  const g = JSON.stringify(got), w = JSON.stringify(want);
  if (g !== w) {
    failed++;
    console.log(`FAIL ${what}: ${g}, want ${w}`);
  }
}
const bytes = (u8) => [...u8];
const line = (text) => Uint8Array.from([0xf0, 0x7d, 0x4c, 0x57, 0x10, ...[...text].map((c) => c.charCodeAt(0)), 0xf7]);

check("status frame", bytes(frame(OP.status)), [0xf0, 0x7d, 0x4c, 0x57, 4, 0xf7]);
check("join with a password", bytes(joinFrame("Ab", "x")), [0xf0, 0x7d, 0x4c, 0x57, 7, 4, 1, 6, 2, 0, 0, 7, 8, 0xf7]);
check("join without one", bytes(joinFrame("Ab", null)), [0xf0, 0x7d, 0x4c, 0x57, 7, 4, 1, 6, 2, 0xf7]);
check("join with an empty one", bytes(joinFrame("A", "")), [0xf0, 0x7d, 0x4c, 0x57, 7, 4, 1, 0, 0, 0xf7]);
check("an accented name, as UTF-8", bytes(joinFrame("é", null)).slice(5, -1), [0xc, 3, 0xa, 9]);
check("forget", bytes(forgetFrame(2)), [0xf0, 0x7d, 0x4c, 0x57, 6, 2, 0xf7]);

check("a line", answerIn(line("on - 0.0.0.0 0")), { line: "on - 0.0.0.0 0" });
check("the end", answerIn(Uint8Array.from([0xf0, 0x7d, 0x4c, 0x57, 0x11, 0xf7])), { end: true });
check("another SysEx", answerIn(Uint8Array.from([0xf0, 0x7d, 0x4c, 0x43, 1, 0xf7])), null);
check("a note", answerIn(Uint8Array.from([0x90, 60, 100])), null);

check("connected, a name with spaces", statusIn("connected Unifi AP AC PRO (2.4 GHz) 192.168.0.15 -51 rx 56/s -59 "),
  { state: "connected", ssid: "Unifi AP AC PRO (2.4 GHz)", ip: "192.168.0.15", rssi: -51, why: "" });
check("failed, and why", statusIn("failed Home 0.0.0.0 0 rx 0/s 0 wrong password?"),
  { state: "failed", ssid: "Home", ip: "0.0.0.0", rssi: 0, why: "wrong password?" });
check("off, no network", statusIn("off - 0.0.0.0 0 rx 0/s 0 ").ssid, "");
check("the quality line is not a status", statusIn("q 0 dBm 2000k tx 0 retried 0 lost 0 rxover 0 in 0s"), null);
check("found", foundIn("-48 1 ch6 Café 2G"), { rssi: -48, secured: true, channel: 6, ssid: "Café 2G" });
check("found, open", foundIn("-70 0 ch11 guest").secured, false);
check("describe connected", describe(statusIn("connected Home 10.0.0.2 -60 rx 1/s 0 ")), "Connected to Home · 10.0.0.2 · -60 dBm");
check("describe no answer", describe(null), "No answer: is the firmware running?");

if (failed) {
  console.log(`${failed} failed`);
  process.exit(1);
}
console.log("wifi.mjs: all passed");
