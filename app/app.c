/* Copyright (c) 2026 Conte Audio Lab */
/* M-Vave Matrix 6000 for the FM-1: fm1-base's contract (app.h) around the instrument (engine/mx_synth.h): the
 * Matrix-1000's board run by our own operating system (engine/os.h), or by the player's own 1.11 ROM once it is
 * loaded, and six CEM3396 voices on the CVs it writes. Part of fm1-base's unity build, after the platform: plat.h, gfx.c (cv_*), announce.c and lib/touch.h are in
 * scope. The engine is a separate unit (fm1.toml o2).
 *
 * Threads: app_render runs in the audio interrupt and is the board's only writer of MIDI: it takes MIDI in itself
 * (channel messages, straight to the board's ACIA) and the main loop's messages (the keys, the panel's SysEx, SysEx
 * from USB) through a ring of whole messages. What the OS sends goes back out over USB from the main loop.
 *
 * The board's RAM is the Matrix-1000's battery-backed RAM: its two RAM banks of patches, the master parameters and
 * the OS's state, the same under either OS. It is kept in the flash as two copies, the newer whole one loaded at
 * power-on; a RAM never kept (the first start) gets the factory's defaults. Nothing is calibrated: what 1.11's
 * calibration finds on these voices is known (engine/os.c). */
#include "beam.h"
#include "extras.h"
#include "link_clock.h"
#include "mx_synth.h"
#include "pages.h"
#include "panel.h"
#include "perform.h"
#include "presets.h"
#include "romload.h"
#include "splash.h"

static mx_synth_t synth PLAT_POOL;
static float render_buf[APP_BLOCK];
static volatile int stopped = 1;         /* the board is not running: silent */
static uint8_t os_ram[MX_OS_BYTES] PLAT_POOL, patch_ram[MX_PATCH_BYTES] PLAT_POOL;

#define FULL_SCALE 8388607.0f            /* the render's 24 bits */
#define MIDI_CH 0u                       /* the keys play on channel 1, the OS's on its first start */
#define SPLASH_HOLD_MS 1200u             /* the boot screen kept this long at power-on (it plays meanwhile) */
#define SPLASH_READY_MS 700u             /* and at least this long once it plays again after a ROM came in or went */

/* ------------------------------------------------------------------ settings --- */
#define SET_MAGIC 0x3258544Du            /* "MTX2" */
typedef struct {
    uint32_t magic;
    int8_t octave;                       /* -2 .. +2 */
    uint8_t link;                        /* Ableton Link on */
    uint8_t ignore;                      /* the presets' extras not used (0 in a store from before there were any) */
    uint8_t ble_off;                     /* Bluetooth switched off (0 in a store from before the switch) */
    pf_cfg_t perform;                    /* the arpeggiator, the sequencer, the chords: the player's own */
} settings_t;
static settings_t set;
static perform_t perf;                   /* between the keys and MIDI in and the board (ui/perform.h) */
static pages_t pages;                    /* the pages beside the main screen, and their view of the settings */
static px_use_t use;                     /* whose the extras in use are: a preset's, or the player's own (ui/extras.h) */

static px_set_t extras_now(void)
{
    px_set_t s = {pages.cfg, (uint8_t)((pages.arp_on ? PX_ARP : 0) | (pages.chord_on ? PX_CHORD : 0))};
    return s;
}

static void settings_read(settings_t *s) /* as the store has them, or the defaults */
{
    if (plat_store_load(OBJ_SETTINGS, s, sizeof *s) != (int)sizeof *s || s->magic != SET_MAGIC
        || s->octave < -2 || s->octave > 2 || s->link > 1 || s->ignore > 1 || s->ble_off > 1
        || !pf_cfg_valid(&s->perform)) {
        memset(s, 0, sizeof *s);
        s->magic = SET_MAGIC;
        pf_defaults(&s->perform);
    }
}

static int settings_kept(void)           /* the settings in use are the store's */
{
    const px_set_t now = extras_now();
    settings_t s;
    settings_read(&s);
    return s.octave == set.octave && s.link == set.link && s.ignore == set.ignore && s.ble_off == set.ble_off
           && !memcmp(&s.perform, &px_own(&use, &now)->cfg, sizeof s.perform);
}

static int settings_save(void) { return plat_store_save(OBJ_SETTINGS, &set, sizeof set); }

/* ------------------------------------------------------------------ to the board --- */
/* the main loop's messages for the board, whole: the render moves them all at once, so none is cut by MIDI in */
#define TOB_RING 2048u
static uint8_t tob[TOB_RING];
static volatile uint32_t tob_head, tob_tail;   /* the main loop puts, the render takes */
static volatile uint32_t midi_played;          /* channel messages from MIDI in, counted (the keep waits for quiet) */
static volatile uint32_t programs_in;          /* program changes from MIDI in, counted, and the last one's number */
static volatile uint8_t program_in;

static int to_board(const uint8_t *p, uint32_t n)   /* main loop: 1 queued, 0 no room */
{
    uint32_t h = tob_head, i;
    if (TOB_RING - (h - tob_tail) < n)
        return 0;
    for (i = 0; i < n; i++)
        tob[(h + i) & (TOB_RING - 1u)] = p[i];
    tob_head = h + n;
    return 1;
}

/* what the render plays (ui/perform.c), whole messages in order until the board's MIDI in has room */
#define PLAY_RING 1024u
static uint8_t play[PLAY_RING];
static uint32_t play_head, play_tail;

static void play_flush(void)
{
    while (play_tail != play_head) {
        uint32_t len = (play[play_tail & (PLAY_RING - 1u)] & 0xE0u) == 0xC0u ? 2u : 3u;
        if (mx_midi_room(&synth.m) < len)
            return;
        while (len--)
            mx_midi_put(&synth.m, play[play_tail++ & (PLAY_RING - 1u)]);
    }
}

static void play_send(uint8_t st, uint8_t d1, uint8_t d2)
{
    if (PLAY_RING - (play_head - play_tail) < 3u)
        return;
    play[play_head++ & (PLAY_RING - 1u)] = st;
    play[play_head++ & (PLAY_RING - 1u)] = d1;
    if ((st & 0xE0u) != 0xC0u)
        play[play_head++ & (PLAY_RING - 1u)] = d2;
    play_flush();
}

/* ------------------------------------------------------------------ Ableton Link --- */
static ajl_clock_t link_clock;
#if FM1B_LINK
static const ajl_timeline_t LINK_TIMELINE = {plat_link_now, plat_link_beat_at, plat_link_time_at, plat_link_phase,
                                            plat_link_t24, plat_link_playing, plat_link_play_beat};
/* a clock taken this much before its time: the block it lands in is heard a block later, and the voices another block
 * after the board (mx_synth.c), so two blocks and a half centre it on the beat */
#define LINK_LEAD_US (5u * APP_BLOCK * 1000000u / (2u * 44100u))
static int link_set = -1;                /* GLOBAL's LINK as last given to the platform */

static int link_state(int on, int peers)
{
    char ssid[33];
    switch (on ? plat_wifi_state() : WIFI_OFF) {
    case WIFI_OFF: return LINK_OFF;
    case WIFI_CONNECTED: return peers ? LINK_FOLLOW : LINK_ALONE;
    case WIFI_FAILED: return LINK_FAILED;
    case WIFI_ON: return plat_wifi_saved(0, ssid) ? LINK_SEARCHING : LINK_NO_NET;
    default: return LINK_CONNECTING;     /* (starting, joining, asking for an address) */
    }
}

static void link_frame(void)             /* main loop */
{
    int on = set.link, peers;
    int32_t mpb;
    if (on != link_set) {
        link_set = on;
        plat_wifi_on(on);
        plat_link_enable(on);
    }
    peers = on && plat_link_on() ? (int)plat_link_peers() : 0;
    ajl_schedule(&link_clock, &LINK_TIMELINE, peers > 0);
    mpb = on ? plat_link_mpb() : 0;
    pages.link_state = link_state(on, peers);
    pages.link_peers = peers;
    pages.link_bpm10 = mpb > 0 ? (int)(600000000 / mpb) : 0;
    if (pages.link_state == LINK_FAILED) {
        const char *why = plat_wifi_why();
        uint32_t i;
        for (i = 0; i + 1u < sizeof pages.link_why && why[i]; i++)
            pages.link_why[i] = why[i];
        pages.link_why[i] = 0;
    }
}

static void link_in(void)                /* audio interrupt: the session's clocks due */
{
    int f;
    uint32_t now = plat_ticks24();
    while ((f = ajl_due(&link_clock, now, LINK_LEAD_US * PLAT_TICKS_PER_US)) != 0) {
        if (f & AJL_ALIGN)
            pf_align(&perf);
        if (f & AJL_STOP)
            pf_midi(&perf, 0xFC, 0, 0);
        if (f & AJL_START)
            pf_midi(&perf, 0xFA, 0, 0);
        pf_midi(&perf, 0xF8, 0, 0);
    }
}
#else
static void link_frame(void) {}          /* the platform has none: GLOBAL's LINK does nothing */
static void link_in(void) {}
#endif

/* The volume: MASTER and MIDI's CC 7 (the page's VOLUME) are one, the last moved counts, so neither limits the other. The
 * OS is not told of it: it would lower the voices a second time */
#define KNOB_JITTER 48                   /* of 4096: MASTER's reading wanders less, a turn moves more */
static volatile int32_t volume_q12;      /* its position, 0..4096 */
static int32_t knob_q12 = -1;            /* MASTER's, as it last counted */

static void volume_knob(int32_t pos)
{
    pos = pos < 0 ? 0 : pos > 4096 ? 4096 : pos;
    if (knob_q12 >= 0 && pos - knob_q12 <= KNOB_JITTER && knob_q12 - pos <= KNOB_JITTER)
        return;
    volume_q12 = knob_q12 = pos;
}
static uint32_t volume_midi(void) { return ((uint32_t)volume_q12 * 127u + 2048u) / 4096u; }

static void board_in(uint32_t n)         /* audio interrupt: the main loop's messages, the clocks, MIDI in, our own */
{
    uint32_t pkt, t = tob_tail, h = tob_head;
    int port;
    play_flush();
    if (play_tail == play_head && h - t <= mx_midi_room(&synth.m)) {   /* (never inside a message of the other ring) */
        for (; t != h; t++)
            mx_midi_put(&synth.m, tob[t & (TOB_RING - 1u)]);
        tob_tail = t;
    }
    link_in();
    while (plat_midi_in(&pkt, &port)) {
        uint8_t st = (uint8_t)(pkt >> 8), d1 = (uint8_t)(pkt >> 16 & 0x7F), d2 = (uint8_t)(pkt >> 24 & 0x7F);
        if (st == 0xF8 || st == 0xFA || st == 0xFB || st == 0xFC) {   /* clock and transport, unless Link leads */
            if (!link_clock.active)
                pf_midi(&perf, st, 0, 0);
            continue;
        }
        if (st < 0x80 || st >= 0xF0)
            continue;                        /* (SysEx from USB comes whole to app_sysex) */
        if ((st & 0xF0) == 0xB0 && d1 == 7) {
            volume_q12 = (int32_t)((d2 * 4096u + 63u) / 127u);
            continue;
        }
        pf_midi(&perf, st, d1, d2);
        midi_played++;
        if (st == (0xC0 | MIDI_CH)) {
            program_in = d1;
            programs_in++;
        }
    }
    pf_run(&perf, n);
}

