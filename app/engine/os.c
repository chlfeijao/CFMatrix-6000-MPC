/* Copyright (c) 2026 Conte Audio Lab */
/* Our own operating system (engine/os.h): the engine's runs, notes, MIDI, System Exclusive and programs. */
#include "os.h"

#include "mx_libc.h"
#include "os_ram.h"

#define ON 0x80u
#define KEY_LOWEST 12                    /* the note a pitch of 0 is */
#define PASSES 6                         /* voices' turns in a run of the engine */
#define CHANNELS 17                      /* a controller's cells: one a channel, then the last value on any */
#define ANY 16
#define RECORD 80u                       /* a stored patch */
#define BANK_SIZE 100u
#define RAM_BANKS 2u                     /* banks 0 and 1 are in the RAM, 2 to 9 in the patch ROM */
#define BANK_WINDOW 0x2000u
#define PROGRAMS 1000u
#define PATCH_BYTES 134u
#define PATCH_FIRST 8u                   /* bytes 0 to 7, the name, are not stored */
#define PATCH_MODE 8u
#define PATCH_MATRIX 104u
#define MASTER_BYTES 172u
#define MODE_ROTATE 1u
#define MODE_UNISON 2u
#define NO_NOTE 0xFFu

#define BYTE_CYCLES 160u                 /* between two MIDI bytes taken: four times the DIN's speed */
#define SENT_BYTE_CYCLES 640u            /* a byte sent takes the DIN's time */
#define SENSING_CYCLES (MX_CLOCK_HZ * 6u / 10u)

/* a controller's cells in the RAM */
#define CC_BEND OS_AT(0x7A3B)
#define CC_LEVER2 OS_AT(0x7A4C)
#define CC_LEVER3 OS_AT(0x7A5D)
#define CC_PEDAL1 OS_AT(0x7A6E)
#define CC_PEDAL2 OS_AT(0x7A7F)
#define CC_PRESSURE OS_AT(0x7A91)
#define CC_VOLUME OS_AT(0x7AA2)
#define CC_BANK OS_AT(0x7C4B)            /* controller 31: a program change is a bank's while it is up */
#define PEDAL2_WAS OS_AT(0x79E7)
#define PROGRAM OS_AT(0x7AD7)
#define VOICE_CHANNEL OS_AT(0x7C43)
#define TURNS OS_AT(0x7531)              /* the six voices' pages, in the order of their turns */
#define TURN OS_AT(0x7228)               /* the address in TURNS of the next one */
#define RANDOM_SEED 0x01

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static void wr16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

/* ------------------------------------------------------------------ the programs --- */
void os_unpack(const uint8_t *record, uint8_t *bytes)
{
    const uint16_t *at = OS_FIELD_AT;
    int i, k;
    for (i = 0; i < OS_FIELDS; i++) {
        int bits = OS_FIELD_BITS[i], n = bits < 0 ? -bits : bits, v = 0;
        for (k = 0; k < n; k++, at++)
            if (*at != OS_NOT_STORED)
                v |= (record[*at >> 3] >> (*at & 7) & 1) << k;
        if (bits < 0 && v >> (n - 1))
            v -= 1 << n;
        bytes[i] = (uint8_t)v;
    }
    for (i = PATCH_MATRIX - PATCH_FIRST; i < OS_FIELDS; i += 3)
        if (bytes[i] && !bytes[i + 2])       /* a source going nowhere: 32 has no room in its five bits */
            bytes[i + 2] = 32;
}

void os_pack(const uint8_t *bytes, uint8_t *record)
{
    const uint16_t *at = OS_FIELD_AT;
    int i, k;
    memset(record, 0, RECORD);
    for (i = 0; i < OS_FIELDS; i++) {
        int n = OS_FIELD_BITS[i] < 0 ? -OS_FIELD_BITS[i] : OS_FIELD_BITS[i];
        for (k = 0; k < n; k++, at++)
            if (*at != OS_NOT_STORED)
                record[*at >> 3] |= (uint8_t)((bytes[i] >> k & 1) << (*at & 7));
    }
}

static uint8_t *ram_record(mx_machine_t *m, uint32_t program)
{
    return m->ram + BANK_WINDOW * (1u + program / BANK_SIZE) + program % BANK_SIZE * RECORD;
}

/* a patch to play before there is one: a sawtooth through the open filter, the keys on both */
static void plain_patch(uint8_t *bytes)
{
    static const uint8_t SET[][2] = {
        {10, 31}, {11, 31}, {12, 1}, {13, 2}, {15, 31}, {16, 31}, {17, 1}, {20, 63}, {23, 2}, {26, 63}, {28, 1}, {29, 2},
        {31, 63}, {35, 30}, {42, 30}, {52, 30}, {53, 63}, {54, 10}, {55, 63}, {61, 30}, {62, 63}, {63, 10}, {64, 63},
        {70, 30}, {71, 63}, {72, 10}, {73, 63}, {78, 15}, {79, 31}, {80, 47}, {81, 63}, {93, 63}
    };
    uint32_t i;
    memset(bytes, 0, OS_FIELDS);
    for (i = 0; i < sizeof SET / sizeof SET[0]; i++)
        bytes[SET[i][0] - PATCH_FIRST] = SET[i][1];
}

/* a stored program's bytes 8 to 133; a bank with no ROM behind it gives the plain patch */
static void fetch(mx_machine_t *m, uint32_t program, uint8_t *bytes)
{
    if (program < RAM_BANKS * BANK_SIZE)
        os_unpack(ram_record(m, program), bytes);
    else if (m->patch)
        os_unpack(m->patch + (program / BANK_SIZE - RAM_BANKS) * BANK_WINDOW + program % BANK_SIZE * RECORD, bytes);
    else
        plain_patch(bytes);
}

