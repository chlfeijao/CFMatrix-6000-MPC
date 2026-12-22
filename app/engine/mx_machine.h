/* Copyright (c) 2026 Conte Audio Lab */
/* The Oberheim Matrix-1000's processor board around the 6809 core (engine/m6809.c), for the firmware: the player's
 * OS ROM and patch ROM, the battery-backed RAM behind the bank latch, the five 82C54 timers, the DAC and its
 * sample-and-hold network, the MIDI ACIA, the voice latches, the panel's switches, digits and LEDs. The map is the
 * research emulator's (tools/emu/m1000.c in the research repository; rea.md "Hardware"):
 *
 *   $0000-$0FFF  four 82C54 clocked by E (2 MHz): counter n of the first two is DCO 1 of voice n (then n + 3), of the
 *                last two DCO 2
 *   $1000-$13FF  the DAC: an even address latches the route (channel = (address >> 1) & $3F, A7-A8 the range) and the
 *                high byte (bit 7 FAST, active low), the odd one the low byte (bit 2 the multiplexer's enable, low)
 *   $1400-$15FF  A9 = 0 the 6850 ACIA (MIDI, 31250 baud, its IRQ the FIRQ); A9 = 1 the system 82C54 (OUT2 low: IRQ)
 *   $1800-$1BFF  the switches: row 0 the keys 0-7, row 1 SEL, BANK, +, -, ENTER, 8, 9 (pressed is 1)
 *   $1C00-$1FFF  latches: DCO ranges and noise ($1C00, $1C80), MUTE / SYNC / wave select ($1D00), the bank ($1D80),
 *                the three digits ($1E00-$1F00) and the LEDs ($1F80)
 *   $2000-$3FFF  the patch ROM's 8 KiB bank;  $6000-$7FFF the RAM's 8 KiB bank;  $8000-$FFFF the OS
 *
 * The CV network follows matrixHardware.cpp of Retromulator (discoDSP) and MTRX-1K (GPR Music Project), GPL-3.0: the multiplexer charges a 33 nF hold
 * capacitor that feeds 6.8 nF at the CEM3396's pin through 1 MOhm, FAST low reaching the pin at once; the DAC's 15
 * bits give 0 to 5 V, the bipolar range -2.5 to 2.5 V, the VCF frequency's its own span. */
#pragma once
#include <stdint.h>

#include "m6809.h"
#include "pit8254.h"

#define MX_CLOCK_HZ 2000000u
#define MX_OS_BYTES 0x8000u
#define MX_PATCH_BYTES 0x10000u
#define MX_RAM_BYTES 0x8000u
#define MX_NCV 64
#define MX_NVOICES 6
#define MX_RX_RING 16384u                /* MIDI bytes waiting for the ACIA (a power of two) */
#define MX_TX_RING 2048u                 /* bytes the ACIA sent, for the app (a power of two) */

/* a voice's eight channels: v * 8 + these; 48 + v the mix (balance), 54 + v the resonance */
enum { MX_CV_WSA, MX_CV_FREQ, MX_CV_VCA1, MX_CV_PWA, MX_CV_VCA2, MX_CV_PWB, MX_CV_FM, MX_CV_WSB };
#define MX_CV_MIX(v) (48 + (v))
#define MX_CV_RES(v) (54 + (v))

/* the switches' bits: row 0 keys 0-7; row 1 these */
#define MX_SW1_SEL 0x01
#define MX_SW1_BANK 0x02
#define MX_SW1_ENTER 0x04

typedef struct {
    uint8_t cr, sr, rdr, tdr;
    uint8_t in_reset, tx_full, shifting, shift_byte;
    uint8_t cts, cts_next;               /* the CTS input: its level, and the one it takes at cts_at */
    uint64_t cts_at;
    uint64_t tx_done, rx_next;
    uint32_t lost;
} mx_acia_t;