/* ------------------------------------------------------------------ the board's RAM in the flash --- */
/* two copies of 36 KiB in the data area, above the ROM loader's room (0x97000 .. 0xAFFFF): a head (magic, sequence,
 * CRC-32 of the RAM, its own CRC) written last, after the RAM, so a power cut leaves the other copy current */
#define RAM_A 0xB0000u
#define RAM_B 0xB9000u
#define RAM_SPAN 0x9000u
#define RAM_DATA 0x100u                  /* the RAM's offset in a copy */
#define RAM_MAGIC 0x3252584Du            /* "MXR2" */
#define RAM_SECTORS (RAM_SPAN / 0x1000u)
#define RAM_CHUNK 256u                   /* written a chunk a frame: one flash page. Two in a row break the sound (each
                                          * empties the code's cache, and the next block is late) */
typedef char ram_copies_fit[(RAM_A >= PLAT_DATA_LO && RAM_B + RAM_SPAN <= 0xDC000u
                             && RAM_DATA + MX_RAM_BYTES <= RAM_SPAN) ? 1 : -1];
typedef struct {
    uint32_t magic, seq, crc, hcrc;
} ram_head_t;

/* what the player keeps: the patch banks (the RAM's banks 1 to 3), the master parameters ($7485, 172 bytes: the bank
 * among them) and the program, 0 .. 999 at $7AD7, which the OS starts on (found on the host) */
#define KEEP_LO 0x2000u
#define MASTER_LO 0x1485u
#define MASTER_N 172u
#define PROG 0x1AD7u
#define PRESETS ((int32_t)(MX_RAM_BANKS * MX_BANK_PATCHES))   /* the programs of the RAM banks, 0 and 1: the ones that can be written */
static int own_window;                   /* no player's patch ROM: our two banks, not ten */
static int32_t programs(void) { return (int32_t)(own_window ? MX_OWN : MX_PATCHES); }

static int32_t ram_program(const uint8_t *ram)   /* or -1 */
{
    uint32_t p = (uint32_t)ram[PROG] << 8 | ram[PROG + 1u];
    return p < MX_PATCHES ? (int32_t)p : -1;
}

/* the program the OS plays, or -1. Its cell in the RAM is also where the OS counts through the patches it dumps (130 ms
 * each, put back 10 ms after the last): while a dump is asked for or coming, the program it was before it */
#define DUMP_QUIET_MS 250u
static uint32_t dump_ms;                 /* a dump asked for, or a frame of one */
static int dumping;
static void dump_seen(void)
{
    dump_ms = plat_ms();
    dumping = 1;
}
static int32_t program_playing(void)
{
    static int32_t p = -1;
    if (dumping && plat_ms() - dump_ms >= DUMP_QUIET_MS)
        dumping = 0;
    if (!dumping)
        p = ram_program(synth.m.ram);
    return p;
}

/* the presets' extras (ui/extras.h), as they go to the flash: with the RAM that holds their sounds, when nobody plays */
static px_bank_t px_bank[2] PLAT_POOL;
static uint8_t px_dirty[2];              /* a bank changed since the flash has it */

static void extras_load(void)
{
    uint32_t b;
    for (b = 0; b < 2u; b++) {
        px_dirty[b] = 0;
        if (!px_bank_valid(&px_bank[b], plat_store_load(OBJ_EXTRAS_0 + b, &px_bank[b], sizeof px_bank[b])))
            px_bank_init(&px_bank[b]);
    }
}

static uint8_t *preset_sound(int32_t p)    /* the original's record of a program of banks 0 and 1 */
{
    return synth.m.ram + KEEP_LO + (uint32_t)(p / 100) * MX_BANK_WINDOW + (uint32_t)(p % 100) * MX_RECORD_BYTES;
}
static px_rec_t *preset_rec(int32_t p) { return &px_bank[p / 100].rec[p % 100]; }

static int preset_ours(int32_t p)        /* that program plays the sound it came with */
{
    if (p < 0 || p >= (int32_t)MX_OWN)
        return 0;
    return p < PRESETS ? memcmp(preset_sound(p), MX_PRESET[p], MX_RECORD_BYTES) == 0 : own_window;
}

static int preset_extras(int32_t p, px_set_t *s)   /* the player's, else the ones it comes with; 0: it has none */
{
    if (p >= 0 && p < PRESETS) {
        if (px_unpack(preset_rec(p), preset_sound(p), s))
            return 1;
        if (px_removed(preset_rec(p), preset_sound(p)))
            return 0;
    }
    return preset_ours(p) && mx_own_extras((uint32_t)p, s);
}

static uint8_t snap[MX_RAM_BYTES] PLAT_POOL;   /* the RAM as the render copied it */
static volatile int snap_ask;                  /* main loop: 1 asks; the render copies and sets 2 */
static struct {
    int state;                           /* RS_* */
    uint32_t at, sector, off, seq, crc;
    uint32_t check_ms, prog_ms;          /* the last look at the RAM; when the program last changed */
    int32_t prog;                        /* the program as last seen (every frame) */
    uint32_t sound_ms, played_ms, played; /* when a voice last sounded; the last MIDI in, and its count then */
    uint8_t saved, pressed;              /* SAVE: to the flash now, and the copy under way is for one */
} keep;
enum { RS_IDLE, RS_SNAP, RS_ERASE, RS_ERASING, RS_WRITE, RS_HEAD };

static const ram_head_t *ram_copy(uint32_t base)   /* a whole copy's head, or 0 */
{
    const ram_head_t *h = (const ram_head_t *)plat_data(base);
    const uint8_t *d = plat_data(base + RAM_DATA);
    if (!h || !d || h->magic != RAM_MAGIC || h->hcrc != rl_crc32(0, (const uint8_t *)h, 12u)
        || h->crc != rl_crc32(0, d, MX_RAM_BYTES))
        return 0;
    return h;
}

static uint32_t ram_current(uint32_t *seq)   /* the newer whole copy's base; 0 none */
{
    const ram_head_t *a = ram_copy(RAM_A), *b = ram_copy(RAM_B);
    if (a && (!b || (int32_t)(a->seq - b->seq) > 0)) {
        *seq = a->seq;
        return RAM_A;
    }
    *seq = b ? b->seq : 0u;
    return b ? RAM_B : 0u;
}

/* the snapshot against the current copy: 1 the patches or the master parameters changed, 2 only the program, 0 none */
static int ram_differs(void)
{
    uint32_t seq, base = ram_current(&seq);
    const uint8_t *d = base ? plat_data(base + RAM_DATA) : 0;
    if (!d || memcmp(d + KEEP_LO, snap + KEEP_LO, MX_RAM_BYTES - KEEP_LO) != 0
        || memcmp(d + MASTER_LO, snap + MASTER_LO, MASTER_N) != 0)
        return 1;
    return ram_program(d) != ram_program(snap) ? 2 : 0;
}

static int panel_quiet(uint32_t ms);
static int recall_waits(void);
static int save_busy(void);
static void ui_reset(void);
static void recall_again(void);

static int keep_may(uint32_t now)        /* (a step: see keep_step) */
{
    const uint32_t midi = now - keep.played_ms;
    if (save_busy())                     /* (a record half written) */
        return 0;
    if (dumping || recall_waits())       /* (the program in the RAM is not the one playing, or is about to change) */
        return 0;
    if ((keep.saved || keep.pressed) && panel_quiet(100u))
        return 1;
    return panel_quiet(4000u) && midi > 4000u && (now - keep.sound_ms > 2000u || (panel_quiet(10000u) && midi > 10000u));
}

static int extras_keep(void)             /* a bank of the presets' extras that changed, to the flash: 1 one went */
{
    uint32_t b;
    for (b = 0; b < 2u; b++) {
        if (!px_dirty[b])
            continue;
        px_dirty[b] = plat_store_save(OBJ_EXTRAS_0 + b, &px_bank[b], sizeof px_bank[b]) != 0;
        if (px_dirty[b])
            app_say("EXTRAS", "NOT KEPT");   /* (tried again at the next look) */
        return 1;
    }
    return 0;
}

/* main loop, every frame: a look at the RAM every few seconds, and a save a step a frame. The sound stays on through it
 * (app.h FM1B_ERASE_SLICED), but the OS writes its master parameters (the bank, $752A and $752E) at each bank change, so
 * stepping through the programs would write the flash again and again: a step waits until the panel and MIDI in have
 * rested 4 s and no voice has sounded for 2 s, or they have rested 10 s (the sequencer, a patch that never closes its
 * amplifier); a pause is safe, the save writes the older copy. After a SAVE it does not wait: the FM-1 may be turned off
 * next */
static void keep_step(uint32_t now)
{
    const int32_t prog = program_playing();
    if (prog != keep.prog) {
        keep.prog = prog;
        keep.prog_ms = now;
    }
    if (synth.voices_on)
        keep.sound_ms = now;
    if (midi_played != keep.played) {
        keep.played = midi_played;
        keep.played_ms = now;
    }
    if (keep.state != RS_SNAP && keep.state != RS_ERASING && !keep_may(now))
        return;
    switch (keep.state) {
    case RS_IDLE:
        if (now - keep.check_ms < (keep.saved || keep.pressed ? 100u : 3000u))
            return;
        keep.check_ms = now;
        if (extras_keep())
            return;
        if (keep.saved)                      /* (one pressed from here on wants a write of its own) */
            keep.pressed = 1;
        keep.saved = 0;
        snap_ask = 1;
        keep.state = RS_SNAP;
        return;
    case RS_SNAP:
        if (snap_ask != 2)
            return;
        snap_ask = 0;
        {   /* a program alone is kept once it has stayed 20 s (stepping through the programs writes nothing) */
            int d = ram_differs();
            if (!d || (d == 2 && !keep.pressed && now - keep.prog_ms < 20000u)) {
                keep.pressed = 0;
                keep.state = RS_IDLE;
                return;
            }
        }
        keep.at = ram_current(&keep.seq) == RAM_A ? RAM_B : RAM_A;   /* (the older copy, or A) */
        keep.crc = rl_crc32(0, snap, MX_RAM_BYTES);
        keep.sector = 0;
        keep.state = RS_ERASE;
        return;
    case RS_ERASE:
        if (plat_data_erase_begin(keep.at + keep.sector * 0x1000u) < 0) {
            keep.state = RS_IDLE;
            return;
        }
        keep.state = RS_ERASING;
        return;
    case RS_ERASING: {
        int r = plat_data_erase_more();
        if (r > 0)
            return;
        if (r < 0) {
            keep.state = RS_IDLE;
            return;
        }
        keep.state = ++keep.sector < RAM_SECTORS ? RS_ERASE : RS_WRITE;
        keep.off = 0;
        return;
    }
    case RS_WRITE:
        if (plat_data_write(keep.at + RAM_DATA + keep.off, snap + keep.off, RAM_CHUNK)) {
            keep.state = RS_IDLE;
            return;
        }
        keep.off += RAM_CHUNK;
        if (keep.off >= MX_RAM_BYTES)
            keep.state = RS_HEAD;
        return;
    case RS_HEAD: {
        ram_head_t h;
        h.magic = RAM_MAGIC;
        h.seq = keep.seq + 1u;
        h.crc = keep.crc;
        h.hcrc = rl_crc32(0, (const uint8_t *)&h, 12u);
        plat_data_write(keep.at, &h, sizeof h);
        keep.pressed = 0;
        keep.state = RS_IDLE;
        return;
    }
    default:
        keep.state = RS_IDLE;
    }
}