static uint32_t program_now(const mx_machine_t *m)
{
    uint32_t p = rd16(m->ram + PROGRAM);
    return p < PROGRAMS ? p : 0;
}

static void name_edit_buffer(mx_machine_t *m)   /* the three bytes of it 1.11 writes */
{
    m->ram[OS_EDIT + 5] = 0xF4;
    m->ram[OS_EDIT + 6] = 0x3F;
    m->ram[OS_EDIT + 7] = 0;
}

/* ------------------------------------------------------------------ the notes --- */
/* every voice silent: no gate, its envelopes at rest, its level at 0 */
static void voices_reset(mx_machine_t *m)
{
    static const uint8_t AT_REST[6] = {0, 1, 3, 4, 6, 7};
    static const uint16_t ENV[3] = {VB_ENV1, VB_ENV2, VB_ENV3};
    int v, e, i;
    for (v = 0; v < MX_NVOICES; v++) {
        uint8_t *vb = m->ram + OS_VOICE(v);
        for (e = 0; e < 3; e++)
            for (i = 0; i < 6; i++)
                vb[ENV[e] + AT_REST[i]] = 0;
        vb[VB_GATE] = 0;
        mx_cv_write(m, v * 8 + MX_CV_VCA2, 0, 0, 0);
    }
}

static void notes_reset(os_t *o, mx_machine_t *m)
{
    uint8_t channel = m->ram[OS_OMNI] ? ANY : m->ram[OS_CHANNEL];
    int v;
    o->mode = m->ram[OS_EDIT + PATCH_MODE];
    m->ram[OS_UNISON] = o->mode == MODE_UNISON;
    voices_reset(m);
    memset(o->note, 0, sizeof o->note);
    o->last = 0;
    o->unison_note = NO_NOTE;
    for (v = 0; v < MX_NVOICES; v++) {       /* the channel each voice takes its controllers from */
        m->ram[VOICE_CHANNEL + v] = channel;
        if (m->ram[OS_MONO])
            channel = (channel + 1) & 15;
    }
}

static void voice_on(mx_machine_t *m, int v, uint8_t note, uint8_t velocity)
{
    uint8_t *vb = m->ram + OS_VOICE(v);
    vb[VB_NOTE] = note;
    vb[VB_VEL] = velocity;
    vb[VB_NEW] = vb[VB_GATE] ^ ON;           /* (a voice still held starts no single trigger) */
    vb[VB_GATE] = ON;
    vb[VB_SERVICE] = ON;
}

static void voice_off(mx_machine_t *m, int v, uint8_t note, uint8_t velocity)
{
    uint8_t *vb = m->ram + OS_VOICE(v);
    vb[VB_NOTE] = note;
    vb[VB_REL_VEL] = velocity;
    vb[VB_GATE] = 0;
    if (m->ram[OS_PEDAL2])
        vb[VB_SERVICE] = ON;
}

/* a unison's voices all play the lowest note held, or let it go */
static void unison(os_t *o, mx_machine_t *m, uint8_t note, uint8_t velocity)
{
    uint8_t lowest = NO_NOTE;
    int i;
    for (i = 0; i < MX_NVOICES; i++)
        if (o->note[i].on && o->note[i].note <= lowest) {
            lowest = note = o->note[i].note;
            velocity = o->note[i].velocity;
        }
    if (lowest == o->unison_note)
        return;
    o->unison_note = lowest;
    for (i = 0; i < MX_NVOICES; i++) {
        if (lowest == NO_NOTE)
            voice_off(m, i, note, velocity);
        else
            voice_on(m, i, note, velocity);
    }
}

static void note_take(os_t *o, mx_machine_t *m, int i, uint8_t channel, uint8_t note, uint8_t velocity)
{
    os_note_t *e = &o->note[i];
    o->last = (uint8_t)i;
    e->note = note;
    e->on = ON;
    e->channel = channel;
    e->velocity = velocity;
    if (m->ram[OS_UNISON])
        unison(o, m, note, velocity);
    else
        voice_on(m, i, note, velocity);
}

static void note_drop(os_t *o, mx_machine_t *m, int i, uint8_t note, uint8_t velocity)
{
    o->note[i].on = 0;
    o->note[i].velocity = velocity;
    if (m->ram[OS_UNISON])
        unison(o, m, note, velocity);
    else
        voice_off(m, i, note, velocity);
}

static int next_voice(int i) { return i + 1 < MX_NVOICES ? i + 1 : 0; }

static int mono_voice(const mx_machine_t *m, uint8_t channel)   /* the voice of a channel in mode mono, or -1 */
{
    int v = (channel - m->ram[OS_CHANNEL]) & 15;
    return v < MX_NVOICES ? v : -1;
}

static int heard(const mx_machine_t *m, uint8_t channel) { return m->ram[OS_OMNI] || channel == m->ram[OS_CHANNEL]; }

static void note_on(os_t *o, mx_machine_t *m, uint8_t channel, uint8_t note, uint8_t velocity)
{
    int i = o->last, k;
    if (m->ram[OS_MONO] && !m->ram[OS_UNISON]) {
        i = mono_voice(m, channel);
        if (i >= 0)
            note_take(o, m, i, channel, note, velocity);
        return;
    }
    if (o->mode != MODE_ROTATE)              /* a voice that last played this note, if one is free */
        for (k = 0; k < MX_NVOICES; k++)
            if (!o->note[k].on && o->note[k].note == note) {
                note_take(o, m, k, channel, note, velocity);
                return;
            }
    i = next_voice(i);
    for (k = 0; k < MX_NVOICES; k++, i = next_voice(i))
        if (!o->note[i].on) {
            note_take(o, m, i, channel, note, velocity);
            return;
        }
    /* (none free: 1.11 lets the note go in every mode, ROB too) */
}

