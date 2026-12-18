/* Copyright (c) 2026 Conte Audio Lab */
/* The Matrix-1000's board for the firmware (engine/mx_machine.h). */
#include "mx_machine.h"

#include <stddef.h>

#include "mx_libc.h"
#include "mx_ram.h"

typedef char cpu_first[offsetof(mx_machine_t, cpu) == 0 ? 1 : -1];   /* the core's address is the machine's */

#define MIDI_BYTE_CYCLES 640u                /* ten bits at 31250 baud, in E cycles */
#define SR_RDRF 0x01
#define SR_TDRE 0x02
#define SR_CTS 0x08
#define SR_OVRN 0x20
#define SR_IRQ 0x80

/* the CVs' voltages (MTRX-1K matrixHardware.h): the VCF frequency's bipolar span and its start */
#define FILTER_RANGE_SPAN 5.095f
#define FILTER_RANGE_LOW (-3.08f)
#define HOLD_CAP 33e-9f
#define PIN_CAP 6.8e-9f

/* ------------------------------------------------------------------ timers --- */
/* the counters in mask (bit n: counter n) of timer t brought up to now */
MX_HOT __attribute__((noinline)) static void pit_sync(mx_machine_t *m, int t, unsigned mask)
{
    uint64_t now = m->cpu.cycles;
    int n;
    if (t == 4)
        mask &= ~1u;                         /* (the system timer's counter 0 is clocked by PULSE: the OS never reads it) */
    for (n = 0; mask; n++, mask >>= 1) {
        uint64_t d64 = now - m->pit_at[t][n];
        if (!(mask & 1))
            continue;
        m->pit_at[t][n] = now;
        /* (a counter left for more than 17 minutes: whole periods change nothing, and a one-shot is long over) */
        pit_advance(&m->pit[t], n, d64 > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)d64);
    }
}

/* the counters a write of v to register reg reaches: its own, or the control word's (a mode or a latch: the one it
 * names; a read-back: those it names). A read reaches its own (register 3 reads nothing) */
static inline __attribute__((always_inline)) unsigned pit_write_mask(int reg, uint8_t v)
{
    if (reg != 3)
        return 1u << reg;
    return (v >> 6) == 3 ? (v >> 1) & 7u : 1u << (v >> 6);
}

/* ------------------------------------------------------------------ ACIA --- */
MX_HOT static void acia_update(mx_machine_t *m)
{
    mx_acia_t *a = &m->acia;
    uint64_t now = m->cpu.cycles;
    int irq;
    if (a->in_reset)
        return;
    if (a->shifting && now >= a->tx_done) {
        a->shifting = 0;
        if (m->tx_head - m->tx_tail < MX_TX_RING) {
            m->tx[m->tx_head & (MX_TX_RING - 1)] = a->shift_byte;
            m->tx_head++;
        }
    }
    if (!a->shifting && a->tx_full) {
        a->shift_byte = a->tdr;
        a->tx_full = 0;
        a->shifting = 1;
        a->tx_done = now + MIDI_BYTE_CYCLES;
    }
    a->sr = (uint8_t)((a->sr & ~SR_TDRE) | (a->tx_full ? 0 : SR_TDRE));
    if (m->rx_head != m->rx_tail && now >= a->rx_next) {
        uint8_t b = m->rx[m->rx_tail & (MX_RX_RING - 1)];
        m->rx_tail++;
        if (a->sr & SR_RDRF) {
            a->sr |= SR_OVRN;
            a->lost++;
        } else {
            a->rdr = b;
            a->sr |= SR_RDRF;
        }
        a->rx_next = now + MIDI_BYTE_CYCLES;
    }
    irq = ((a->cr & 0x80) && (a->sr & (SR_RDRF | SR_OVRN))) || ((a->cr & 0x60) == 0x20 && (a->sr & SR_TDRE));
    a->sr = (uint8_t)((a->sr & ~SR_IRQ) | (irq ? SR_IRQ : 0));
}

MX_HOT static uint8_t acia_read(mx_machine_t *m, int reg)
{
    mx_acia_t *a = &m->acia;
    acia_update(m);
    if (!reg) {                              /* CTS high: its bit set, and the transmitter never ready (the 6850) */
        int cts = m->cpu.cycles >= a->cts_at ? a->cts_next : a->cts;
        return cts ? (uint8_t)((a->sr | SR_CTS) & ~SR_TDRE) : a->sr;
    }
    a->sr &= (uint8_t)~(SR_RDRF | SR_OVRN);
    acia_update(m);
    return a->rdr;
}