/* ------------------------------------------------------------------ audio --- */
static volatile uint32_t load_pm, load_max_pm;   /* the render's time against the block's, per mille */
static struct worst_s {                          /* the longest render's parts since the last ask (microseconds) */
    uint32_t board, voices, wait, run, ctl, steps, looks;
} worst;

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float was;                        /* the gain at the last block's end: a turn glides over the next */
    uint32_t i, t0, pm;
    float gain, step;
    (void)master_q12;                        /* (MASTER's alone: volume_knob) */
    if (stopped || n > APP_BLOCK) {
        uint32_t pkt;
        int port;
        while (plat_midi_in(&pkt, &port))
            ;
        for (i = 0; i < 2 * n; i++)
            lr[i] = 0;
        return;
    }
    t0 = plat_ticks24();
    if (snap_ask == 1) {                     /* (between two blocks: the OS is between instructions) */
        memcpy(snap, synth.m.ram, sizeof snap);
        snap_ask = 2;
    }
    board_in(n);
    mx_synth_render(&synth, render_buf, n);
    volume_knob((int32_t)plat_master());
    gain = (float)volume_q12 * (1.0f / 4096.0f);
    gain *= gain * FULL_SCALE;               /* (the square, as fm1-base's APP_GAIN) */
    step = n ? (gain - was) / (float)n : 0.0f;
    for (i = 0; i < n; i++) {
        int32_t s = (int32_t)(render_buf[i] * (was += step));
        lr[2 * i] = s;
        lr[2 * i + 1] = s;
    }
    was = gain;
    pm = n ? (plat_ticks24() - t0) / PLAT_TICKS_PER_US * 441u / (n * 10u) : 0u;
    load_pm = pm;
    if (pm > load_max_pm) {
        load_max_pm = pm;
        worst.board = synth.t_board / PLAT_TICKS_PER_US, worst.voices = synth.t_voices / PLAT_TICKS_PER_US;
        worst.wait = synth.t_wait / PLAT_TICKS_PER_US, worst.run = synth.t_run / PLAT_TICKS_PER_US;
        worst.ctl = synth.t_ctl / PLAT_TICKS_PER_US, worst.steps = synth.steps, worst.looks = synth.looks;
    }
}

void app_panic(void)
{
    if (stopped)
        return;
    pages.seq_on = 0;
    pf_all_off(&perf);
}

/* the second core renders voices beside the board (mx_synth_split) */
static void (*core2_fn)(void *);
static void *core2_arg;
static void core2_job(uint32_t unused)
{
    (void)unused;
    core2_fn(core2_arg);
}
static int core2_start(void (*fn)(void *), void *arg)
{
    if (!plat_cpu2_on())
        return 0;
    core2_fn = fn;
    core2_arg = arg;
    return plat_cpu2_run(core2_job, 0);
}
static int core2_wait(void) { return plat_cpu2_wait(); }
static const mx_split_t CORE2 = {core2_start, core2_wait, plat_cpu2_sync};

/* ------------------------------------------------------------------ boot --- */
enum { BOOT_INIT = 1, BOOT_RUNNING = 2, BOOT_LOADING = 4 };   /* the page's numbers (BOOT_LOADING: a ROM is coming in) */
static int boot_state;
static int boot_kept;                    /* the RAM came from the flash */
static int ram_live;                     /* the board has run since the power came on: its RAM is the newest */
static int splash_on;                    /* the boot screen is up */
static int splash_fresh;                 /* all of it to be drawn */
static uint32_t splash_until;            /* until then at least (plat_ms) */

/* the player's ROMs, in the data area's start up to the RAM's copies (ui/romload.h) */
#define RL_BASE 0x97000u
typedef char roms_fit[(RL_BASE >= PLAT_DATA_LO && RL_BASE + RL_SIZE <= RAM_A && RL_OS_BYTES == MX_OS_BYTES
                       && RL_PATCH_BYTES == MX_PATCH_BYTES) ? 1 : -1];
static const uint8_t *rom_read(uint32_t off) { return plat_data(RL_BASE + off); }
static int rom_erase(uint32_t off) { return plat_data_erase(RL_BASE + off); }
static int rom_write(uint32_t off, const void *src, uint32_t n) { return plat_data_write(RL_BASE + off, src, n); }
static const rl_flash_t ROM_FLASH = {rom_read, rom_erase, rom_write};
static rl_t loader;
static uint32_t loader_ms;               /* its last frame */
#define LOADER_WAIT_MS 5000u             /* a load with no frame for this long is over */

#define BANK_BYTES (MX_BANK_PATCHES * MX_RECORD_BYTES)

/* Our presets into the RAM banks (0 and 1) that are empty, as on the first start: a bank with anything in it is the
 * player's and stays. */
static void seed_banks(void)
{
    for (uint32_t b = 0; b < MX_RAM_BANKS; b++) {
        uint8_t *bank = preset_sound((int32_t)(b * MX_BANK_PATCHES));
        uint32_t n = 0;
        while (n < BANK_BYTES && !bank[n])
            n++;
        if (n == BANK_BYTES)
            memcpy(bank, MX_PRESET[b * MX_BANK_PATCHES], BANK_BYTES);
    }
}

/* a RAM bank as it came, sounds and extras, over what the player put there (the editor's op 0B) */
static void restore_bank(uint32_t b)
{
    memcpy(preset_sound((int32_t)(b * MX_BANK_PATCHES)), MX_PRESET[b * MX_BANK_PATCHES], BANK_BYTES);
    px_bank_init(&px_bank[b]);
    px_dirty[b] = 1;
    recall_again();
}

static void board_run(void)              /* the OS from its reset, on the RAM there is */
{
    seed_banks();
    mx_synth_start(&synth);
    ram_live = 1;
    boot_state = BOOT_RUNNING;
    stopped = 0;
}

static void board_stop(void)             /* silent, with nothing held, running or on its way to the board or the flash */
{
    stopped = 1;
    ui_reset();
    memset(&keep, 0, sizeof keep);
    snap_ask = 0;
    {
        px_set_t s = extras_now();
        px_leave(&use, &s);                  /* (the program it starts on brings its own again) */
        pages.cfg = s.cfg;
    }
    pages.arp_on = pages.seq_on = pages.chord_on = 0;
    pf_init(&perf, &pages.cfg, MIDI_CH, play_send);
    play_head = play_tail = 0;
    tob_tail = tob_head;
}

/* the board started on the ROMs there are now: at power-on, and after a ROM came in or went */
static void board_start(void)
{
    uint32_t seq, base;
    const uint8_t *os = rl_image(&ROM_FLASH, RL_OS), *patches = rl_image(&ROM_FLASH, RL_PATCH);
    board_stop();
    own_window = !patches;
    /* the ROMs in the SRAM: 1.11 fetches an instruction every few cycles, and the flash's cache misses would cost
     * more than the whole board */
    if (os)
        memcpy(os_ram, os, MX_OS_BYTES);
    if (patches)
        memcpy(patch_ram, patches, MX_PATCH_BYTES);
    else
        mx_own_window(patch_ram, sizeof patch_ram);
    mx_synth_init(&synth, os ? os_ram : 0, patch_ram);
    mx_synth_split(&synth, &CORE2);
    synth.clock = plat_ticks24;
    base = ram_live ? 0u : ram_current(&seq);
    if (base) {                              /* the RAM as it was kept: the OS starts as from its battery */
        memcpy(synth.m.ram, plat_data(base + RAM_DATA), MX_RAM_BYTES);
        boot_kept = 1;
    } else if (!ram_live) {
        os_ram_power_on(&synth.m);           /* never kept */
    }
    if (ram_program(synth.m.ram) >= programs()) {    /* a patch ROM's, and it is gone */
        synth.m.ram[PROG] = synth.m.ram[PROG + 1u] = 0;
    }
    board_run();
}

int app_ble_off(void) { return set.ble_off; }

void app_init(void)
{
    stopped = 1;
    ram_live = 0;
    settings_read(&set);
    ajl_init(&link_clock);
    memset(&pages, 0, sizeof pages);
    pages.cfg = set.perform;
    pages.octave = set.octave;
    pages.link = set.link;
    pages.ignore = set.ignore;
    pages.ble = !set.ble_off;
    if (set.ble_off)
        plat_ble_enable(0);                  /* (Wi-Fi may still start the radio: it stays quiet) */
    {
        const px_set_t own = extras_now();
        px_use_init(&use, &own);
    }
    extras_load();
    plat_cpu2_set(1);
    rl_init(&loader, &ROM_FLASH, 1u << RL_OS | 1u << RL_PATCH);
    board_start();
}

static int boot_progress(void)           /* 0 .. 256 */
{
    if (boot_state == BOOT_LOADING)
        return (int)(loader.next * 256u / rl_total(&loader));
    return 0;
}

/* ------------------------------------------------------------------ SysEx --- */
/* ours (README.md "SysEx tag": 7D 44 4D): F0 7D 44 4D 01 F7 asks for the state: F0 7D 44 4D 01 load(2) max(2) cpu
 * xruns(2) voices boot d0 d1 d2 dp core2 gave_up lost board(2) voices(2) wait(2) cpu(2) ctl(2) steps(2) looks(2) on page F7
 * (7-bit fields, 16383 at most; max the longest render since the last ask, and that render's parts: microseconds of
 * the board, this core's voices, the wait for the second core's, the board's CPU and its controls; its instructions and
 * looks at the interrupt lines; on: 1 the arpeggiator, 2 the sequencer, 4 the chords, 8 Link)
 * the editor page's: F0 7D 44 4D 02 F7, what it follows: F0 7D 44 4D 02 patch(2) lock sum(2) on page octave+2 volume
 * banks version.. F7
 * (on: as above, and from bit 4 the boot, BOOT_*; patch 16383: the display shows none; lock: the bank lock's point is lit; sum: edit_sum, so that it asks for the edit
 * buffer only when it changed), and F0 7D 44 4D 03 patch(2) F7, names: F0 7D 44 4D 03 patch(2) bank.. 0A name.. F7;
 * F0 7D 44 4D 04 on F7 turns Link on or off, as its page does (answered as 02; kept once SETTINGS are saved there);
 * F0 7D 44 4D 05 F7, the edit buffer, without the OS and its queue: F0 7D 44 4D 05 134 bytes, low nibble then high, F7;
 * F0 7D 44 4D 06 ..: the player's ROMs (ui/romload.h);
 * F0 7D 44 4D 07 F7, the extras' settings, and F0 7D 44 4D 07 number value(2) F7 sets one first (EX_KEPT 1 keeps the
 * player's own, and the instrument's, for the next start): F0 7D 44 4D 07 value(2).. F7, a value a number, PF_* and EX_*;
 * F0 7D 44 4D 08 program(2) .. F7, the extras of a preset, 0 to 199, or with 16383 for the program the ones in use:
 * nothing more asks for them, 00 takes the preset's away, 01 on value(2).. (on: 1 the arpeggiator, 4 the chords; a value
 * a PF_*) writes them for the sound the preset has now. Answered F0 7D 44 4D 08 program(2) has on value(2).. F7;
 * F0 7D 44 4D 09 program(2) F7, SAVE: the edit buffer and the extras in use into that preset, which plays then. Answered
 * when it is done: F0 7D 44 4D 09 program(2) ok F7.
 * F0 7D 44 4D 0B bank F7, a RAM bank, 0 or 1, as it came from the factory: answered the same when it is done.
 * F0 7D 44 4D 10 .. is a preset's extras in a file (web/calpreset.mjs): never for the FM-1, which ignores it */