static void note_off(os_t *o, mx_machine_t *m, uint8_t channel, uint8_t note, uint8_t velocity)
{
    int i, lo = 0, hi = MX_NVOICES;
    if (m->ram[OS_MONO] && !m->ram[OS_UNISON]) {
        lo = mono_voice(m, channel);
        hi = lo < 0 ? lo : lo + 1;
    }
    for (i = lo; i < hi; i++)
        if (o->note[i].on && o->note[i].note == note && o->note[i].channel == channel) {
            note_drop(o, m, i, note, velocity);
            return;
        }
}

static void notes_off(os_t *o, mx_machine_t *m, int channel)   /* a channel's, or every one's (-1) */
{
    int i;
    for (i = 0; i < MX_NVOICES; i++)
        if (o->note[i].on && (channel < 0 || o->note[i].channel == channel)) {
            o->note[i].on = 0;
            m->ram[OS_VOICE(i) + VB_GATE] = 0;
        }
    if (m->ram[OS_UNISON]) {                 /* (all its voices sound one note) */
        for (i = 0; i < MX_NVOICES; i++)
            m->ram[OS_VOICE(i) + VB_GATE] = 0;
        o->unison_note = NO_NOTE;
    }
}

/* ------------------------------------------------------------------ programs and edits --- */
static void program_load(os_t *o, mx_machine_t *m, uint32_t program)
{
    wr16(m->ram + PROGRAM, program);
    fetch(m, program, m->ram + OS_EDIT + PATCH_FIRST);
    name_edit_buffer(m);
    notes_reset(o, m);
}

static void bank_select(os_t *o, mx_machine_t *m, uint8_t bank)
{
    uint32_t was = program_now(m), program = (bank > 9 ? 9u : bank) * BANK_SIZE + was % BANK_SIZE;
    m->ram[OS_BANK_LOCK] = ON;
    if (program != was)
        program_load(o, m, program);
}

static void program_change(os_t *o, mx_machine_t *m, uint8_t n)
{
    uint32_t now = program_now(m);
    if (m->ram[OS_LEVER2] >= 64 || m->ram[CC_BANK] >= 64) {
        if (n <= 9) {
            m->ram[OS_BANK_LOCK] = ON;
            program_load(o, m, n * BANK_SIZE + now % BANK_SIZE);
        }
    } else if (!m->ram[OS_BANK_LOCK]) {
        program_load(o, m, n);
    } else if (n < BANK_SIZE) {
        program_load(o, m, now / BANK_SIZE * BANK_SIZE + n);
    }
}

/* the parameters' numbers in remote edits (the Matrix-6's and 1000's MIDI documents): each one's byte, 0 none */
#define PARAMS_N 100
static const uint8_t PARAM[PARAMS_N] = {
    9, 86, 25, 11, 87, 10, 13, 12, 21, 22, 14, 88, 19, 16, 89, 15, 18, 17, 23, 24,
    20, 26, 90, 91, 27, 28, 29, 31, 92, 93, 30, 100, 101, 76, 77, 78, 79, 80, 81, 0,
    82, 83, 84, 85, 32, 99, 33, 34, 8, 0, 50, 51, 52, 53, 54, 55, 94, 49, 57, 56,
    59, 60, 61, 62, 63, 64, 95, 58, 66, 65, 68, 69, 70, 71, 72, 73, 96, 67, 75, 74,
    35, 102, 38, 39, 41, 97, 36, 37, 40, 0, 42, 103, 45, 46, 48, 98, 43, 44, 47, 0
};
#define PARAM_CUTOFF 21                  /* the one with seven bits and no sign */

static void param_edit(os_t *o, mx_machine_t *m, uint8_t param, uint8_t value)
{
    if (param >= PARAMS_N || !PARAM[param])
        return;
    if (param != PARAM_CUTOFF && value & 0x40)
        value |= 0x80;
    m->ram[OS_EDIT + PARAM[param]] = value;
    if (PARAM[param] == PATCH_MODE)
        notes_reset(o, m);
}

/* what the data entry controllers change: a patch's parameter, or from REGISTERED on the bend's range, the tuning
 * and the transposition */
#define REGISTERED 0xBCu
#define NO_PARAM 0xFFu
static uint8_t *data_cell(os_t *o, mx_machine_t *m, int *is_signed)
{
    static const uint16_t MASTER[3] = {OS_BEND_RANGE, OS_TUNE, OS_TRANSPOSE};
    if (o->param >= REGISTERED && o->param < REGISTERED + 3) {
        *is_signed = o->param != REGISTERED;
        return m->ram + MASTER[o->param - REGISTERED];
    }
    if (o->param >= PARAMS_N || !PARAM[o->param])
        return 0;
    *is_signed = OS_FIELD_BITS[PARAM[o->param] - PATCH_FIRST] < 0;
    return m->ram + OS_EDIT + PARAM[o->param];
}

static void data_entry(os_t *o, mx_machine_t *m, int value, int step)
{
    int is_signed;
    uint8_t *cell = data_cell(o, m, &is_signed);
    if (!cell)
        return;
    if (step) {
        value = (is_signed ? (int8_t)*cell : *cell) + step;
        if (value < (is_signed ? -63 : 0) || value > (is_signed ? 63 : 127))
            return;
    } else if (is_signed) {
        value -= 64;
    }
    *cell = (uint8_t)value;
}