MX_HOT static void acia_write(mx_machine_t *m, int reg, uint8_t v)
{
    mx_acia_t *a = &m->acia;
    acia_update(m);
    if (!reg) {
        a->cr = v;
        if ((v & 3) == 3) {
            a->in_reset = 1;
            a->sr = 0;
            a->tx_full = a->shifting = 0;
        } else if (a->in_reset) {
            a->in_reset = 0;
            a->sr = SR_TDRE;
        }
    } else {
        a->tdr = v;
        a->tx_full = 1;
    }
    acia_update(m);
}

/* ------------------------------------------------------------------ the DAC --- */
static inline __attribute__((always_inline)) void cv_set(mx_machine_t *m, int ch, int range, uint16_t code, int fast)
{
    float volts = (float)(code & 0x7FF8) * (5.0f / 32768.0f);
    if (range & 2)
        volts = ch < 48 && (ch & 7) == MX_CV_FREQ ? volts * (FILTER_RANGE_SPAN / 5.0f) + FILTER_RANGE_LOW
                                                  : volts - 2.5f;
    m->cv_code[ch] = (uint16_t)((code >> 3 & 0x0FFF) | range << 12);
    m->hold[ch] = volts;
    if (fast && ch < 48)                     /* the voices' second multiplexer, straight to the pin */
        m->pin[ch] = volts;
}

/* (our OS's, called from the flash: the RAM is too far from it for a plain call) */
void mx_cv_write(mx_machine_t *m, int ch, int range, uint16_t code, int fast) { cv_set(m, ch, range, code, fast); }

MX_HOT static void cv_deliver(mx_machine_t *m)
{
    cv_set(m, (m->route >> 1) & 0x3F, (m->route >> 7) & 3, (uint16_t)(m->dac_hi << 8 | m->dac_lo),
                !(m->dac_hi & 0x80));        /* (FAST: active low) */
}

MX_HOT static void dac_write(mx_machine_t *m, uint16_t a, uint8_t v)
{
    if (a & 1) {
        m->dac_lo = v;
    } else {
        m->dac_hi = v;
        m->route = a & 0x3FF;
    }
    if (!(m->dac_lo & 0x04))
        cv_deliver(m);
}

/* ------------------------------------------------------------------ the bus --- */
MX_HOT static uint8_t io_read(mx_machine_t *m, uint16_t a)
{
    int t;
    switch (a & 0x1C00) {
    case 0x0000:
    case 0x0400:
    case 0x0800:
    case 0x0C00:
        t = (a >> 10) & 3;
        break;
    case 0x1400:                             /* (the system timer and the ACIA: the lines looked at again) */
        m->line_at = 0;
        if (!(a & 0x0200))
            return acia_read(m, a & 1);
        t = 4;
        break;
    case 0x1800:
        return (a & 2) ? 0x00 : m->row[a & 1];
    default:
        return 0xFF;
    }
    if ((a & 3) == 3)
        return 0xFF;
    pit_sync(m, t, 1u << (a & 3));
    return pit_read(&m->pit[t], a & 3);
}

/* the page maps from the bank latch (inlined: RAM code and the flash both call it) */
static inline __attribute__((always_inline)) void map_pages(mx_machine_t *m)
{
    int p;
    for (p = 0; p < 8; p++) {
        m->rmap[p] = p >= 4 && m->rom ? m->rom + (p - 4) * 0x2000 : 0;
        m->wmap[p] = 0;
    }
    m->rmap[1] = m->patch ? m->patch + ((m->bank & 7) << 13) : 0;
    m->wmap[3] = m->ram + ((m->bank & 3) << 13);
    m->rmap[3] = m->wmap[3];
}

MX_HOT static void latch_write(mx_machine_t *m, uint16_t a, uint8_t v)
{
    int which = (a >> 7) & 7;
    switch (which) {
    case 0:
    case 1:
        if (v & 1)
            m->lat259[which] |= (uint8_t)(1 << (a & 7));
        else
            m->lat259[which] &= (uint8_t)~(1 << (a & 7));
        break;
    case 2:
        m->vctl = v & 0x3F;
        break;
    case 3:
        m->bank = v & 7;
        map_pages(m);
        break;
    default:
        m->led[which - 4] = v;
        break;
    }
}

MX_HOT __attribute__((noinline)) static void io_write(mx_machine_t *m, uint16_t a, uint8_t v)
{
    switch (a & 0x1C00) {
    case 0x0000:
    case 0x0400:
    case 0x0800:
    case 0x0C00: {
        int t = (a >> 10) & 3;
        pit_sync(m, t, pit_write_mask(a & 3, v));
        pit_write(&m->pit[t], a & 3, v);
        break;
    }
    case 0x1000:
        dac_write(m, a, v);
        break;
    case 0x1400:
        m->line_at = 0;
        if (a & 0x0200) {
            pit_sync(m, 4, pit_write_mask(a & 3, v));
            pit_write(&m->pit[4], a & 3, v);
        } else {
            acia_write(m, a & 1, v);
        }
        break;
    case 0x1C00:
        latch_write(m, a, v);
        break;
    default:
        break;
    }
}