#define OUR_ID0 0x7D
#define OUR_ID1 0x44
#define OUR_ID2 0x4D

#define EDIT_BUFFER 0x1237u              /* the OS's edit buffer in the RAM, the SysEx's bytes in order */
static int32_t shown_program(void);
static const char *patch_name(int32_t p);
static void env1_sustain(uint8_t v);

static void display_digits(char d[4], uint8_t *dp)   /* the OS's three digits and where the point is (0 none) */
{
    char t[8];
    int i = 0, k = 0;
    t[0] = 0;
    if (!stopped)
        mx_display(&synth.m, t);
    *dp = 0;
    d[0] = d[1] = d[2] = ' ';
    d[3] = 0;
    while (t[i] && k < 3) {
        if (t[i] == '.') {
            if (k)
                *dp = (uint8_t)k;
        } else {
            d[k++] = t[i];
        }
        i++;
    }
}

static uint8_t extras_on(void)
{
    return (uint8_t)((pages.arp_on ? 1 : 0) | (pages.seq_on ? 2 : 0) | (pages.chord_on ? 4 : 0) | (set.link ? 8 : 0));
}

static const char *version_text(void)
{
    return APP_VERSION[0] >= '0' && APP_VERSION[0] <= '9' ? APP_VERSION : NEXT_VERSION " DEV";
}

static uint32_t edit_sum(void)           /* of the edit buffer's sound, 14 bits: each byte by its place */
{
    uint32_t i, s = 0;
    for (i = PATCH_FIRST; !stopped && i < PATCH_N; i++)
        s += (i + 1u) * synth.m.ram[EDIT_BUFFER + i];
    return s & 0x3FFFu;
}

static const char *bank_name(uint32_t b)     /* ours, or 0: the player's patch ROM says none */
{
    return b < MX_RAM_BANKS || (own_window && b < MX_OWN_BANKS) ? MX_BANK_NAME[b] : 0;
}

static uint32_t ascii(uint8_t *r, uint32_t n, const char *s)
{
    while (s && *s)
        r[n++] = (uint8_t)(*s++ & 0x7F);
    return n;
}

static int editor_sysex(const uint8_t *p, uint32_t n)   /* 02 to 05 */
{
    uint8_t r[6 + 2 * PATCH_N] = {0xF0, OUR_ID0, OUR_ID1, OUR_ID2, p[3]};
    uint32_t i = 5, v;
    if (p[3] == 0x04 && n == 5u && p[4] <= 1u) {
        set.link = pages.link = p[4];
        r[4] = 0x02;
    }
    if (r[4] == 0x02) {
        char d[4];
        uint8_t dp;
        int32_t shown = shown_program();
        display_digits(d, &dp);
        v = shown < 0 ? 0x3FFFu : (uint32_t)shown;
        r[i++] = (uint8_t)(v >> 7), r[i++] = (uint8_t)(v & 0x7F);
        r[i++] = dp;
        v = edit_sum();
        r[i++] = (uint8_t)(v >> 7), r[i++] = (uint8_t)(v & 0x7F);
        r[i++] = (uint8_t)(extras_on() | boot_state << 4);
        r[i++] = (uint8_t)pages.page;
        r[i++] = (uint8_t)(set.octave + 2);
        r[i++] = (uint8_t)volume_midi();
        r[i++] = (uint8_t)(programs() / 100);
        i = ascii(r, i, version_text());
    } else if (p[3] == 0x03 && n == 6u && ((uint32_t)p[4] << 7 | p[5]) < MX_PATCHES) {
        v = (uint32_t)p[4] << 7 | p[5];
        r[i++] = p[4], r[i++] = p[5];
        i = ascii(r, i, bank_name(v / 100u));
        r[i++] = 0x0A;
        i = ascii(r, i, patch_name((int32_t)v));
    } else if (p[3] == 0x05 && !stopped) {
        for (v = 0; v < PATCH_N; v++) {
            uint8_t b = synth.m.ram[EDIT_BUFFER + v];
            r[i++] = b & 15u, r[i++] = b >> 4;
        }
    } else {
        return 0;
    }
    r[i++] = 0xF7;
    plat_sysex_send(r, i);
    return 1;
}

static void splash_open(void)            /* the boot screen again, from the next frame */
{
    splash_on = splash_fresh = 1;
    splash_until = plat_ms() + SPLASH_READY_MS;
}

/* the ROM loader's frames (ui/romload.h): silent while the flash changes, and the board started again after */
static int loader_sysex(const uint8_t *p, uint32_t n)
{
    uint8_t r[RL_REPLY + 2] = {0xF0};
    int ev, len = rl_sysex(&loader, p, n, r + 1, &ev);
    if (len < 0)
        return 0;
    loader_ms = plat_ms();
    if (ev == RL_EV_STOP) {
        board_stop();
        boot_state = BOOT_LOADING;
        splash_open();
    }
    r[1 + len] = 0xF7;
    plat_sysex_send(r, (uint32_t)len + 2u);
    if (ev == RL_EV_DONE) {
        board_start();
        splash_open();
    }
    return 1;
}

static void loader_frame(uint32_t now)   /* a load cut short (the cable, the page closed): the ROMs there are */
{
    if (boot_state != BOOT_LOADING || now - loader_ms < LOADER_WAIT_MS)
        return;
    loader.receiving = 0;
    board_start();
}

/* the extras' settings by number: ui/perform.h's PF_*, then these */
enum { EX_OCTAVE = PF_NFIELD, EX_ARP, EX_SEQ, EX_CHORD, EX_KEPT, EX_CLOCK, EX_PRESET, EX_IGNORE, NEX };
/* EX_CLOCK: 0 its own tempo, 1 MIDI clock's, 2 Link's; EX_PRESET: 0 the preset has no extras, 1 others, 2 the ones in use;
 * EX_IGNORE: the presets' are not used */
static void arpeggio(int on);
static void chords(int on);
static void sequencer(int on);
static void octave(int32_t o);
static void page_save(void);
static void presets_ignore(int on);
static void keys_up(void);
static void extras_put(const px_set_t *s);
static int save_begin(int32_t to, int editor);
static void recall_bank(int bank);

static int preset_state(void)            /* EX_PRESET */
{
    const px_set_t now = extras_now();
    px_set_t s;
    return stopped || !preset_extras(program_playing(), &s) ? 0 : px_same(&s, &now) ? 2 : 1;
}

static int extra_get(int f)
{
    switch (f) {
    case EX_OCTAVE: return set.octave + 2;
    case EX_ARP: return pages.arp_on;
    case EX_SEQ: return pages.seq_on;
    case EX_CHORD: return pages.chord_on;
    case EX_KEPT: return settings_kept();
    case EX_CLOCK: return pages.link_state == LINK_FOLLOW ? 2 : pages.ext ? 1 : 0;
    case EX_PRESET: return preset_state();
    case EX_IGNORE: return set.ignore;
    default: return pf_get(&pages.cfg, f);
    }
}

static void extra_set(int f, int v)
{
    if (f < PF_NFIELD) {
        if (pf_set(&pages.cfg, f, v))
            pf_config(&perf, &pages.cfg);
        return;
    }
    if (v == extra_get(f))
        return;
    switch (f) {
    case EX_OCTAVE: octave(v - 2); break;
    case EX_ARP: arpeggio(v != 0); break;
    case EX_SEQ: sequencer(v != 0); break;
    case EX_CHORD: chords(v != 0); break;
    case EX_KEPT:
        if (v)
            page_save();
        break;
    case EX_IGNORE: presets_ignore(v != 0); break;
    default: break;
    }
}

static int extras_sysex(const uint8_t *p, uint32_t n)   /* 07 */
{
    uint8_t r[6 + 2 * NEX] = {0xF0, OUR_ID0, OUR_ID1, OUR_ID2, 0x07};
    uint32_t i = 5;
    int f;
    if (n != 4u && (n != 7u || p[4] >= NEX))
        return 0;
    if (n == 7u && !stopped)
        extra_set(p[4], p[5] << 7 | p[6]);
    for (f = 0; f < NEX; f++) {
        int v = extra_get(f);
        r[i++] = (uint8_t)(v >> 7 & 0x7F), r[i++] = (uint8_t)(v & 0x7F);
    }
    r[i++] = 0xF7;
    plat_sysex_send(r, i);
    return 1;
}

#define IN_USE 0x3FFFu                   /* a program's number: the extras in use */
#define PRESET_SET (8u + 2u * PF_NFIELD)

static int preset_sysex(const uint8_t *p, uint32_t n)   /* 08 */
{
    uint8_t r[10 + 2 * PF_NFIELD] = {0xF0, OUR_ID0, OUR_ID1, OUR_ID2, 0x08, p[4], p[5]};
    const uint32_t v = n < 6u ? MX_PATCHES : (uint32_t)p[4] << 7 | p[5];
    uint32_t i = 7;
    px_set_t s;
    int f, has;
    if (stopped || (v >= (uint32_t)(n == 6u ? (int32_t)MX_PATCHES : PRESETS) && v != IN_USE))
        return 0;                            /* (any preset's may be asked for, a RAM bank's written) */
    if (n == 7u && p[6] == 0 && v != IN_USE) {
        px_remove(preset_rec((int32_t)v), preset_sound((int32_t)v));
        px_dirty[v / 100u] = 1;
    } else if (n == PRESET_SET && p[6] == 1) {
        pf_defaults(&s.cfg);
        s.on = p[7] & (PX_ARP | PX_CHORD);
        for (f = 0; f < PF_NFIELD; f++)
            if (!pf_set(&s.cfg, f, p[8 + 2 * f] << 7 | p[9 + 2 * f]))
                return 0;
        if (v == IN_USE) {
            extras_put(&s);
            px_taken(&use);
        } else {
            px_pack(preset_rec((int32_t)v), &s, preset_sound((int32_t)v));
            px_dirty[v / 100u] = 1;
        }
    } else if (n != 6u) {
        return 0;
    }
    s = extras_now();
    has = v == IN_USE || preset_extras((int32_t)v, &s);
    r[i++] = (uint8_t)has;
    r[i++] = has ? s.on : 0;
    for (f = 0; f < PF_NFIELD; f++) {
        int value = has ? pf_get(&s.cfg, f) : 0;
        r[i++] = (uint8_t)(value >> 7), r[i++] = (uint8_t)(value & 0x7F);
    }
    r[i++] = 0xF7;
    plat_sysex_send(r, i);
    return 1;
}

