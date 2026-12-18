/* Copyright (c) 2026 Conte Audio Lab */
/* An Intel 82C54 programmable interval timer: three 16-bit counters, each with its control word, count register,
 * counting element, output latch and status, read-back included. Binary counting only (a BCD control word is
 * counted in binary and flagged in bcd_seen).
 *
 * Every GATE is taken as tied high, as on the Matrix-1000's board for all but the DCO 1 counters, whose gates the
 * voices' sync logic drives (with no audio here, they are held high too). So modes 1 and 5, which wait for a rising
 * edge on GATE, are programmed but never start, and modes 0, 2, 3 and 4 count as soon as their count is loaded.
 *
 * A counter is advanced by a number of its own CLK pulses (pit_advance), not tick by tick: the counting is computed
 * a half-period or a period at a time, so a counter can be left alone for seconds and caught up on its next access.
 * Timing follows the datasheet: a count written goes into the counting element on the next CLK pulse; in modes 2
 * and 3 a count written while counting waits for the end of the period (mode 2) or of the half-period (mode 3);
 * mode 3 decrements by two, its OUT high for (N+1)/2 clocks and low for N/2 (an odd N's high half the longer one). The
 * counting element read back in mode 3 is the datasheet's, within one count for an odd N. */
#pragma once
#include <stdint.h>

typedef struct {
    uint8_t ctrl;          /* the control word's low six bits: RW1 RW0 M2 M1 M0 BCD */
    uint8_t mode;          /* 0-5 */
    uint8_t rw;            /* 1 LSB only, 2 MSB only, 3 LSB then MSB */
    uint16_t cr;           /* the count register, as written */
    uint8_t write_msb;     /* rw 3: the next count byte written is the MSB */
    uint8_t null_count;    /* a count written and not yet in the counting element */
    uint8_t load_pending;  /* the count register goes into the counting element on the next CLK */
    uint8_t counting;      /* the counting element holds a count and counts */
    uint8_t tc_done;       /* modes 0 and 4: the terminal count of this count has come (OUT is final) */
    uint32_t ce;           /* the counting element; 65536 stands for a count of 0 */
    uint8_t out;
    uint8_t ol_latched, read_msb; /* output latch held; rw 3: the next byte read is the MSB */
    uint16_t ol;
    uint8_t status_latched, status;
} pit_counter;

typedef struct {
    pit_counter c[3];
    uint32_t writes[3];    /* complete counts written, per counter */
    uint8_t bcd_seen;
} pit8254;

void pit_init(pit8254 *p);                         /* power on: no mode, OUT high, nothing counting */
uint32_t pit_quiet(const pit8254 *p, int n);       /* the CLK pulses counter n takes before its OUT may change */
void pit_write(pit8254 *p, int reg, uint8_t v);    /* reg 0-2 a counter, 3 the control word */
/* and, inline in the unit that includes pit8254.c (mx_board.c), for the bus:
 *   pit_advance(p, n, clocks)   counter n through this many CLK pulses
 *   pit_read(p, reg)            reg 0-2; reading 3 gives $FF (no register there) */