static void controllers_reset(os_t *o, mx_machine_t *m)
{
    static const uint16_t CLEAR[6] = {CC_BEND, CC_LEVER2, CC_LEVER3, CC_PEDAL1, CC_PEDAL2, CC_PRESSURE};
    int i;
    for (i = 0; i < 6; i++)
        memset(m->ram + CLEAR[i], 0, CHANNELS);
    memset(m->ram + CC_VOLUME, 0xFF, CHANNELS);
    wr16(m->ram + OS_PEDAL2_GATE, 0);
    m->ram[CC_BANK] = 0;
    o->param = NO_PARAM;
    o->rpn[0] = o->rpn[1] = 0xFF;
}

/* ------------------------------------------------------------------ MIDI out --- */
static void send(mx_machine_t *m, uint8_t b)
{
    if (m->tx_head - m->tx_tail < MX_TX_RING) {
        m->tx[m->tx_head & (MX_TX_RING - 1)] = b;
        m->tx_head++;
    }
}

static void send_head(mx_machine_t *m, uint8_t op)
{
    send(m, 0xF0);
    send(m, 0x10);
    send(m, 0x06);
    send(m, op);
}

static uint8_t send_halves(mx_machine_t *m, const uint8_t *p, uint32_t n)   /* their sum */
{
    uint8_t sum = 0;
    while (n--) {
        send(m, *p & 15);
        send(m, *p >> 4);
        sum = (uint8_t)(sum + *p++);
    }
    return sum;
}

static uint32_t send_patch(mx_machine_t *m, uint32_t program, const uint8_t *bytes)
{
    const uint8_t number = (uint8_t)(program % BANK_SIZE);
    uint8_t name[PATCH_FIRST] = {'B', 'N', 'K', (uint8_t)('0' + program / BANK_SIZE), ':', ' ', (uint8_t)('0' + number / 10),
                                 (uint8_t)('0' + number % 10)}, sum;
    send_head(m, 0x01);
    send(m, number);
    sum = send_halves(m, name, sizeof name);
    sum = (uint8_t)(sum + send_halves(m, bytes, OS_FIELDS));
    send(m, sum & 0x7F);
    send(m, 0xF7);
    return 2 * PATCH_BYTES + 7;
}

static uint32_t send_master(mx_machine_t *m)
{
    send_head(m, 0x03);
    send(m, 0x03);
    send(m, send_halves(m, m->ram + OS_MASTER, MASTER_BYTES) & 0x7F);
    send(m, 0xF7);
    return 2 * MASTER_BYTES + 7;
}

static void send_identity(mx_machine_t *m)   /* a Matrix-1000 with the software 1.11, which this one behaves as */
{
    static const uint8_t REPLY[15] = {0xF0, 0x7E, 0, 0x06, 0x02, 0x10, 0x06, 0, 0x02, 0, 0x20, '1', '1', '1', 0xF7};
    uint32_t i;
    for (i = 0; i < sizeof REPLY; i++)
        send(m, i == 2 ? m->ram[OS_CHANNEL] : REPLY[i]);
}

enum { ASK_BANK = 0, ASK_PATCH = 1, ASK_MASTER = 3, ASK_EDIT = 4 };

static void ask(os_t *o, uint8_t kind, uint8_t number)
{
    if (o->asked_n < OS_ASKS) {
        o->asked[o->asked_n].kind = kind;
        o->asked[o->asked_n].number = number;
        o->asked_n++;
    }
}

/* the dumps asked for, a message each time the one before has had the time to go out */
static void dump(os_t *o, mx_machine_t *m, uint64_t now)
{
    uint8_t bytes[OS_FIELDS];
    uint32_t bank = program_now(m) / BANK_SIZE * BANK_SIZE, n, i;
    int done = 1;
    if (!o->asked_n || now < o->dump_at || MX_TX_RING - (m->tx_head - m->tx_tail) < OS_SYSEX_MAX)
        return;
    switch (o->asked[0].kind) {
    case ASK_BANK:                           /* a hundred patches, then the master parameters */
        if (o->asked[0].number < BANK_SIZE) {
            fetch(m, bank + o->asked[0].number, bytes);
            n = send_patch(m, bank + o->asked[0].number++, bytes);
            done = 0;
        } else {
            n = send_master(m);
        }
        break;
    case ASK_PATCH:
        fetch(m, bank + o->asked[0].number, bytes);
        n = send_patch(m, bank + o->asked[0].number, bytes);
        break;
    case ASK_EDIT:
        n = send_patch(m, program_now(m), m->ram + OS_EDIT + PATCH_FIRST);
        break;
    default:
        n = send_master(m);
        break;
    }
    o->dump_at = now + n * SENT_BYTE_CYCLES;
    if (done) {
        o->asked_n--;
        for (i = 0; i < o->asked_n; i++)
            o->asked[i] = o->asked[i + 1];
    }
}

/* ------------------------------------------------------------------ System Exclusive --- */
/* n bytes in halves after the message's first `at`, when its length and checksum are right */
static int halves(const os_t *o, uint32_t at, uint32_t n, uint8_t *out)
{
    const uint8_t *p = o->sysex + at;
    uint8_t sum = 0;
    uint32_t i;
    if (o->sysex_n != at + 2 * n + 1)
        return 0;
    for (i = 0; i < n; i++)
        sum = (uint8_t)(sum + (p[2 * i] | p[2 * i + 1] << 4));
    if ((sum & 0x7F) != p[2 * n])
        return 0;
    for (i = 0; i < n; i++)
        out[i] = (uint8_t)(p[2 * i] | p[2 * i + 1] << 4);
    return 1;
}