static void save_answer(int32_t p, int ok)
{
    uint8_t r[9] = {0xF0, OUR_ID0, OUR_ID1, OUR_ID2, 0x09, (uint8_t)(p >> 7), (uint8_t)(p & 0x7F), (uint8_t)ok, 0xF7};
    plat_sysex_send(r, sizeof r);
}

static int restore_sysex(const uint8_t *p, uint32_t n)   /* 0B */
{
    const uint8_t r[7] = {0xF0, OUR_ID0, OUR_ID1, OUR_ID2, 0x0B, p[4], 0xF7};
    if (stopped || n != 5u || p[4] >= MX_RAM_BANKS || save_busy())
        return 0;
    restore_bank(p[4]);
    plat_sysex_send(r, sizeof r);
    return 1;
}

static int save_sysex(const uint8_t *p, uint32_t n)   /* 09 */
{
    const int32_t to = n == 6u ? p[4] << 7 | p[5] : PRESETS;
    if (stopped || to >= PRESETS)
        return 0;
    if (!save_begin(to, 1))
        save_answer(to, 0);
    return 1;
}

int app_sysex(const uint8_t *p, uint32_t n)      /* main loop: p between F0 and F7 */
{
    static uint32_t decay_ms = 0u - 1000u;       /* ENV 1's last decay from outside, and when */
    static uint8_t decay_in;
    uint8_t frame[700];
    if (loader_sysex(p, n))
        return 1;
    if (n >= 4 && p[0] == OUR_ID0 && p[1] == OUR_ID1 && p[2] == OUR_ID2 && p[3] == 0x01) {
        uint8_t r[38];
        uint32_t ld = load_pm, mx = load_max_pm, x = plat_xruns();
        char d[4];
        uint8_t dp;
        struct worst_s w = worst;            /* (then the next render's) */
        load_max_pm = 0;
        display_digits(d, &dp);
        r[0] = 0xF0, r[1] = OUR_ID0, r[2] = OUR_ID1, r[3] = OUR_ID2, r[4] = 0x01;
        r[5] = (uint8_t)(ld >> 7 & 0x7F), r[6] = (uint8_t)(ld & 0x7F);
        r[7] = (uint8_t)(mx >> 7 & 0x7F), r[8] = (uint8_t)(mx & 0x7F);
        r[9] = (uint8_t)(plat_cpu_pct() & 0x7F);
        r[10] = (uint8_t)(x >> 7 & 0x7F), r[11] = (uint8_t)(x & 0x7F);
        r[12] = (uint8_t)(synth.voices_on & 0x3F);
        r[13] = (uint8_t)boot_state;
        r[14] = (uint8_t)d[0], r[15] = (uint8_t)d[1], r[16] = (uint8_t)d[2], r[17] = dp;
        r[18] = (uint8_t)(plat_cpu2_on() & 1);
        r[19] = (uint8_t)(plat_cpu2_gave_up() & 0x7F);
        r[20] = (uint8_t)(synth.m.acia.lost & 0x7F);
#define FIELD14(at, v) (r[at] = (uint8_t)((v) > 0x3FFFu ? 0x7F : (v) >> 7 & 0x7F), \
                        r[(at) + 1] = (uint8_t)((v) > 0x3FFFu ? 0x7F : (v) & 0x7F))
        FIELD14(21, w.board);
        FIELD14(23, w.voices);
        FIELD14(25, w.wait);
        FIELD14(27, w.run);
        FIELD14(29, w.ctl);
        FIELD14(31, w.steps);
        FIELD14(33, w.looks);
#undef FIELD14
        r[35] = extras_on();
        r[36] = (uint8_t)pages.page;
        r[37] = 0xF7;
        plat_sysex_send(r, sizeof r);
        return 1;
    }
    if (n >= 4 && p[0] == OUR_ID0 && p[1] == OUR_ID1 && p[2] == OUR_ID2)
        return p[3] == 0x07   ? extras_sysex(p, n)
               : p[3] == 0x08 ? preset_sysex(p, n)
               : p[3] == 0x09 ? save_sysex(p, n)
               : p[3] == 0x0B ? restore_sysex(p, n)
                              : editor_sysex(p, n);
    /* only Oberheim's (10 06: the Matrix-6, 6R and 1000), so the platform's frames and the updater's handshake
     * (F0 00 32 45 ...) reach it */
    if (stopped || n < 2u || p[0] != 0x10 || p[1] != 0x06 || n + 2u > sizeof frame)
        return 0;
    frame[0] = 0xF0;
    memcpy(frame + 1, p, n);
    if (n == 5u && p[2] == 0x06 && p[3] == 53) {     /* ENV 1's sustain, past the OS's slip (patch_message) */
        env1_sustain(p[4]);
        frame[4] = 52;                       /* (a decay just sent may still wait for the OS) */
        frame[5] = plat_ms() - decay_ms < 1000u ? decay_in : synth.m.ram[EDIT_BUFFER + PATCH_ENV1_DECAY];
    } else if (n == 5u && p[2] == 0x06 && p[3] == 52) {
        decay_in = p[4];
        decay_ms = plat_ms();
    } else if (n == 4u && p[2] == 0x0A) {
        recall_bank(p[3]);
    } else if (p[2] == 0x04) {
        dump_seen();
    }
    frame[n + 1] = 0xF7;
    to_board(frame, n + 2u);                /* (no room: dropped, as a full MIDI input would) */
    return 1;
}

/* what the OS sends (its dumps), out over USB: SysEx gathered whole, other messages as they come */
static struct {
    uint8_t buf[640];
    uint32_t n;
    uint8_t in_sysex, st, need, got, d1;
} out;

static void board_out(void)
{
    uint8_t b;
    int i;
    for (i = 0; i < 512 && mx_midi_take(&synth.m, &b); i++) {
        if (b == 0xF0) {
            out.in_sysex = 1;
            out.n = 0;
        }
        if (out.in_sysex) {
            if (out.n < sizeof out.buf)
                out.buf[out.n++] = b;
            if (b == 0xF7) {
                out.in_sysex = 0;
                dump_seen();
                plat_sysex_send(out.buf, out.n);
            }
            continue;
        }
        if (b & 0x80) {
            out.st = b;
            out.need = (b & 0xE0u) == 0xC0u ? 1u : 2u;
            out.got = 0;
            continue;
        }
        if (!out.st)
            continue;
        if (++out.got == 1)
            out.d1 = b;
        if (out.got == out.need) {
            plat_midi_send((uint32_t)out.st >> 4 | (uint32_t)out.st << 8 | (uint32_t)out.d1 << 16
                               | (out.need == 2u ? (uint32_t)b << 24 : 0u), TO_USB);
            out.got = 0;
        }
    }
}

/* ------------------------------------------------------------------ the panel --- */
/* K1 .. K4 on the main screen: the edit buffer's bytes ($7237 + n) */
typedef struct {
    const char *name;
    uint8_t byte;
    int8_t lo, hi;
} knob_t;
static const knob_t KNOBS[4] = {
    {"FREQ", 26, 0, 127},            /* VCF frequency */
    {"RES", 27, 0, 63},              /* VCF resonance */
    {"ENV1", 90, -63, 63},           /* VCF frequency by ENV 1 */
    {"REL", 63, 0, 63},              /* ENV 2's release (VCA 2's envelope) */
};

static struct {
    uint32_t keys;                       /* held at the last input */
    uint32_t btn;
    uint8_t prs_sent;                    /* the channel pressure last sent */
    int32_t want;                        /* the program PRESET / SEL chose, 0 .. 999; -1 none pending */
    uint32_t want_ms;
    int32_t sent;                        /* the program just sent, shown until the OS has it; -1 none */
    int last_knob;
    char msg[2][24];
    uint32_t msg_until;
    uint32_t last_input_ms;
    int redraw;
    uint8_t sel_used;                    /* SEL held and PRESET turned: its release is no tap */
} ui;

/* the patch being edited is the OS's own edit buffer; pages.patch.v follows it, but for what was just turned here and
 * waits to be told to the OS (edits_send) */
static struct {
    uint8_t dirty[PATCH_N];
    uint32_t n, at;                      /* how many wait; where the last one was sent from */
    uint32_t ms, sent_ms, gap_ms;        /* the last turn; the last message, and the time it takes the OS */
} edit;
#define EDIT_SETTLE_MS 300u              /* the OS has an edit in its buffer by then */

static int panel_quiet(uint32_t ms) { return !ui.keys && plat_ms() - ui.last_input_ms > ms; }

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1500u;
    ui.redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        text_cat(t, " ");
        text_cat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}

/* the program the OS shows (its digits: bank, then the number), or -1. After a start the digits are the OS's version
 * for some 256 engine runs (three seconds): until then, the program it starts on, from its RAM */
#define VERSION_RUNS 270u
static int32_t shown_program(void)
{
    char d[4];
    uint8_t dp;
    if (stopped)
        return -1;
    if (synth.m.runs < VERSION_RUNS)
        return program_playing();
    display_digits(d, &dp);
    if (d[0] < '0' || d[0] > '9' || d[1] < '0' || d[1] > '9' || d[2] < '0' || d[2] > '9')
        return -1;
    return (d[0] - '0') * 100 + (d[1] - '0') * 10 + (d[2] - '0');
}

static void patch_digits(int32_t p, char t[4])   /* as the instrument's: the bank, then the patch in it ("005") */
{
    t[0] = (char)('0' + p / 100 % 10);
    t[1] = (char)('0' + p / 10 % 10);
    t[2] = (char)('0' + p % 10);
    t[3] = 0;
}

static void text_up(char *d, const char *s, uint32_t size)   /* in capitals: the display and the fonts have no others */
{
    uint32_t i;
    for (i = 0; i + 1u < size && s[i]; i++)
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 'a' + 'A' : s[i]);
    d[i] = 0;
}

/* a preset's name, or 0: a RAM bank's sound that is no longer ours has none, nor has the player's patch ROM */
static const char *patch_name(int32_t p)
{
    return !stopped && preset_ours(p) ? MX_PRESET_NAME[p] : 0;
}

static void patch_text(int32_t p, char *t)       /* "205 OBXA-B8": its number, and its name when it has one */
{
    const char *name = patch_name(p);
    patch_digits(p, t);
    if (name) {
        text_cat(t, " ");
        text_up(t + 4, name, MX_NAME_LEN + 1u);
    }
}

/* the extras of the program the OS plays. It changes its program at a bank select too (op 0A: the same number in that
 * bank, for a moment when a program change follows), so after either the program asked for is waited for */
static struct {
    int32_t prog;                        /* whose extras were last looked for; -1 none yet */
    int asked, bank, n;                  /* what was asked of the OS: its bank, or -1; its number in the bank, or -1 */
    uint32_t until, seen;                /* waited for until then; programs_in as last seen */
} recall;

static void recall_ask(int bank, int n, uint32_t ms)
{
    recall.asked = 1;
    recall.bank = bank;
    recall.n = n;
    recall.until = plat_ms() + ms;
}
static int recall_waits(void) { return recall.asked; }
static void recall_again(void) { recall.prog = -1; }
static void recall_bank(int bank) { recall_ask(bank, -1, 300u); }

static void recall_reset(void)
{
    recall.prog = -1;
    recall.asked = 0;
    recall.seen = programs_in;
}