typedef struct {
    m6809 cpu;
    const uint8_t *rom;                  /* the OS, 32 KiB at $8000, or 0: ours runs the board (engine/os.h) */
    const uint8_t *patch;                /* the patch ROM, 64 KiB, or 0: its window reads $FF */
    uint8_t ram[MX_RAM_BYTES];
    uint8_t bank;                        /* $1D80: VA13-VA15 */
    const uint8_t *rmap[8];              /* the 8 KiB pages the core reads straight (ROM, RAM, the patch window), */
    uint8_t *wmap[8];                    /* and writes (the RAM): 0 goes through the bus (mx_machine.c) */
    pit8254 pit[5];                      /* 0-3 the DCO timers, 4 the system timer */
    uint64_t pit_at[5][3];               /* the cycle each counter was last brought up to */
    mx_acia_t acia;
    uint8_t rx[MX_RX_RING];
    volatile uint32_t rx_head, rx_tail;  /* the render puts, the machine takes */
    uint8_t tx[MX_TX_RING];
    volatile uint32_t tx_head, tx_tail;  /* the machine puts, the main loop takes */
    uint8_t dac_hi, dac_lo;
    uint16_t route;
    uint16_t cv_code[MX_NCV];            /* the last DAC code per channel, plus 4096 x its range bits */
    float hold[MX_NCV], pin[MX_NCV];     /* volts on the hold capacitor and at the pin */
    uint8_t lat259[2];                   /* $1C00 (DCO 1 range, noise in bit 6), $1C80 (DCO 2 range) */
    uint8_t vctl;                        /* $1D00 */
    uint8_t led[4];                      /* $1E00, $1E80, $1F00: the digits; $1F80 the LEDs (all active low) */
    uint8_t row[2];                      /* the switches, pressed is 1 */
    uint16_t irq_entry;                  /* the IRQ vector: each engine run starts there */
    uint32_t runs;                       /* engine runs since the reset */
    uint64_t line_at;                    /* the IRQ and FIRQ lines are looked at again from this cycle */
    uint32_t n_steps, n_lines;           /* instructions run and looks at the lines, counted (for the timings) */
} mx_machine_t;

/* ROM and patch ROM in place; the RAM as it is (the caller loads or clears it) */
void mx_machine_init(mx_machine_t *m, const uint8_t *rom, const uint8_t *patch);
void mx_machine_reset(mx_machine_t *m);                 /* power on: the CPU, timers, ACIA, latches and switches;
                                                         * the RAM kept */
void mx_ram_power_on(mx_machine_t *m);                  /* a RAM never used: zero, but for the DCOs' last periods */
void mx_run(mx_machine_t *m, uint64_t until);           /* to that CPU cycle */
/* the OS is calibrating the voices (MUTE on): it counts the edges of PULSE, the voices' mix through a comparator, which
 * reaches the ACIA's CTS input; mx_pulse gives that line's next level and the cycle it takes it */
static inline int mx_calibrating(const mx_machine_t *m) { return (m->vctl & 0x02) != 0; }
static inline void mx_pulse(mx_machine_t *m, int level, uint64_t at)
{
    m->acia.cts = m->acia.cts_next;
    m->acia.cts_next = (uint8_t)level;
    m->acia.cts_at = at;
}

int mx_midi_put(mx_machine_t *m, uint8_t b);            /* render: a byte to the ACIA; 0 the ring is full */
uint32_t mx_midi_room(const mx_machine_t *m);
int mx_midi_take(mx_machine_t *m, uint8_t *b);          /* main loop: a byte the OS sent; 0 none */

/* the CVs' RC network through one step, k = 1 - exp(-step / (R C_series)) */
void mx_cv_advance(mx_machine_t *m, float k);
/* the count last written to a DCO's timer (dco 0 DCO 1, 1 DCO 2) */
uint16_t mx_dco_count(const mx_machine_t *m, int voice, int dco);
int mx_range_high(const mx_machine_t *m, int voice, int dco);

/* our own operating system's hands on the board (engine/os_voice.h), what the 6809's bus accesses come to: a 15-bit
 * code to a channel of the converter (range as A7-A8, fast past the smoothing), a DCO's timer count and range */
void mx_cv_write(mx_machine_t *m, int ch, int range, uint16_t code, int fast);
void mx_dco_write(mx_machine_t *m, int voice, int dco, uint16_t count);
void mx_range_write(mx_machine_t *m, int voice, int dco, int high);
/* the three digits as text: "123", "1.2-" (a decimal point after its digit), '?' an unknown pattern */
void mx_display(const mx_machine_t *m, char out[8]);
void mx_display_set(mx_machine_t *m, uint32_t number, uint32_t points);   /* points: bit d after digit d */
