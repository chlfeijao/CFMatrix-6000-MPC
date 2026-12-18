/* Copyright (c) 2026 Conte Audio Lab */
/* A Motorola MC6809 core, cycle-exact at the instruction level: every instruction takes the cycles of the MC6809
 * datasheet, indexed-mode extras and long-branch-taken extras included, and the interrupts take theirs (NMI and IRQ
 * 19, FIRQ 10, 7 when they end a CWAI). Memory goes through the read and write callbacks, so the machine around it maps
 * ROM, RAM and I/O. A research tool: it runs the Oberheim Matrix-1000 OS on the host as the reference that the
 * firmware's engine is checked against.
 *
 * Undefined opcodes run as the commonly documented aliases (01/41/51/61/71 NEG, 02/42/52/62/72 COM if C else NEG,
 * 05.. LSR, 0B.. DEC, 4E/5E CLR, 1B NOP, 38 ANDCC, 3E a reset through $FFFE stacked like SWI, 87/C7 and 8F/CF stores
 * into their own immediate bytes, 14/15/CD halt; a $10/$11 prefix before an opcode of no page 2/3 meaning is skipped
 * at one cycle, $10 $20 is LBRA); undefined indexed postbytes and TFR/EXG register codes run as best guesses. All of
 * them are counted in illegal_count, with the last one's address and opcode, so a run can tell it left real code. */
#pragma once
#include <stdint.h>

typedef struct m6809 m6809;

enum { M6809_RUN, M6809_CWAI, M6809_SYNC, M6809_HALT };

#define CC_E 0x80
#define CC_F 0x40
#define CC_H 0x20
#define CC_I 0x10
#define CC_N 0x08
#define CC_Z 0x04
#define CC_V 0x02
#define CC_C 0x01

struct m6809 {
    uint8_t a, b, dp, cc;
    uint16_t x, y, u, s, pc;
    uint64_t cycles;        /* since the core was cleared */

    void *ctx;
    uint8_t (*read)(void *ctx, uint16_t a);
    void (*write)(void *ctx, uint16_t a, uint8_t v);

    uint8_t irq, firq;      /* the lines' levels: nonzero asserted */
    uint8_t nmi_pending;    /* an NMI edge, latched until taken */
    uint8_t nmi_armed;      /* NMI is ignored after reset until the program loads S */
    uint8_t state;          /* M6809_RUN, _CWAI (state stacked, waiting), _SYNC, _HALT */

    uint32_t illegal_count; /* undefined opcodes, postbytes and register codes executed */
    uint16_t illegal_pc;    /* the last one's instruction address */
    uint16_t illegal_op;    /* and its opcode, with a $10/$11 prefix in the high byte */

    int extra;              /* internal: cycles the current instruction adds to its base */
    uint16_t op_pc;         /* internal: the current instruction's address */
    uint16_t op_code;       /* internal: the current opcode with its prefix */
};

void m6809_reset(m6809 *c);                   /* registers per the RESET sequence; PC from $FFFE */
int m6809_step(m6809 *c);                     /* one instruction, an interrupt's entry, or one idle cycle; cycles */
void m6809_set_irq(m6809 *c, int level);
void m6809_set_firq(m6809 *c, int level);
void m6809_nmi(m6809 *c);                     /* a falling edge on NMI */