static void program_send(int32_t p)      /* the bank (the OS's SysEx 0A), then a program change */
{
    uint8_t m[8] = {0xF0, 0x10, 0x06, 0x0A, (uint8_t)(p / 100), 0xF7, (uint8_t)(0xC0 | MIDI_CH), (uint8_t)(p % 100)};
    to_board(m, sizeof m);
    recall_ask((int)(p / 100), (int)(p % 100), 1000u);
    memset(&edit, 0, sizeof edit);       /* (what was not told yet was the old patch's) */
}

static void edits_follow(uint32_t now)   /* the values as the OS has them: a new patch, an edit from the computer */
{
    if (edit.n || now - edit.ms < EDIT_SETTLE_MS)
        return;
    memcpy(pages.patch.v + PATCH_FIRST, synth.m.ram + EDIT_BUFFER + PATCH_FIRST, PATCH_N - PATCH_FIRST);
}

static void edited(int byte, uint32_t now)
{
    if (!edit.dirty[byte])
        edit.n++;
    edit.dirty[byte] = 1;
    edit.ms = now;
}

/* ENV 1's sustain, which the 1.11 OS cannot be told (patch_message): into the edit buffer, before a message that makes
 * the OS read ENV 1 again */
static void env1_sustain(uint8_t v)
{
    synth.m.ram[EDIT_BUFFER + PATCH_ENV1_SUSTAIN] = v & 63u;
}

static void edits_send(uint32_t now)     /* one value, the newest, when the OS is done with the last: no queue */
{
    uint8_t m[9];
    int n;
    if (!edit.n || now - edit.sent_ms < edit.gap_ms)
        return;
    while (!edit.dirty[edit.at])
        edit.at = (edit.at + 1u) % PATCH_N;
    n = patch_message(&pages.patch, (int)edit.at, m);
    if (n && !to_board(m, (uint32_t)n))
        return;
    if (edit.at == PATCH_ENV1_SUSTAIN)
        env1_sustain((uint8_t)pages.patch.v[PATCH_ENV1_SUSTAIN]);
    edit.dirty[edit.at] = 0;
    edit.n--;
    edit.ms = edit.sent_ms = now;
    edit.gap_ms = patch_pace((int)edit.at);
    edit.at = (edit.at + 1u) % PATCH_N;
}

static void knob_turn(int k, int32_t e, uint32_t now)
{
    int8_t *v = &pages.patch.v[KNOBS[k].byte];
    char t[12];
    *v = (int8_t)clamp(*v + e, KNOBS[k].lo, KNOBS[k].hi);
    edited(KNOBS[k].byte, now);
    ui.last_knob = k;
    int_text(*v, t);
    app_say(KNOBS[k].name, t);
}

/* SAVE: the edit buffer and the extras in use into a preset of banks 0 and 1 (2 .. 9 are the patch ROM's). On the panel a
 * first press shows where, PRESET, ALGO and SELECT change it and a second writes; the editor gives the preset. The OS
 * stores its edit buffer itself (op 0E, behind everything it was told); the extras are tied to the sound once its record
 * is there. The record is turned around first, so that the OS is seen to write it whatever was there; no dump is asked
 * for: one takes the OS more than the sound leaves, 130 ms of breaks with six voices on */
enum { SAVE_NO, SAVE_CHOOSING, SAVE_EDITS, SAVE_STORED };
#define SAVE_CHOICE_MS 10000u
#define SAVE_WAIT_MS 3000u
#define SAVE_SETTLE_MS 30u               /* the record is whole when it has been still this long (the OS takes 1 ms) */
static struct {
    int state;
    int32_t to, from;                    /* the preset, and the program it was asked on */
    uint8_t chosen;                      /* a place was chosen: from banks 2 .. 9 there is none to begin with */
    uint8_t editor, has;                 /* asked by the editor; there are extras to write */
    px_set_t extras;
    uint32_t until, wrote_ms;
    uint8_t was[MX_RECORD_BYTES], seen[MX_RECORD_BYTES];   /* the record before, and as last seen */
} save;

static int save_busy(void) { return save.state > SAVE_CHOOSING; }

static void save_end(int ok)
{
    char t[4];
    if (!ok && save.state == SAVE_STORED)
        memcpy(preset_sound(save.to), save.was, sizeof save.was);
    save.state = SAVE_NO;
    patch_digits(save.to, t);
    app_say(ok ? "SAVED" : "NOT SAVED", t);
    if (ok) {
        px_rec_t *r = preset_rec(save.to);
        memset(r, 0, sizeof *r);
        if (save.has)
            px_pack(r, &save.extras, preset_sound(save.to));
        px_dirty[save.to / 100] = 1;
        keep.saved = 1;
        if (!set.ignore)
            px_taken(&use);
        if (save.to != save.from)
            program_send(save.to);
    }
    if (save.editor)
        save_answer(save.to, ok);
}

static void save_store(uint32_t now)
{
    const uint8_t m[8] = {0xF0, 0x10, 0x06, 0x0E, (uint8_t)(save.to % 100), (uint8_t)(save.to / 100), 0x00, 0xF7};
    uint8_t *record = preset_sound(save.to);
    uint32_t i;
    memcpy(save.was, record, sizeof save.was);
    for (i = 0; i < MX_RECORD_BYTES; i++)
        record[i] = save.seen[i] = (uint8_t)~save.was[i];
    save.state = SAVE_STORED;
    save.until = now + SAVE_WAIT_MS;
    save.wrote_ms = 0;
    if (!to_board(m, sizeof m))
        save_end(0);
}

static void save_look(uint32_t now)      /* whether the OS has written the record */
{
    const uint8_t *record = preset_sound(save.to);
    if (memcmp(save.seen, record, sizeof save.seen) != 0) {
        memcpy(save.seen, record, sizeof save.seen);
        save.wrote_ms = now ? now : 1u;
    } else if (save.wrote_ms && now - save.wrote_ms >= SAVE_SETTLE_MS) {
        save_end(1);
    }
}

static int save_begin(int32_t to, int editor)    /* 0: one is under way */
{
    char t[4];
    if (save.state > SAVE_CHOOSING)
        return 0;
    save.state = SAVE_EDITS;
    save.to = to;
    save.from = program_playing();
    save.editor = (uint8_t)editor;
    save.until = plat_ms() + SAVE_WAIT_MS;
    save.extras = extras_now();
    save.has = (uint8_t)(!set.ignore || preset_extras(save.from, &save.extras));   /* (ignored: the preset's go along) */
    patch_digits(to, t);
    app_say("SAVING", t);
    return 1;
}

static void save_frame(uint32_t now)
{
    if (save.state == SAVE_NO)
        return;
    if ((int32_t)(now - save.until) >= 0) {
        if (save.state == SAVE_CHOOSING)
            save.state = SAVE_NO;
        else
            save_end(0);
        return;
    }
    if (save.state == SAVE_STORED)
        save_look(now);
    else if (save.state == SAVE_EDITS && !edit.n && now - edit.ms >= EDIT_SETTLE_MS && keep.state != RS_SNAP)   /* (the knobs' last turns told first) */
        save_store(now);
}

static void save_say(uint32_t now)       /* where it would go, until it is chosen */
{
    char t[5 + MX_NAME_LEN];
    patch_text(save.to, t);
    app_say(save.chosen ? "SAVE TO" : "TURN PRESET", save.chosen ? t : "SAVE IN 0-199");
    ui.last_knob = -1;
    ui.msg_until = save.until = now + SAVE_CHOICE_MS;
}

static void save_cancel(void)
{
    if (save.state != SAVE_CHOOSING)
        return;
    save.state = SAVE_NO;
    ui.msg_until = 0;
    ui.redraw = 1;
}

static void save_press(uint32_t now)
{
    const int32_t p = program_playing();
    if (save.state == SAVE_CHOOSING && save.chosen) {
        save_begin(save.to, 0);
        return;
    }
    if (save.state > SAVE_CHOOSING || ui.want >= 0 || p < 0)     /* (a program still being chosen) */
        return;
    if (save.state == SAVE_NO) {
        save.state = SAVE_CHOOSING;
        save.chosen = p < PRESETS;
        save.to = p < PRESETS ? p : p % 100;
        ui.sent = -1;
    }
    save_say(now);
}

static void extras_put(const px_set_t *s)        /* in use from now on */
{
    const px_set_t now = extras_now();
    const uint8_t turned = now.on ^ s->on;
    if (px_same(&now, s))
        return;
    if (turned)
        keys_up();
    pages.cfg = s->cfg;
    pages.arp_on = (s->on & PX_ARP) != 0;
    pages.chord_on = (s->on & PX_CHORD) != 0;
    pf_config(&perf, &pages.cfg);
    if (turned & PX_ARP)
        pf_arp(&perf, pages.arp_on);
    if (turned & PX_CHORD)
        pf_chord(&perf, pages.chord_on);
}

static void recall_frame(uint32_t now)   /* a program reached: its extras, or the player's own */
{
    int32_t p = program_playing();
    px_set_t live, preset;
    if (programs_in != recall.seen) {
        recall.seen = programs_in;
        recall_ask(recall.asked ? recall.bank : -1, program_in % 100, 500u);
    }
    if (p < 0 || save.state > SAVE_CHOOSING)
        return;
    if (recall.asked) {
        const int32_t at = ram_program(synth.m.ram);
        const int there = at >= 0 && recall.n == at % 100 && (recall.bank < 0 ? p / 100 : recall.bank) == at / 100;
        if (!there && (dumping || (int32_t)(now - recall.until) < 0))
            return;
        if (there)
            p = at;
        recall.asked = 0;
        if (there)
            recall.prog = -1;                /* (the one playing chosen again: the OS loads its sound again too) */
    }
    if (p == recall.prog)
        return;
    recall.prog = p;
    live = extras_now();
    px_arrive(&use, !set.ignore && preset_extras(p, &preset) ? &preset : 0, &live);
    extras_put(&live);
}

static void presets_ignore(int on)
{
    set.ignore = pages.ignore = on != 0;
    if (on) {
        px_set_t live = extras_now();
        px_leave(&use, &live);
        extras_put(&live);
    } else {
        recall.prog = -1;
    }
}

static void program_step(int32_t d, uint32_t now)
{
    int32_t p = ui.want >= 0 ? ui.want : shown_program();
    char t[5 + MX_NAME_LEN];
    if (save.state == SAVE_CHOOSING) {       /* where to save */
        save.to = ((save.to + d) % PRESETS + PRESETS) % PRESETS;
        save.chosen = 1;
        save_say(now);
        return;
    }
    if (save.state != SAVE_NO)
        return;
    if (p < 0)
        p = 0;
    p = (p + d + 4 * programs()) % programs();
    ui.want = p;
    ui.want_ms = now;
    patch_text(p, t);
    app_say("PATCH", t);
}

static uint8_t key_note[NKEYS];          /* what each held key plays, + 1; 0 nothing */
static uint32_t rec_down;                /* REC held: a key pressed sets the chords' key */
static int rec_keyed;                    /* it did: REC's release does nothing more */

static void key_up(uint32_t k)
{
    if (key_note[k])
        pf_key(&perf, key_note[k] - 1, 0);
    key_note[k] = 0;
}

static void keys_up(void)                /* before a change of what they play: a held key sounds again when pressed */
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++)
        key_up(k);
}