static void store(os_t *o, mx_machine_t *m, uint32_t program, const uint8_t *bytes)
{
    (void)o;
    if (!m->ram[OS_PROTECT] && program < RAM_BANKS * BANK_SIZE)
        os_pack(bytes, ram_record(m, program));
}

static void sysex_end(os_t *o, mx_machine_t *m)
{
    const uint8_t *s = o->sysex;             /* without its F0 and F7 */
    const uint32_t n = o->sysex_n;
    uint8_t bytes[MASTER_BYTES];
    if (n >= 4 && s[0] == 0x7E && s[2] == 0x06 && s[3] == 0x01
        && (s[1] == 0x7F || m->ram[OS_OMNI] || s[1] == m->ram[OS_CHANNEL])) {
        send_identity(m);
        return;
    }
    if (n < 3 || s[0] != 0x10 || s[1] != 0x06)
        return;
    switch (s[2]) {
    case 0x01:                               /* a patch into the bank; the one that plays plays it */
        if (n > 3 && s[3] < BANK_SIZE && halves(o, 4, PATCH_BYTES, bytes)) {
            const uint32_t now = program_now(m);
            store(o, m, now / BANK_SIZE * BANK_SIZE + s[3], bytes + PATCH_FIRST);
            if (s[3] == now % BANK_SIZE)
                program_load(o, m, now);
        }
        break;
    case 0x03:                               /* the master parameters */
        if (n > 3 && s[3] == 0x03 && halves(o, 4, MASTER_BYTES, bytes)) {
            memcpy(m->ram + OS_MASTER, bytes, MASTER_BYTES);
            notes_reset(o, m);
        }
        break;
    case 0x04:                               /* a dump, please */
        if (n > 3 && s[3] == ASK_PATCH && (n < 5 || s[4] >= BANK_SIZE))
            break;
        if (n > 3 && (s[3] == ASK_BANK || s[3] == ASK_PATCH || s[3] == ASK_MASTER || s[3] == ASK_EDIT))
            ask(o, s[3], s[3] == ASK_PATCH ? s[4] : 0);
        break;
    case 0x06:
        if (n >= 5)
            param_edit(o, m, s[3], s[4]);
        break;
    case 0x0A:
        if (n >= 4)
            bank_select(o, m, s[3]);
        break;
    case 0x0B:                               /* a connection of the matrix: its number, source, amount, destination */
        if (n >= 7 && s[3] < 10) {
            uint8_t *bus = m->ram + OS_EDIT + PATCH_MATRIX + 3 * s[3];
            bus[0] = s[4];
            bus[1] = (uint8_t)(s[5] | (s[5] & 0x40) << 1);
            bus[2] = s[6];
        }
        break;
    case 0x0C:
        m->ram[OS_BANK_LOCK] = 0;
        break;
    case 0x0D:                               /* a patch into the edit buffer */
        if (n > 3 && halves(o, 4, PATCH_BYTES, bytes)) {
            memcpy(m->ram + OS_EDIT, bytes, PATCH_BYTES);
            name_edit_buffer(m);
            notes_reset(o, m);
        }
        break;
    case 0x0E:                               /* the edit buffer stored: number, bank */
        if (n >= 5 && s[3] < BANK_SIZE)
            store(o, m, s[4] * BANK_SIZE + s[3], m->ram + OS_EDIT + PATCH_FIRST);
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------------ MIDI in --- */
static void pedal2_gate(mx_machine_t *m, uint8_t level)
{
    level &= ON;
    if (level == m->ram[PEDAL2_WAS])
        return;
    m->ram[PEDAL2_WAS] = level;
    m->ram[OS_PEDAL2_GATE] = level;
    if (level)
        m->ram[OS_PEDAL2_GATE + 1] = level;
}

static void controller_put(mx_machine_t *m, uint32_t cells, uint8_t channel, uint8_t v)
{
    m->ram[cells + channel] = v;
    m->ram[cells + ANY] = v;
}

static void control_change(os_t *o, mx_machine_t *m, uint8_t channel, uint8_t n, uint8_t v)
{
    const uint8_t *ram = m->ram;
    const uint8_t twice = (uint8_t)(v << 1);
    if (!ram[OS_CC_ON])
        return;
    if (n == ram[OS_CC_LEVER2]) {
        controller_put(m, CC_LEVER2, channel, twice);
    } else if (n == ram[OS_CC_PEDAL1]) {
        controller_put(m, CC_PEDAL1, channel, twice);
    } else if (n == ram[OS_CC_PEDAL2]) {
        controller_put(m, CC_PEDAL2, channel, twice);
        if (heard(m, channel))
            pedal2_gate(m, twice);
    } else if (n == ram[OS_CC_LEVER3]) {
        controller_put(m, CC_LEVER3, channel, twice);
    }
    if (n == 7) {
        controller_put(m, CC_VOLUME, channel, twice);
        return;
    }
    if (!heard(m, channel))
        return;
    switch (n) {
    case 6:
        data_entry(o, m, v, 0);
        break;
    case 31:
        m->ram[CC_BANK] = v;
        break;
    case 96:
        data_entry(o, m, 0, 1);
        break;
    case 97:
        data_entry(o, m, 0, -1);
        break;
    case 98:                                 /* a parameter of the patch, by its remote edit's number */
        o->param = v;
        break;
    case 100:
    case 101:
        o->rpn[101 - n] = v;
        o->param = o->rpn[0] == 0 && o->rpn[1] <= 2 ? (uint8_t)(REGISTERED + o->rpn[1]) : NO_PARAM;
        break;
    case 121:
        controllers_reset(o, m);
        break;
    case 123:
        if (!ram[OS_OMNI])
            notes_off(o, m, channel);
        break;
    case 124:
    case 125:
        m->ram[OS_OMNI] = n == 125;
        notes_reset(o, m);
        break;
    case 126:
    case 127:
        m->ram[OS_MONO] = n == 126;
        notes_reset(o, m);
        break;
    default:
        break;
    }
}

static void channel_message(os_t *o, mx_machine_t *m)
{
    const uint8_t channel = o->status & 15, a = o->data[0], b = o->data[1];
    const uint8_t note = (uint8_t)(a + m->ram[OS_TRANSPOSE]);
    const int own = heard(m, channel) || m->ram[OS_MONO];
    switch (o->status >> 4) {
    case 0x8:
    case 0x9:
        if (note & 0x80 || !own)
            break;
        if (o->status & 0x10 && b)
            note_on(o, m, channel, note, (uint8_t)(b << 1));
        else
            note_off(o, m, channel, note, (uint8_t)((o->status & 0x10 ? 0x40 : b) << 1));
        break;
    case 0xB:
        control_change(o, m, channel, a, b);
        break;
    case 0xC:
        if (m->ram[OS_PC_ON] && heard(m, channel))
            program_change(o, m, a);
        break;
    case 0xD:
        if (m->ram[OS_CC_ON])
            controller_put(m, CC_PRESSURE, channel, (uint8_t)(a << 1));
        break;
    case 0xE:
        if (m->ram[OS_CC_ON])
            controller_put(m, CC_BEND, channel, (uint8_t)((b << 1 | a >> 6) ^ 0x80));
        break;
    default:
        break;
    }
}

void os_midi_byte(os_t *o, mx_machine_t *m, uint8_t b)
{
    if (m->ram[OS_ECHO])
        send(m, b);
    if (b >= 0xF8) {
        if (b == 0xFE && m->ram[OS_SENSING])
            o->sensing = 1;
        return;
    }
    if (b & 0x80) {
        if (o->in_sysex && b == 0xF7)
            sysex_end(o, m);
        o->in_sysex = b == 0xF0;
        o->sysex_n = 0;
        o->have = 0;
        o->status = b < 0xF0 ? b : 0;
        return;
    }
    if (o->in_sysex) {
        if (o->sysex_n < OS_SYSEX_MAX)
            o->sysex[o->sysex_n++] = b;      /* (a longer one is not for us: its length is wrong then) */
        return;
    }
    if (!o->status)
        return;
    o->data[o->have++] = b;
    if (o->have == ((o->status & 0xE0) == 0xC0 ? 1 : 2)) {
        o->have = 0;
        channel_message(o, m);
    }
}

static void midi_in(os_t *o, mx_machine_t *m, uint64_t now)
{
    while (m->rx_tail != m->rx_head && now >= o->byte_at) {
        uint8_t b = m->rx[m->rx_tail & (MX_RX_RING - 1)];
        m->rx_tail++;
        o->byte_at = (o->byte_at + MX_CLOCK_HZ / 100u < now ? now : o->byte_at) + BYTE_CYCLES;
        o->quiet_at = now + SENSING_CYCLES;
        os_midi_byte(o, m, b);
    }
    if (o->sensing && now >= o->quiet_at) {
        o->sensing = 0;
        notes_off(o, m, -1);
    }
}

/* ------------------------------------------------------------------ the engine --- */
static void set_voice_key(uint8_t *vb, uint8_t key, uint8_t service)
{
    uint8_t twice = (uint8_t)(key << 1);
    int source = twice < 0x30 ? 0 : 2 * (twice - 0x30);
    vb[VB_KEY] = key;
    vb[VB_KEY2] = twice;
    vb[VB_KEY2 + 1] = service;
    vb[VB_KEY_SRC] = source > 255 ? 255 : (uint8_t)source;
    vb[VB_KEY_FLAG] = service;
}

void os_turn_prepare(mx_machine_t *m)
{
    uint8_t *turns = m->ram + TURNS, first[MX_NVOICES], order[MX_NVOICES];
    int v, i, n = 0, at;
    for (v = 0; v < MX_NVOICES; v++) {
        uint8_t *vb = m->ram + OS_VOICE(v), page = (uint8_t)(0x60 + 3 * v), key, service;
        vb[VB_GATE_NOW] = vb[VB_GATE];
        vb[VB_NEW_NOW] = vb[VB_NEW];
        vb[VB_GATE_SRC] = vb[VB_GATE] & 0x80 ? 0xFF : 0;
        vb[VB_GATE_SRC + 1] = vb[VB_GATE] & 0x80 ? vb[VB_NEW] : 0;
        vb[VB_VEL_NOW] = vb[VB_VEL];
        vb[VB_VEL_NOW + 1] = 0;
        key = vb[VB_NOTE] < KEY_LOWEST ? 0 : (uint8_t)(vb[VB_NOTE] - KEY_LOWEST);
        service = vb[VB_SERVICE];
        if (key != vb[VB_KEY]) {
            service |= ON;
            vb[VB_SERVICE] = service;
            set_voice_key(vb, key, service);
        } else if (service & 0x80) {         /* the same key again: its turn is the next */
            first[n++] = page;
            for (i = 0; i < MX_NVOICES; i++)
                if (turns[i] == page)
                    turns[i] = 0;
        }
    }
    if (!n)
        return;
    at = rd16(m->ram + TURN) - 0x7531;
    memcpy(order, first, (uint32_t)n);
    for (i = 0; i < MX_NVOICES && n < MX_NVOICES; i++, at++) {
        at = at < MX_NVOICES ? at : 0;
        if (turns[at])
            order[n++] = turns[at];
    }
    memcpy(turns, order, sizeof order);
    wr16(m->ram + TURN, 0x7531);
}

int os_turn_voice(mx_machine_t *m)
{
    uint8_t *ram = m->ram, *vb;
    uint16_t at = rd16(ram + TURN);
    const int v = (ram[OS_AT(at)] - 0x60) / 3, channel = ram[VOICE_CHANNEL + v], any = ram[OS_OMNI] ? ANY : ram[OS_CHANNEL];
    wr16(ram + TURN, at < 0x7536 ? at + 1u : 0x7531u);
    vb = ram + OS_VOICE(v);
    vb[VB_BEND] = ram[CC_BEND + channel];
    vb[VB_PEDAL1] = ram[CC_PEDAL1 + channel];
    vb[VB_PRESSURE] = ram[CC_PRESSURE + channel];
    vb[VB_VOLUME] = ram[OS_VOLUME_INV] ? (uint8_t)~ram[CC_VOLUME + channel] : ram[CC_VOLUME + channel];
    ram[OS_LEVER2] = ram[CC_LEVER2 + any];
    ram[OS_LEVER3] = ram[CC_LEVER3 + any];
    ram[OS_PEDAL2] = ram[CC_PEDAL2 + any];
    return v;
}

/* the cycles 1.11 takes for a voice's turn, which set the pace of every envelope and LFO: what a patch uses adds to it
 * (fitted to the 1000 factory patches' turns on the emulated board: within 2 % for most) */
static uint32_t turn_cycles(const os_program_t *p, const uint8_t *vb)
{
    enum { TURN_BASE = 3582, WIDE = 90, NARROW = 52, FINE = 18, MODULATOR = 70, LFO = 135, RANDOM = 135, RAMP = 73, ENV = 137,
           ENV_MOVES = 85, TRACK = 74, GLIDE = 95, BEND = 42, VIBRATO = 50, UNISON = 51 };
    static const uint16_t AT[3] = {VB_ENV1, VB_ENV2, VB_ENV3};
    const os_pitch_t *pitch[3] = {&p->dco[0], &p->dco[1], &p->vcf};
    uint32_t t = TURN_BASE + p->tap_cost[0] * WIDE + p->tap_cost[1] * NARROW + p->tap_cost[2] * FINE + p->tap_cost[3] * MODULATOR;
    int i;
    for (i = 0; i < 2; i++) {
        t += p->lfo[i].on ? LFO + ((p->lfo[i].index & 7) >= 4 ? RANDOM : 0) : 0;
        t += p->ramp[i].on ? RAMP : 0;
    }
    for (i = 0; i < 3; i++) {
        t += p->env[i].on ? ENV + (vb[AT[i] + 3] ? ENV_MOVES : 0) : 0;
        t += (pitch[i]->levers & 1 ? BEND : 0) + (pitch[i]->levers & 2 ? VIBRATO : 0);
    }
    return t + (p->track.on ? TRACK : 0) + (p->glide.on ? GLIDE : 0) + (p->unison ? UNISON : 0);
}

static void compile_changed(os_t *o, mx_machine_t *m)
{
    const uint8_t *patch = m->ram + OS_EDIT + PATCH_FIRST, *master = m->ram + OS_MASTER;
    if (memcmp(o->seen, patch, OS_FIELDS) == 0 && memcmp(o->seen + OS_FIELDS, master, sizeof o->seen - OS_FIELDS) == 0)
        return;
    memcpy(o->seen, patch, OS_FIELDS);
    memcpy(o->seen + OS_FIELDS, master, sizeof o->seen - OS_FIELDS);
    if (m->ram[OS_EDIT + PATCH_MODE] != o->mode)   /* another keyboard mode starts from no note */
        notes_reset(o, m);
    os_compile(m, &OS_TABLES, &o->prog);
}

static void display(mx_machine_t *m)         /* the program, the bank lock's point and the voices' */
{
    int v, sounding = 0;
    for (v = 0; v < MX_NVOICES; v++)
        sounding |= m->ram[OS_VOICE(v) + VB_GATE];
    mx_display_set(m, program_now(m), (m->ram[OS_BANK_LOCK] & ON ? 1u : 0u) | (sounding ? 4u : 0u));
}

static void turn(os_t *o, mx_machine_t *m)
{
    uint8_t *vb;
    int v, n;
    if (!o->pass) {                          /* a run starts */
        o->pass = PASSES;
        m->runs++;
        memcpy(m->ram + OS_EXT_GATE, m->ram + OS_PEDAL2_GATE, 2);
    }
    midi_in(o, m, o->due);
    dump(o, m, o->due);
    compile_changed(o, m);
    for (v = 0, n = 0; v < MX_NVOICES; v++) {
        vb = m->ram + OS_VOICE(v);
        n |= vb[VB_SERVICE] & 0x80 && (vb[VB_NOTE] < KEY_LOWEST ? 0 : vb[VB_NOTE] - KEY_LOWEST) == vb[VB_KEY];
    }
    if (n)
        o->pass = PASSES;                    /* (a key again: the run is as long as it takes to reach every voice) */
    os_turn_prepare(m);
    v = os_turn_voice(m);
    vb = m->ram + OS_VOICE(v);
    os_voice_run(m, &OS_TABLES, &o->prog, v);
    vb[VB_KEY_FLAG] = 0;
    if (vb[VB_SERVICE] & 0x80)
        vb[VB_SERVICE] = vb[VB_NEW] = 0;
    os_vibrato_run(m, &OS_TABLES, &o->prog, v);
    o->due += turn_cycles(&o->prog, vb);
    if (--o->pass == 0) {                    /* the run ends */
        if (m->ram[OS_EXT_TRIG] & 0x80)
            m->ram[OS_PEDAL2_GATE + 1] = 0;
        display(m);
    }
}

void os_run(os_t *o, mx_machine_t *m, uint64_t until)
{
    while (o->due < until)
        turn(o, m);
    m->cpu.cycles = until;
}

/* ------------------------------------------------------------------ power on --- */
/* what 1.11's calibration finds on this instrument's voices (they are always the same): the heights of the ramps, the
 * filter's curve, the resonance */
static void calibrated(uint8_t *vb)
{
    static const uint16_t HEIGHT[4] = {0x3800, 0x3800, 0x4700, 0x4700};
    static const uint16_t CUTOFF[9] = {2841, 2752, 2498, 2256, 2040, 1842, 1644, 1444, 1244};
    int i;
    for (i = 0; i < 4; i++)
        wr16(vb + VB_HEIGHT + 2 * i, HEIGHT[i]);
    for (i = 0; i < 9; i++)
        wr16(vb + VB_CAL_VCF + 2 * i, CUTOFF[i]);
    wr16(vb + VB_CAL_RES, 0xE8C0);
}

void os_ram_power_on(mx_machine_t *m)
{
    /* the master parameters that are not 0, and the cells 1.11 sets beside them (its panel's
     * menus), so that it runs on this RAM too */
    static const uint16_t SET[][2] = {
        {0x7486, 40}, {0x748B, 1}, {0x748C, 63}, {0x748F, 63}, {0x7491, 1}, {0x7492, 1}, {0x7493, 1}, {0x7494, 1},
        {0x7496, 4}, {0x7497, 64}, {0x7498, 1}, {0x7499, 2}, {0x749C, 27}, {0x74A0, 1}, {0x74A1, 5}, {0x74A4, 1},
        {0x7529, 2}, {0x752B, 1}, {0x7572, 0x40}, {0x7578, 0x40}, {0x757E, 0x40}, {0x7574, 0x7F}, {0x7575, 0xFF},
        {0x757A, 0x7F}, {0x757B, 0xFF}, {0x7580, 0x7F}, {0x7581, 0xFF}, {0x7B13, 2}, {0x7B15, 3}, {0x7B16, 5},
        {0x7B17, 6}, {0x79BD, 5},
        /* where it compiles a patch from, which it writes as it loads a program but not as it starts */
        {0x7A19, 0x72}, {0x7A1A, 0x37}, {0x7C41, 0x72}, {0x7C42, 0x37}, {0x79AB, 0x72}, {0x79AC, 0x3F}
    };
    uint32_t i;
    mx_ram_power_on(m);
    for (i = 0; i < MX_NVOICES; i++)
        calibrated(m->ram + OS_VOICE(i));
    for (i = 0; i < sizeof SET / sizeof SET[0]; i++)
        m->ram[OS_AT(SET[i][0])] = (uint8_t)SET[i][1];
    memset(m->ram + OS_AT(0x74A9), 0xFF, OS_FIELDS);   /* (the patches of a group: all) */
    plain_patch(m->ram + OS_EDIT + PATCH_FIRST);
    name_edit_buffer(m);
}

void os_start(os_t *o, mx_machine_t *m)
{
    int v;
    memset(o, 0, sizeof *o);
    controllers_reset(o, m);
    m->ram[PEDAL2_WAS] = 0;
    for (v = 0; v < MX_NVOICES; v++) {
        uint8_t *vb = m->ram + OS_VOICE(v);
        calibrated(vb);
        memset(vb + VB_FAST, 0, VB_VEL_NOW + 2 - VB_FAST);
        vb[VB_NOTE] = 57;
        /* Seed pitch tracking without requesting an envelope retrigger on the first turn. */
        vb[VB_SERVICE] = 0;
        set_voice_key(vb, vb[VB_NOTE] - KEY_LOWEST, 0);
        memset(vb + VB_ENV1, 0, VB_RAMP1 - VB_ENV1);
        vb[VB_LFO1 + 7] = vb[VB_LFO2 + 7] = RANDOM_SEED;
        m->ram[TURNS + v] = (uint8_t)(0x60 + 3 * v);
    }
    wr16(m->ram + TURN, 0x7531);
    m->ram[OS_VIB_AREA + 7] = RANDOM_SEED;
    wr16(m->ram + OS_LEVER2, 0);
    wr16(m->ram + OS_PEDAL2, 0);
    wr16(m->ram + OS_LEVER3, 0);
    m->ram[OS_VCTL] = 0x01;                  /* (the MUTE the calibration uses is off) */
    m->ram[OS_VOLUME_INV] = 0;
    notes_reset(o, m);
    os_compile(m, &OS_TABLES, &o->prog);
    memcpy(o->seen, m->ram + OS_EDIT + PATCH_FIRST, OS_FIELDS);
    memcpy(o->seen + OS_FIELDS, m->ram + OS_MASTER, sizeof o->seen - OS_FIELDS);
    o->due = m->cpu.cycles;
    display(m);
}