/* the core's every access inline through the page maps (mx_board.c); I/O and the empty pages out of line. The core
 * passes its own address, which is the machine's */
MX_HOT __attribute__((noinline)) static uint8_t low_read(mx_machine_t *m, uint16_t a)
{
    return a < 0x2000 ? io_read(m, a) : 0xFF;
}

MX_HOT static inline __attribute__((always_inline)) uint8_t m_read(void *ctx, uint16_t a)
{
    mx_machine_t *m = ctx;
    const uint8_t *page = m->rmap[a >> 13];
    return page ? page[a & 0x1FFF] : low_read(m, a);
}

MX_HOT static inline __attribute__((always_inline)) void m_write(void *ctx, uint16_t a, uint8_t v)
{
    mx_machine_t *m = ctx;
    uint8_t *page = m->wmap[a >> 13];
    if (page)
        page[a & 0x1FFF] = v;
    else if (a < 0x2000)
        io_write(m, a, v);
}

/* ------------------------------------------------------------------ the run --- */
void mx_machine_init(mx_machine_t *m, const uint8_t *rom, const uint8_t *patch)
{
    m->rom = rom;
    m->patch = patch;
    map_pages(m);
    m->irq_entry = rom ? (uint16_t)(rom[0x7FF8] << 8 | rom[0x7FF9]) : 0;
}

void mx_machine_reset(mx_machine_t *m)
{
    int t;
    memset(&m->cpu, 0, sizeof m->cpu);
    m->cpu.ctx = m;
    m->cpu.read = m_read;
    m->cpu.write = m_write;
    for (t = 0; t < 5; t++) {
        pit_init(&m->pit[t]);
        m->pit_at[t][0] = m->pit_at[t][1] = m->pit_at[t][2] = 0;
    }
    memset(&m->acia, 0, sizeof m->acia);
    m->acia.in_reset = 1;
    m->rx_tail = m->rx_head;
    m->tx_tail = m->tx_head;
    m->bank = 0;
    map_pages(m);
    m->runs = 0;
    m->line_at = 0;
    m->dac_hi = m->dac_lo = 0;
    m->route = 0;
    m->lat259[0] = m->lat259[1] = 0;
    m->vctl = 0;
    memset(m->led, 0xFF, sizeof m->led);     /* (active low: dark) */
    m->row[0] = m->row[1] = 0;               /* no switch held */
    for (t = 0; t < MX_NCV; t++) {
        m->cv_code[t] = 0;
        m->hold[t] = m->pin[t] = 0.0f;
    }
    m6809_reset(&m->cpu);
}

/* The RAM of a unit never used. Zero, but for each voice's last DCO 1 and DCO 2 periods (+$A0, +$A2 of the voice's
 * block), set to $11C1, the count the boot loads into every DCO timer: the OS reads them before it sets them, and its
 * phase-keeping loop never ends on a period of 0 (rea.md "The emulator") */
void mx_ram_power_on(mx_machine_t *m)
{
    int v, k;
    memset(m->ram, 0, sizeof m->ram);
    for (v = 0; v < MX_NVOICES; v++) {
        for (k = 0; k < 2; k++) {
            m->ram[v * 0x300 + 0xA0 + 2 * k] = 0x11;
            m->ram[v * 0x300 + 0xA1 + 2 * k] = 0xC1;
        }
    }
}

/* the IRQ (the system timer's OUT2) and FIRQ (the ACIA) lines, and the cycle before which neither can change: the
 * timer's counter 2 keeps its OUT, the ACIA has no byte arriving nor finishing. A bus access to the system timer or
 * the ACIA, and a MIDI byte put, look again at the next instruction (line_at 0); the DCO timers, the DAC and the
 * latches drive neither line */

MX_HOT static void lines(mx_machine_t *m)
{
    const mx_acia_t *a = &m->acia;
    uint64_t now = m->cpu.cycles, q;
    pit_sync(m, 4, 1u << 2);
    acia_update(m);
    m6809_set_irq(&m->cpu, !m->pit[4].c[2].out);
    m6809_set_firq(&m->cpu, (m->acia.sr & SR_IRQ) != 0);
    q = pit_quiet(&m->pit[4], 2);
    if (!a->in_reset) {
        if (m->rx_head != m->rx_tail)
            q = a->rx_next > now && a->rx_next - now < q ? a->rx_next - now : a->rx_next > now ? q : 0;
        if (a->shifting)
            q = a->tx_done > now && a->tx_done - now < q ? a->tx_done - now : a->tx_done > now ? q : 0;
        if (a->tx_full)
            q = 0;
    }
    m->line_at = now + q;
}