static void ui_reset(void)               /* at each start of the board (the host's restarts keep the statics) */
{
    ui.want = ui.sent = -1;
    ui.last_knob = -1;
    save.state = SAVE_NO;
    recall_reset();
    memset(&edit, 0, sizeof edit);
    memset(key_note, 0, sizeof key_note);
    memset(&out, 0, sizeof out);
}

static void chords(int on)
{
    keys_up();
    pages.chord_on = on;
    pf_chord(&perf, on);
    app_say("CHORDS", on ? "ON" : "OFF");
}

static void key_down(uint32_t k, uint8_t velocity)
{
    int32_t n = 53 + (int32_t)k;
    if (rec_down) {
        pages.cfg.chord.key = (uint8_t)(n % 12);
        pf_config(&perf, &pages.cfg);
        rec_keyed = 1;
        if (!pages.chord_on)
            chords(1);
        pages.page = PAGE_CHORD;
        pages.sel[PAGE_CHORD] = CHORDF_KEY;
        app_say("KEY", pages_key_name(n));
        return;
    }
    n = clamp(n + 12 * set.octave, 0, 127);
    key_note[k] = (uint8_t)(n + 1);
    pf_key(&perf, n, velocity ? velocity : 1);
}

static void arpeggio(int on)
{
    keys_up();
    pages.arp_on = on;
    pf_arp(&perf, on);
    app_say("ARP", on ? "ON" : "OFF");
}

static void sequencer(int on)
{
    pages.seq_on = on;
    pf_seq(&perf, on);
    app_say("SEQ", on ? "PLAY" : "STOP");
}

/* ARP and REC: on, with its page; on its page, off; elsewhere, its page */
static void feature(int page, int on, void (*turn)(int on))
{
    if (on && pages.page != page) {
        pages.page = page;
        ui.msg_until = 0;
        return;
    }
    turn(!on);
    pages.page = on ? PAGE_MAIN : page;
}

static void page_toggle(int page)
{
    pages.page = pages.page == page ? PAGE_MAIN : page;
    ui.msg_until = 0;
}

static void patch_page(int first, int last)   /* the first of these sections; from one of them the next */
{
    int g = pages.patch.group;
    pages.patch.group = (uint8_t)(pages.page == PAGE_PATCH && g >= first && g <= last ? (g < last ? g + 1 : first)
                                                                                         : first);
    pages.page = PAGE_PATCH;
    ui.msg_until = 0;
}

static void octave(int32_t o)
{
    char t[4];
    keys_up();
    set.octave = pages.octave = (int8_t)clamp(o, -2, 2);
    t[0] = set.octave < 0 ? '-' : '+';
    t[1] = (char)('0' + (set.octave < 0 ? -set.octave : set.octave));
    t[2] = 0;
    app_say("OCTAVE", t);
}

static void page_turn(int knob, int32_t e, uint32_t now)   /* a page's setting, or the patch's */
{
    char name[24], value[24];
    if (pages.page == PAGE_PATCH) {
        int byte = patch_turn(&pages.patch, knob, (int)e);
        if (byte < 0)
            return;
        edited(byte, now);
    } else {
        if (!pages_turn(&pages, knob, (int)e))
            return;
        if (pages.octave != set.octave)
            octave(pages.octave);
        set.link = pages.link;
        if (pages.ble == set.ble_off) {
            set.ble_off = !pages.ble;
            plat_ble_enable(pages.ble);
        }
        if (pages.ignore != set.ignore)
            presets_ignore(pages.ignore);
        pf_config(&perf, &pages.cfg);
    }
    ui.msg_until = 0;
    if (ann_on()) {                          /* (the screen shows it already) */
        pages_value(&pages, name, value);
        app_say(name, value);
    }
}

static void page_save(void)              /* the instrument's settings, with the player's own extras */
{
    const px_set_t now = extras_now();
    int ok;
    if (!use.in_preset)
        use.own = now;
    set.perform = use.own.cfg;
    ok = settings_save() == 0;
    app_say(ok ? "SETTINGS" : "SAVE", ok ? "SAVED" : "FAILED");
}

static void transport_seen(void)         /* the sequencer started or stopped by MIDI or by Link */
{
    static uint32_t seen;
    if (seen == perf.transport_n)
        return;
    seen = perf.transport_n;
    pages.seq_on = perf.transport_on;
}

static void button(uint32_t k, uint32_t now)
{
    if (save.state == SAVE_CHOOSING && k != B_SAVE) {
        save_cancel();
        if (k == B_HOME)
            return;
    }
    switch (k) {
    case B_OCTDN:
    case B_OCTUP: {
        int dir = k == B_OCTUP ? 1 : -1;
        if (pages.seq_on && !pages.arp_on) {     /* the sequencer transposing: its octave, not the keys' */
            pf_seq_octave(&perf, dir);
        } else if (set.octave + dir >= -2 && set.octave + dir <= 2) {
            octave(set.octave + dir);
            settings_save();
        }
        break;
    }
    case B_SAVE:
        if (pages.page == PAGE_GLOBAL)
            page_save();
        else
            save_press(now);
        break;
    case B_HOME:
        if (pages.page != PAGE_MAIN) {
            pages.page = PAGE_MAIN;
        } else {
            app_panic();
            app_say("ALL NOTES", "OFF");
        }
        break;
    case B_ARP: feature(PAGE_ARP, pages.arp_on, arpeggio); break;
    case B_SEQ: page_toggle(PAGE_SEQ); break;
    case B_GLO: page_toggle(PAGE_GLOBAL); break;
    case B_EDIT: patch_page(PG_DCO1, PG_TRACK); break;
    case B_ENV: patch_page(PG_ENV1, PG_ENV3); break;
    case B_LFO: patch_page(PG_LFO1, PG_LFO2); break;
    case B_FX:                               /* the Matrix has no effects: its modulation matrix */
        if (pages.page == PAGE_PATCH && pages.patch.group == PG_MATRIX)
            pages.page = PAGE_MAIN;
        else
            patch_page(PG_MATRIX, PG_MATRIX);
        break;
    case B_PLAY: sequencer(!pages.seq_on); break;
    default: break;
    }
}

static uint32_t lit_buttons(void)        /* what is on, and the page shown */
{
    static const uint8_t PAGE_BUTTON[NPAGE] = {B_HOME, B_ARP, B_SEQ, B_REC, B_GLO, B_EDIT};
    int g = pages.patch.group, b = PAGE_BUTTON[pages.page];
    uint32_t lit;
    if (pages.page == PAGE_PATCH && g > PG_TRACK)
        b = g == PG_MATRIX ? B_FX : g >= PG_LFO1 ? B_LFO : B_ENV;
    lit = pages.page == PAGE_MAIN ? 0u : 1u << b;
    return lit | (pages.arp_on ? 1u << B_ARP : 0u) | (pages.chord_on ? 1u << B_REC : 0u)
           | (pages.seq_on ? 1u << B_PLAY : 0u);
}

static uint32_t beam_t0;
static int beam_on;
typedef char beam_fits_the_panel[(BEAM_NB == NB && BEAM_NKEYS == NKEYS) ? 1 : -1];

static int beam_lights(uint32_t now)
{
    beam_t b;
    if (!beam_on)
        return 0;
    if (beam_at(now - beam_t0, &b)) {
        plat_lights(b.lit_b, b.lit_k, b.dim_b, b.dim_k, 2);
        plat_lights_mid(b.mid_b, b.mid_k);
        return 1;
    }
    beam_on = 0;
    plat_lights_mid(0, 0);
    plat_lights(0, 0, 0, 0, 0);
    return 0;
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, now = plat_ms();
    uint8_t prs = 0;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit))
            key_down(k, touch_vel(k));
        else if (!(keys & bit) && (ui.keys & bit))
            key_up(k);
        if ((keys & bit) && touch_pressure(k) > prs)
            prs = touch_pressure(k);
    }
    if (prs != ui.prs_sent && (prs > ui.prs_sent + 2u || prs + 2u < ui.prs_sent || !prs)) {
        uint8_t m[2] = {(uint8_t)(0xD0 | MIDI_CH), prs};
        if (to_board(m, 2))
            ui.prs_sent = prs;
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if ((btn & bit) == (ui.btn & bit))
            continue;
        if (k == B_REC) {                        /* a tap: chord mode; held, a key is the chords' key */
            rec_down = btn & bit;
            save_cancel();
            if (rec_down)
                rec_keyed = 0;
            else if (!rec_keyed)
                feature(PAGE_CHORD, pages.chord_on, chords);
        } else if (k == B_SEL) {                 /* a tap: the next bank; held, PRESET chooses it */
            if (btn & bit)
                ui.sel_used = 0;
            else if (!ui.sel_used)
                program_step(100, now);
        } else if (btn & bit) {
            button(k, now);
        }
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        int bank = (btn & 1u << B_SEL) != 0;
        ui.sel_used |= (uint8_t)bank;
        program_step(bank ? e * 100 : e, now);
    }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        if (pages.page != PAGE_MAIN && save.state != SAVE_CHOOSING)
            pages_select(&pages, (int)e);
        else
            program_step(e * 100, now);
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (pages.page != PAGE_MAIN && save.state != SAVE_CHOOSING)
            page_turn(-1, e, now);
        else
            program_step(e * 10, now);
    }
    for (k = 0; k < 4; k++) {
        if ((e = plat_enc((int)(EN_K1 + k))) == 0)
            continue;
        save_cancel();
        if (pages.page == PAGE_SEQ || pages.page == PAGE_CHORD || pages.page == PAGE_PATCH)
            page_turn((int)k, e, now);
        else
            knob_turn((int)k, e, now);
    }
    if (ui.want >= 0 && now - ui.want_ms > 150u) {   /* the program once the turning stops */
        program_send(ui.want);
        ui.sent = ui.want;
        ui.want = -1;
    }
    edits_send(now);
    edits_follow(now);
    if (keys || btn != ui.btn)
        ui.last_input_ms = now;
    ui.keys = keys;
    ui.btn = btn;
    if (!beam_lights(now)) {
        plat_glow(1);
        plat_leds(btn | lit_buttons(), keys);
    }
}

void app_input_only(void)
{
    if (!stopped)
        input();
}

/* ------------------------------------------------------------------ the screen --- */
#define BAND_ROWS 16                     /* every band starts on a multiple, as the panel's parts do */
static mainscr_t drawn;                    /* the main screen as last drawn */
static int drawn_boot;                   /* the boot's state on the boot screen, and its progress */
static int drawn_progress;

static void band_out(int y)              /* the canvas's native pixels to the panel, which takes the high byte first */
{
    uint32_t i;
    for (i = 0; i < 240u * BAND_ROWS; i++)
        cv_px[i] = swap16(cv_px[i]);
    cv_blit(0, (uint32_t)y);
}

static void splash_rows(int from)        /* the boot screen from that row down */
{
    static const uint8_t STATE[] = {[BOOT_INIT] = SPLASH_BOOTING, [BOOT_RUNNING] = SPLASH_READY,
                                    [BOOT_LOADING] = SPLASH_LOADING};
    int y;
    drawn_boot = boot_state;
    drawn_progress = boot_progress();
    for (y = from / BAND_ROWS * BAND_ROWS; y < 240; y += BAND_ROWS) {
        cv_begin(240, BAND_ROWS, C_BLACK);
        splash_draw(cv_px, y, BAND_ROWS, STATE[boot_state], drawn_progress, version_text());
        band_out(y);
    }
}

void app_splash(void)                    /* before app_init: the boot still to come */
{
    boot_state = BOOT_INIT;
    splash_rows(0);
}

/* the patch on the main screen: its bank's number and name as the title, its digits (the point of the bank lock as the
 * instrument shows it) and its name on the display. 0: nothing to name (the player's patch ROM, or not a patch's digits) */
static int display_patch(mainscr_t *p, int32_t n, uint8_t dp)
{
    static char title[MX_OWN_BANKS][8], bar[MX_OWN_BANKS][16];
    const char *bank = n >= 0 ? bank_name((uint32_t)n / 100u) : 0;
    char t[5 + MX_NAME_LEN], *q = p->display;
    uint32_t b = (uint32_t)n / 100u, i;
    if (!bank)
        return 0;
    if (!title[b][0]) {
        memcpy(title[b], "BANK 0", 7);
        title[b][5] = (char)('0' + b);
        text_up(bar[b], bank, sizeof bar[b]);
    }
    p->title = title[b];
    p->bar = bar[b];
    patch_text(n, t);
    for (i = 0; t[i]; i++) {
        *q++ = t[i];
        if (i < 3u && dp == i + 1u)
            *q++ = '.';
    }
    *q = 0;
    return 1;
}

static void display_text(mainscr_t *p, uint32_t now)   /* the message while there is one, else the OS's digits */
{
    const int32_t shown = shown_program();
    char t[sizeof ui.msg[0] + sizeof ui.msg[1] + 2];
    uint32_t i;
    uint8_t dp;
    if (ui.sent == shown || now - ui.want_ms > 1000u)
        ui.sent = -1;
    p->bar = "PATCH";
    if (pages.page == PAGE_MAIN && (ui.want >= 0 || ui.sent >= 0)
        && display_patch(p, ui.want >= 0 ? ui.want : ui.sent, 1)) {   /* being chosen: as it will be shown */
        ui.msg_until = 0;
        return;
    }
    if (ui.msg_until && now < ui.msg_until) {
        t[0] = 0;
        p->bar = "EDIT";
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, ": ");
            text_cat(t, ui.msg[1]);
        }
        for (i = 0; t[i]; i++)
            ;
        if (i > PANEL_DISPLAY_LEN && ui.msg[1][0]) {   /* too long for one line: its first half on the bar */
            p->bar = ui.msg[0];
            t[0] = 0;
            text_cat(t, ui.msg[1]);
        }
    } else {
        char d[4], *q = t;
        display_digits(d, &dp);
        if (pages.page == PAGE_MAIN && display_patch(p, shown, dp))
            return;
        memcpy(t, "PATCH: ", 7);
        q += 7;
        for (i = 0; i < 3u; i++) {
            *q++ = d[i];
            if (dp == i + 1u)
                *q++ = '.';
        }
        *q = 0;
    }
    for (i = 0; i < PANEL_DISPLAY_LEN && t[i]; i++)
        p->display[i] = t[i];
    p->display[i] = 0;
}

static void panel_now(mainscr_t *p, uint32_t now)
{
    static uint32_t load_ms;
    int k;
    memset(p, 0, sizeof *p);
    p->title = APP_NAME;
    display_text(p, now);
    for (k = 0; k < 4; k++) {
        p->knob[k].name = KNOBS[k].name;
        p->knob[k].lo = KNOBS[k].lo;
        p->knob[k].hi = KNOBS[k].hi;
        p->knob[k].value = pages.patch.v[KNOBS[k].byte];
    }
    p->turned = (int8_t)(ui.msg_until && now < ui.msg_until ? ui.last_knob : -1);
    p->voices = (uint8_t)synth.voices_on;
    p->octave = set.octave;
    p->load = drawn.load;
    if (ui.redraw || now - load_ms > 1000u) {
        load_ms = now;
        p->load = (uint8_t)plat_cpu_pct();
    }
    p->ble = FM1B_BLE && plat_ble_connected();
}

static void draw_page(uint32_t now)      /* a page as it is, when it changed; its top gives way to a message */
{
    static pages_t shown;
    static uint32_t msg_shown;
    mainscr_t p;
    int y;
    {
        char t[5 + MX_NAME_LEN];
        int32_t n = ui.want >= 0 ? ui.want : shown_program();
        memset(pages.patch.name, 0, sizeof pages.patch.name);
        if (n >= 0) {
            patch_text(n, t);
            text_cat(pages.patch.name, t);
        }
    }
    pages.ext = perf.seq.ext;
    pages.seq_key = perf.seq.key;
    pages.seq_octave = perf.seq.octave;
    pages.seq_count = pages.page == PAGE_SEQ && pages.seq_on ? perf.seq.count : 0u;
    if (!ui.redraw && msg_shown == ui.msg_until && !memcmp(&shown, &pages, sizeof shown))
        return;
    ui.redraw = 0;
    shown = pages;
    msg_shown = ui.msg_until;
    if (ui.msg_until)
        display_text(&p, now);
    for (y = 0; y < 240; y += BAND_ROWS) {
        cv_begin(240, BAND_ROWS, C_BLACK);
        pages_draw(cv_px, y, BAND_ROWS, &pages);
        if (ui.msg_until && y < PANEL_KNOBS_Y)
            panel_head(APP_NAME, p.bar, p.display);
        band_out(y);
    }
}

static void draw(uint32_t now)           /* the parts of the main screen that changed, or the page */
{
    static int page_drawn;
    mainscr_t p;
    int parts, y;
    if (ui.msg_until && now >= ui.msg_until)
        ui.msg_until = 0;
    if (pages.page != page_drawn) {
        page_drawn = pages.page;
        ui.redraw = 1;
    }
    if (pages.page != PAGE_MAIN) {
        draw_page(now);
        return;
    }
    panel_now(&p, now);
    parts = ui.redraw ? PANEL_ALL : panel_changed(&p, &drawn);
    ui.redraw = 0;
    drawn = p;
    for (y = 0; y < 240 && parts; y += BAND_ROWS) {
        if (!(parts & (y < PANEL_KNOBS_Y ? PANEL_HEAD : y < PANEL_FOOT_Y ? PANEL_KNOBS : PANEL_FOOT)))
            continue;
        cv_begin(240, BAND_ROWS, C_BLACK);
        panel_draw(cv_px, y, BAND_ROWS, &p);
        band_out(y);
    }
}

void app_ui_init(void)
{
    static int booted;
    if (!booted) {
        booted = 1;
        beam_t0 = plat_ms();
        beam_on = 1;
        splash_on = splash_fresh = 1;
        splash_until = beam_t0 + SPLASH_HOLD_MS;
        return;
    }
    if (splash_on) {
        splash_fresh = 1;
        return;
    }
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

static void splash_frame(uint32_t now)   /* the boot screen; while a ROM comes in it stays */
{
    if (splash_fresh) {
        splash_fresh = 0;
        splash_rows(0);
    }
    loader_frame(now);
    if (boot_state != drawn_boot || boot_progress() != drawn_progress)
        splash_rows(SPLASH_STATE_Y);
    if (boot_state != BOOT_RUNNING || (int32_t)(now - splash_until) < 0)
        return;
    splash_on = 0;
    touch_on(1);
    ui.redraw = 1;
}

void app_frame(void)
{
    uint32_t now = plat_ms();
    beam_lights(now);
    if (splash_on) {
        splash_frame(now);
        ann_tick(now);
        return;
    }
    input();
    link_frame();
    transport_seen();
    board_out();
    save_frame(now);
    recall_frame(now);
    keep_step(now);
    draw(now);
    ann_tick(now);
}

/* ------------------------------------------------------------------ development --- */
void app_log(void (*line)(const char *t))
{
    char t[41], n[12], d[4];
    uint8_t dp;
    display_digits(d, &dp);
    t[0] = 0;
    text_cat(t, "boot ");
    int_text(boot_state, n);
    text_cat(t, n);
    text_cat(t, " disp ");
    text_cat(t, d);
    text_cat(t, " load ");
    int_text((int32_t)load_pm, n);
    text_cat(t, n);
    text_cat(t, " max ");
    int_text((int32_t)load_max_pm, n);
    text_cat(t, n);
    line(t);
    t[0] = 0;
    text_cat(t, "cpu ");
    int_text((int32_t)plat_cpu_pct(), n);
    text_cat(t, n);
    text_cat(t, " xruns ");
    int_text((int32_t)plat_xruns(), n);
    text_cat(t, n);
    text_cat(t, " core2 ");
    int_text(plat_cpu2_on(), n);
    text_cat(t, n);
    text_cat(t, " runs ");
    int_text((int32_t)synth.m.runs, n);
    text_cat(t, n);
    line(t);
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    uint32_t seq;
    if (!strcmp(what, "booted"))
        *got = boot_state == BOOT_RUNNING;
    else if (!strcmp(what, "boot"))
        *got = boot_state;
    else if (!strcmp(what, "kept"))
        *got = boot_kept;
    else if (!strcmp(what, "saves"))     /* the RAM's copies written to the flash so far */
        *got = (int)(ram_current(&seq) ? seq : 0u);
    else if (!strcmp(what, "program"))
        *got = shown_program();
    else if (!strcmp(what, "named"))     /* the patch shown has its name in the patchbook */
        *got = patch_name(shown_program()) != 0;
    else if (!strcmp(what, "voices"))
        *got = (int)synth.voices_on;
    else if (!strncmp(what, "buffer", 6))    /* a byte of the OS's edit buffer, signed: buffer26 */
        *got = (int8_t)synth.m.ram[EDIT_BUFFER + (uint32_t)atoi(what + 6)];
    else if (!strncmp(what, "pin", 3))       /* a voice chip's control voltage, in mV: voice * 8 + MX_CV_* */
        *got = (int)(synth.m.pin[(uint32_t)atoi(what + 3) % MX_NCV] * 1000.0f);
    else if (!strcmp(what, "page"))
        *got = pages.page;
    else if (!strcmp(what, "arp"))
        *got = perf.arp.on;
    else if (!strcmp(what, "seq"))
        *got = perf.seq.running;
    else if (!strcmp(what, "chord"))
        *got = perf.chord.on;
    else if (!strcmp(what, "link"))
        *got = set.link;
    else if (!strcmp(what, "bpm"))
        *got = perf.arp.cfg.bpm;
    else if (!strcmp(what, "volume"))
        *got = (int)volume_midi();
    else if (!strcmp(what, "octave"))
        *got = set.octave;
    else if (!strcmp(what, "preset"))    /* the preset's extras: EX_PRESET */
        *got = preset_state();
    else if (!strcmp(what, "save_to"))   /* where SAVE would go; -1: it is not being chosen, or turned for yet */
        *got = save.state == SAVE_CHOOSING && save.chosen ? (int)save.to : -1;
    else if (!strcmp(what, "unkept"))    /* what SAVE wrote is still on its way to the flash */
        *got = keep.saved || keep.pressed || px_dirty[0] || px_dirty[1];
    else
        return 0;
    return 1;
}
#endif