/* the core inlined (m6809_exec), and the lines looked at only when line_at is due: a bus access to the timers or the
 * ACIA, or a MIDI byte put, zeroes it */
MX_HOT static void run_ram(mx_machine_t *m, uint64_t until)
{
    m6809 *c = &m->cpu;
    uint16_t entry = m->irq_entry;
    while (c->cycles < until) {
        uint64_t stop;
        if (c->cycles >= m->line_at) {
            lines(m);
            m->n_lines++;
        }
        stop = m->line_at < until ? m->line_at : until;
        do {
            uint16_t pc0 = c->pc;
            m6809_exec(c);
            m->n_steps++;
            if (c->pc == entry && pc0 != entry)
                m->runs++;
        } while (c->cycles < stop && m->line_at);
    }
}

void mx_run(mx_machine_t *m, uint64_t until)
{
    void (*volatile run)(mx_machine_t *, uint64_t) = run_ram;   /* (RAM code: through a pointer) */
    run(m, until);
}

/* ------------------------------------------------------------------ the app's side --- */
int mx_midi_put(mx_machine_t *m, uint8_t b)
{
    if (m->rx_head - m->rx_tail >= MX_RX_RING)
        return 0;
    if (m->rx_head == m->rx_tail && m->cpu.cycles > m->acia.rx_next)
        m->acia.rx_next = m->cpu.cycles;     /* a byte after a silence: it starts arriving now */
    m->rx[m->rx_head & (MX_RX_RING - 1)] = b;
    m->rx_head++;
    m->line_at = 0;
    return 1;
}

uint32_t mx_midi_room(const mx_machine_t *m) { return MX_RX_RING - (m->rx_head - m->rx_tail); }

int mx_midi_take(mx_machine_t *m, uint8_t *b)
{
    if (m->tx_tail == m->tx_head)
        return 0;
    *b = m->tx[m->tx_tail & (MX_TX_RING - 1)];
    m->tx_tail++;
    return 1;
}

void mx_cv_advance(mx_machine_t *m, float k)
{
    const float to_pin = HOLD_CAP / (HOLD_CAP + PIN_CAP);
    int i;
    for (i = 0; i < MX_NCV; i++) {
        float moved = (m->hold[i] - m->pin[i]) * k;
        m->pin[i] += moved * to_pin;
        m->hold[i] -= moved * (1.0f - to_pin);
    }
}

uint16_t mx_dco_count(const mx_machine_t *m, int voice, int dco)
{
    return m->pit[(dco ? 2 : 0) + (voice >= 3 ? 1 : 0)].c[voice % 3].cr;
}

void mx_dco_write(mx_machine_t *m, int voice, int dco, uint16_t count)
{
    m->pit[(dco ? 2 : 0) + (voice >= 3 ? 1 : 0)].c[voice % 3].cr = count;
}

void mx_range_write(mx_machine_t *m, int voice, int dco, int high)
{
    uint8_t bit = (uint8_t)(1u << voice), *latch = &m->lat259[dco ? 1 : 0];
    *latch = (uint8_t)(high ? *latch | bit : *latch & ~bit);
}

int mx_range_high(const mx_machine_t *m, int voice, int dco) { return m->lat259[dco ? 1 : 0] >> voice & 1; }

static const uint8_t SEG[11] = {0xF3, 0x41, 0x3B, 0x79, 0xC9, 0xF8, 0xFA, 0x51, 0xFB, 0xF9, 0x08};   /* 0-9 and - */
#define SEG_POINT 0x04u

void mx_display(const mx_machine_t *m, char out[8])
{
    int d, k, n = 0;
    for (d = 0; d < 3; d++) {
        uint8_t lit = (uint8_t)~m->led[d];
        char c = (lit & ~0x04) ? '?' : ' ';
        for (k = 0; k < 11; k++)
            if ((uint8_t)(lit & ~0x04) == SEG[k])
                c = "0123456789-"[k];
        out[n++] = c;
        if (lit & 0x04)
            out[n++] = '.';
    }
    out[n] = 0;
}

void mx_display_set(mx_machine_t *m, uint32_t number, uint32_t points)
{
    uint8_t digit[3] = {(uint8_t)(number / 100 % 10), (uint8_t)(number / 10 % 10), (uint8_t)(number % 10)};
    uint32_t d;
    for (d = 0; d < 3; d++)
        m->led[d] = (uint8_t)~(SEG[digit[d]] | (points >> d & 1 ? SEG_POINT : 0));
}
