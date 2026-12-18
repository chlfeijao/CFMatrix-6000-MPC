/* Copyright (c) 2026 Conte Audio Lab */
/* The MC6809 core (m6809.h). Timings are the MC6809 datasheet's: a base count per opcode and addressing mode, the
 * indexed postbyte's extra cycles, one cycle per byte a PSH/PUL moves, and one more when a long conditional branch is
 * taken. The memory callbacks see each operand access once (a read-modify-write instruction reads and then writes;
 * CLR reads too, as the chip does), not the chip's dummy bus cycles.
 *
 * Laid out for the FM-1's in-order core, which runs some 450,000 of its instructions a second: one switch over the
 * 256 first-page opcodes, each case with its addressing mode written out, the helpers inlined into it and the flags
 * set without branches. It runs instruction for instruction as the research core does (tools/emu/m6809.c in the
 * research repository), whose tests (tools/emu/test_m6809.c) it passes too. */
#include "m6809.h"
#include "mx_ram.h"

#define INL static inline __attribute__((always_inline))
#define D ((uint16_t)(c->a << 8 | c->b))

#ifdef M6809_READ             /* the bus called directly with the core's own address (mx_board.c) */
#define RD(a) M6809_READ(c, (uint16_t)(a))
#define WR(a, v) M6809_WRITE(c, (uint16_t)(a), (uint8_t)(v))
#else
#define RD(a) c->read(c->ctx, (uint16_t)(a))
#define WR(a, v) c->write(c->ctx, (uint16_t)(a), (uint8_t)(v))
#endif

INL uint16_t rd16(m6809 *c, uint16_t a) {
    uint8_t hi = RD(a);
    return (uint16_t)(hi << 8 | RD(a + 1));
}

INL void wr16(m6809 *c, uint16_t a, uint16_t v) {
    WR(a, v >> 8);
    WR(a + 1, v);
}

INL uint8_t fetch(m6809 *c) {
    uint16_t pc = c->pc;
    c->pc = (uint16_t)(pc + 1);
    return RD(pc);
}

/* (out of line, as the 16-bit reads of the operands: the RAM code has no room for them in every case) */
MX_HOT __attribute__((noinline)) static uint16_t fetch16(m6809 *c) {
    uint16_t pc = c->pc;
    c->pc = (uint16_t)(pc + 2);
    return rd16(c, pc);
}

MX_HOT __attribute__((noinline)) static uint16_t read16(m6809 *c, uint16_t a) { return rd16(c, a); }

INL void set_d(m6809 *c, uint16_t v) {
    c->a = (uint8_t)(v >> 8);
    c->b = (uint8_t)v;
}

MX_HOT static void illegal(m6809 *c) {
    c->illegal_count++;
    c->illegal_pc = c->op_pc;
    c->illegal_op = c->op_code;
}

INL void push8(m6809 *c, uint16_t *sp, uint8_t v) {
    *sp = (uint16_t)(*sp - 1);
    WR(*sp, v);
}

INL uint8_t pull8(m6809 *c, uint16_t *sp) {
    uint8_t v = RD(*sp);
    *sp = (uint16_t)(*sp + 1);
    return v;
}

MX_HOT __attribute__((noinline)) static void push16(m6809 *c, uint16_t *sp, uint16_t v) {
    push8(c, sp, (uint8_t)v);
    push8(c, sp, (uint8_t)(v >> 8));
}

INL uint16_t pull16(m6809 *c, uint16_t *sp) {
    uint8_t hi = pull8(c, sp);
    return (uint16_t)(hi << 8 | pull8(c, sp));
}

/* ---- flags: a result's N and Z (and V, C, H) put into CC at once ---- */

#define N8(r) (((r) >> 4) & CC_N)
#define N16(r) (((r) >> 12) & CC_N)
#define Z8(r) ((uint8_t)(r) == 0 ? CC_Z : 0)
#define Z16(r) ((uint16_t)(r) == 0 ? CC_Z : 0)

INL void put_cc(m6809 *c, unsigned mask, unsigned v) { c->cc = (uint8_t)((c->cc & ~mask) | v); }

INL void logic8(m6809 *c, uint8_t r) { put_cc(c, CC_N | CC_Z | CC_V, N8(r) | Z8(r)); }    /* V cleared */
INL void logic16(m6809 *c, uint16_t r) { put_cc(c, CC_N | CC_Z | CC_V, N16(r) | Z16(r)); }

INL uint8_t add8(m6809 *c, uint8_t a, uint8_t b, unsigned carry) {
    unsigned r = (unsigned)a + b + carry;
    put_cc(c, CC_H | CC_N | CC_Z | CC_V | CC_C,
           ((a ^ b ^ r) & 0x10) << 1 | N8(r) | Z8(r) | ((a ^ r) & (b ^ r) & 0x80) >> 6 | (r >> 8 & 1));
    return (uint8_t)r;
}

INL uint8_t sub8(m6809 *c, uint8_t a, uint8_t b, unsigned borrow) {   /* H is undefined: left alone */
    unsigned r = (unsigned)a - b - borrow;
    put_cc(c, CC_N | CC_Z | CC_V | CC_C, N8(r) | Z8(r) | ((a ^ b) & (a ^ r) & 0x80) >> 6 | (r >> 8 & 1));
    return (uint8_t)r;
}

INL uint16_t add16(m6809 *c, uint16_t a, uint16_t b) {
    uint32_t r = (uint32_t)a + b;
    put_cc(c, CC_N | CC_Z | CC_V | CC_C, N16(r) | Z16(r) | ((a ^ r) & (b ^ r) & 0x8000) >> 14 | (r >> 16 & 1));
    return (uint16_t)r;
}

INL uint16_t sub16(m6809 *c, uint16_t a, uint16_t b) {
    uint32_t r = (uint32_t)a - b;
    put_cc(c, CC_N | CC_Z | CC_V | CC_C, N16(r) | Z16(r) | ((a ^ b) & (a ^ r) & 0x8000) >> 14 | (r >> 16 & 1));
    return (uint16_t)r;
}

/* The single-operand group by low opcode nibble (NEG COM LSR ROR ASR ASL ROL DEC INC TST CLR and the aliases); the
 * cases pass a constant lo, so each inlines to its own few instructions. */
INL uint8_t unary(m6809 *c, int lo, uint8_t m) {
    uint8_t r;
    if (lo == 0x2)                              /* undefined: COM if C, else NEG */
        lo = c->cc & CC_C ? 0x3 : 0x0;
    switch (lo) {
    case 0x0: case 0x1:
        return sub8(c, 0, m, 0);
    case 0x3:
        r = (uint8_t)~m;
        put_cc(c, CC_N | CC_Z | CC_V | CC_C, N8(r) | Z8(r) | CC_C);
        return r;
    case 0x4: case 0x5:
        r = (uint8_t)(m >> 1);
        put_cc(c, CC_N | CC_Z | CC_C, Z8(r) | (m & 1u));
        return r;
    case 0x6:
        r = (uint8_t)(m >> 1 | (c->cc & CC_C) << 7);
        put_cc(c, CC_N | CC_Z | CC_C, N8(r) | Z8(r) | (m & 1u));
        return r;
    case 0x7:
        r = (uint8_t)((m >> 1) | (m & 0x80));
        put_cc(c, CC_N | CC_Z | CC_C, N8(r) | Z8(r) | (m & 1u));
        return r;
    case 0x8:
        r = (uint8_t)(m << 1);
        put_cc(c, CC_N | CC_Z | CC_V | CC_C, N8(r) | Z8(r) | ((m ^ r) & 0x80u) >> 6 | (unsigned)m >> 7);
        return r;
    case 0x9:
        r = (uint8_t)(m << 1 | (c->cc & CC_C));
        put_cc(c, CC_N | CC_Z | CC_V | CC_C, N8(r) | Z8(r) | ((m ^ (m << 1)) & 0x80u) >> 6 | (unsigned)m >> 7);
        return r;
    case 0xA: case 0xB:
        r = (uint8_t)(m - 1);
        put_cc(c, CC_N | CC_Z | CC_V, N8(r) | Z8(r) | (m == 0x80 ? CC_V : 0));
        return r;
    case 0xC:
        r = (uint8_t)(m + 1);
        put_cc(c, CC_N | CC_Z | CC_V, N8(r) | Z8(r) | (m == 0x7F ? CC_V : 0));
        return r;
    case 0xD:
        logic8(c, m);
        return m;
    default:                                    /* 0xF CLR, 0xE the undefined CLR alias of the inherent forms */
        put_cc(c, CC_N | CC_Z | CC_V | CC_C, CC_Z);
        return 0;
    }
}

#define UNDEFINED_UNARY(lo) ((lo) == 0x1 || (lo) == 0x2 || (lo) == 0x5 || (lo) == 0xB)

MX_HOT __attribute__((noinline)) static void mem_unary(m6809 *c, uint16_t ea, int lo) {
    if (UNDEFINED_UNARY(lo))
        illegal(c);
    uint8_t r = unary(c, lo, RD(ea));
    if (lo != 0xD)
        WR(ea, r);
}

INL int cond(m6809 *c, int n) {                  /* n is constant in each case */
    unsigned cc = c->cc;
    int r;
    switch (n >> 1) {
    case 0: r = 1; break;                                         /* BRA / BRN */
    case 1: r = !(cc & (CC_C | CC_Z)); break;                     /* BHI / BLS */
    case 2: r = !(cc & CC_C); break;                              /* BCC / BCS */
    case 3: r = !(cc & CC_Z); break;                              /* BNE / BEQ */
    case 4: r = !(cc & CC_V); break;                              /* BVC / BVS */
    case 5: r = !(cc & CC_N); break;                              /* BPL / BMI */
    case 6: r = !((cc >> 2 ^ cc) & CC_V); break;                  /* BGE / BLT: N == V */
    default: r = !(cc & CC_Z) && !((cc >> 2 ^ cc) & CC_V); break; /* BGT / BLE */
    }
    return n & 1 ? !r : r;
}

/* ---- addressing ---- */

MX_HOT static uint16_t ea_indexed(m6809 *c) {    /* the postbyte's extra cycles into c->extra */
    uint8_t pb = fetch(c);
    uint16_t *r;
    uint16_t ea;
    int extra;
    switch ((pb >> 5) & 3) {
    case 0: r = &c->x; break;
    case 1: r = &c->y; break;
    case 2: r = &c->u; break;
    default: r = &c->s; break;
    }
    if (!(pb & 0x80)) {                         /* 5-bit offset */
        int off = pb & 0x1F;
        c->extra = 1;
        return (uint16_t)(*r + (off & 0x10 ? off - 0x20 : off));
    }
    switch (pb & 0x0F) {
    case 0x0: ea = *r; *r = (uint16_t)(*r + 1); extra = 2; break;
    case 0x1: ea = *r; *r = (uint16_t)(*r + 2); extra = 3; break;
    case 0x2: *r = (uint16_t)(*r - 1); ea = *r; extra = 2; break;
    case 0x3: *r = (uint16_t)(*r - 2); ea = *r; extra = 3; break;
    case 0x4: ea = *r; extra = 0; break;
    case 0x5: ea = (uint16_t)(*r + (int8_t)c->b); extra = 1; break;
    case 0x6: ea = (uint16_t)(*r + (int8_t)c->a); extra = 1; break;
    case 0x8: ea = (uint16_t)(*r + (int8_t)fetch(c)); extra = 1; break;
    case 0x9: ea = (uint16_t)(*r + fetch16(c)); extra = 4; break;
    case 0xB: ea = (uint16_t)(*r + D); extra = 4; break;
    case 0xC: { int8_t off = (int8_t)fetch(c); ea = (uint16_t)(c->pc + off); extra = 1; break; }
    case 0xD: { uint16_t off = fetch16(c); ea = (uint16_t)(c->pc + off); extra = 5; break; }
    case 0xF: ea = fetch16(c); extra = 2; break;        /* [n16]: 5 with the indirection below */
    default: illegal(c); ea = *r; extra = 1; break;     /* undefined 7, A, E */
    }
    if ((pb & 0x9F) == 0x8F || (pb & 0x9D) == 0x90)    /* n16 without [], [,R+], [,-R]: undefined */
        illegal(c);
    if (pb & 0x10) {
        ea = rd16(c, ea);
        extra += 3;
    }
    c->extra = extra;
    return ea;
}

INL uint16_t ea_direct(m6809 *c) { return (uint16_t)(c->dp << 8 | fetch(c)); }

/* ---- stack and registers ---- */

MX_HOT static int push_regs(m6809 *c, uint16_t *sp, uint16_t other, uint8_t pb) {
    int n = 0;
    if (pb & 0x80) { push16(c, sp, c->pc); n += 2; }
    if (pb & 0x40) { push16(c, sp, other); n += 2; }
    if (pb & 0x20) { push16(c, sp, c->y); n += 2; }
    if (pb & 0x10) { push16(c, sp, c->x); n += 2; }
    if (pb & 0x08) { push8(c, sp, c->dp); n++; }
    if (pb & 0x04) { push8(c, sp, c->b); n++; }
    if (pb & 0x02) { push8(c, sp, c->a); n++; }
    if (pb & 0x01) { push8(c, sp, c->cc); n++; }
    return n;
}

/* (an interrupt's, by PSHS's own code: the RAM code has no room for both written out) */
INL void push_entire(m6809 *c) {
    c->cc |= CC_E;
    push_regs(c, &c->s, c->u, 0xFF);
}

MX_HOT static int pull_regs(m6809 *c, uint16_t *sp, uint16_t *other, uint8_t pb) {
    int n = 0;
    if (pb & 0x01) { c->cc = pull8(c, sp); n++; }
    if (pb & 0x02) { c->a = pull8(c, sp); n++; }
    if (pb & 0x04) { c->b = pull8(c, sp); n++; }
    if (pb & 0x08) { c->dp = pull8(c, sp); n++; }
    if (pb & 0x10) { c->x = pull16(c, sp); n += 2; }
    if (pb & 0x20) { c->y = pull16(c, sp); n += 2; }
    if (pb & 0x40) {
        *other = pull16(c, sp);
        if (other == &c->s)
            c->nmi_armed = 1;
        n += 2;
    }
    if (pb & 0x80) { c->pc = pull16(c, sp); n += 2; }
    return n;
}

/* TFR/EXG: an 8-bit register reads as $FF in the high byte; an 8-bit destination takes the low byte. */
MX_HOT static uint16_t reg_get(m6809 *c, int r) {
    switch (r) {
    case 0x0: return D;
    case 0x1: return c->x;
    case 0x2: return c->y;
    case 0x3: return c->u;
    case 0x4: return c->s;
    case 0x5: return c->pc;
    case 0x8: return (uint16_t)(0xFF00 | c->a);
    case 0x9: return (uint16_t)(0xFF00 | c->b);
    case 0xA: return (uint16_t)(0xFF00 | c->cc);
    case 0xB: return (uint16_t)(0xFF00 | c->dp);
    default: illegal(c); return 0xFFFF;
    }
}

MX_HOT static void reg_set(m6809 *c, int r, uint16_t v) {
    switch (r) {
    case 0x0: set_d(c, v); break;
    case 0x1: c->x = v; break;
    case 0x2: c->y = v; break;
    case 0x3: c->u = v; break;
    case 0x4: c->s = v; c->nmi_armed = 1; break;
    case 0x5: c->pc = v; break;
    case 0x8: c->a = (uint8_t)v; break;
    case 0x9: c->b = (uint8_t)v; break;
    case 0xA: c->cc = (uint8_t)v; break;
    case 0xB: c->dp = (uint8_t)v; break;
    default: illegal(c); break;
    }
}

MX_HOT static void transfer(m6809 *c, int exchange) {
    uint8_t pb = fetch(c);
    int src = pb >> 4, dst = pb & 0xF;
    if ((src ^ dst) & 0x8)                      /* mixed sizes: undefined in the datasheet */
        illegal(c);
    uint16_t vs = reg_get(c, src), vd = reg_get(c, dst);
    reg_set(c, dst, vs);
    if (exchange)
        reg_set(c, src, vd);
}

MX_HOT static void swi(m6809 *c, uint16_t vector, uint8_t mask) {
    push_entire(c);
    c->cc |= mask;
    c->pc = rd16(c, vector);
}

/* ---- the cases' addressing modes ---- */

/* an 8-bit operand in its four modes (immediate, direct, indexed, extended): 2, 4, 4+, 5 cycles */
#define OP8(base, STMT)                                                                                            \
    case base: { uint8_t m = fetch(c); STMT; return 2; }                                                          \
    case base + 0x10: { uint8_t m = RD(ea_direct(c)); STMT; return 4; }                                           \
    case base + 0x20: { uint16_t ea = ea_indexed(c); uint8_t m = RD(ea); STMT; return 4 + c->extra; }             \
    case base + 0x30: { uint16_t ea = fetch16(c); uint8_t m = RD(ea); STMT; return 5; }

/* a 16-bit operand in its four modes: T, T+2, T+2+, T+3 cycles */
#define OP16(base, T, STMT)                                                                                        \
    case base: { uint16_t v = fetch16(c); STMT; return T; }                                                       \
    case base + 0x10: { uint16_t v = read16(c, ea_direct(c)); STMT; return (T) + 2; }                             \
    case base + 0x20: { uint16_t ea = ea_indexed(c); uint16_t v = read16(c, ea); STMT; return (T) + 2 + c->extra; }\
    case base + 0x30: { uint16_t ea = fetch16(c); uint16_t v = read16(c, ea); STMT; return (T) + 3; }

/* an address in the three memory modes (direct, indexed, extended): T, T+, T+1 cycles */
#define EA3(dir, idx, ext, T, STMT)                                                                                \
    case dir: { uint16_t ea = ea_direct(c); STMT; return T; }                                                     \
    case idx: { uint16_t ea = ea_indexed(c); STMT; return (T) + c->extra; }                                       \
    case ext: { uint16_t ea = fetch16(c); STMT; return (T) + 1; }

/* the single-operand group on memory ($0x direct, $6x indexed, $7x extended): 6, 6+, 7 cycles; direct inline, the
 * other two through mem_unary */
#define MEM_UNARY(lo)                                                                                              \
    case 0x00 + (lo): {                                                                                            \
        uint16_t ea = ea_direct(c);                                                                                \
        if (UNDEFINED_UNARY(lo))                                                                                   \
            illegal(c);                                                                                            \
        uint8_t r = unary(c, (lo), RD(ea));                                                                        \
        if ((lo) != 0xD)                                                                                           \
            WR(ea, r);                                                                                             \
        return 6;                                                                                                  \
    }                                                                                                              \
    case 0x60 + (lo): mem_unary(c, ea_indexed(c), (lo)); return 6 + c->extra;                                      \
    case 0x70 + (lo): mem_unary(c, fetch16(c), (lo)); return 7;

#define REG_UNARY(lo)                                                                                              \
    case 0x40 + (lo):                                                                                              \
        if (UNDEFINED_UNARY(lo) || (lo) == 0xE)                                                                    \
            illegal(c);                                                                                            \
        c->a = unary(c, (lo), c->a);                                                                               \
        return 2;                                                                                                  \
    case 0x50 + (lo):                                                                                              \
        if (UNDEFINED_UNARY(lo) || (lo) == 0xE)                                                                    \
            illegal(c);                                                                                            \
        c->b = unary(c, (lo), c->b);                                                                               \
        return 2;

#define BRANCH(lo)                                                                                                 \
    case 0x20 + (lo): {                                                                                            \
        int8_t rel = (int8_t)fetch(c);                                                                             \
        if (cond(c, (lo)))                                                                                         \
            c->pc = (uint16_t)(c->pc + rel);                                                                       \
        return 3;                                                                                                  \
    }

/* the 8-bit ALU of $8x-$Bx (A) and $Cx-$Fx (B) at one low nibble */
#define ALU8(lo, STMT_A, STMT_B) OP8(0x80 + (lo), STMT_A) OP8(0xC0 + (lo), STMT_B)

/* ---- the first page ---- */

INL int page0(m6809 *c, uint8_t op) {
    uint16_t off;
    uint8_t pb;
    switch (op) {
    MEM_UNARY(0x0) MEM_UNARY(0x1) MEM_UNARY(0x2) MEM_UNARY(0x3) MEM_UNARY(0x4) MEM_UNARY(0x5) MEM_UNARY(0x6)
    MEM_UNARY(0x7) MEM_UNARY(0x8) MEM_UNARY(0x9) MEM_UNARY(0xA) MEM_UNARY(0xB) MEM_UNARY(0xC) MEM_UNARY(0xD)
    MEM_UNARY(0xF)
    EA3(0x0E, 0x6E, 0x7E, 3, c->pc = ea)                                                    /* JMP */

    REG_UNARY(0x0) REG_UNARY(0x1) REG_UNARY(0x2) REG_UNARY(0x3) REG_UNARY(0x4) REG_UNARY(0x5) REG_UNARY(0x6)
    REG_UNARY(0x7) REG_UNARY(0x8) REG_UNARY(0x9) REG_UNARY(0xA) REG_UNARY(0xB) REG_UNARY(0xC) REG_UNARY(0xD)
    REG_UNARY(0xE) REG_UNARY(0xF)

    BRANCH(0x0) BRANCH(0x1) BRANCH(0x2) BRANCH(0x3) BRANCH(0x4) BRANCH(0x5) BRANCH(0x6) BRANCH(0x7)
    BRANCH(0x8) BRANCH(0x9) BRANCH(0xA) BRANCH(0xB) BRANCH(0xC) BRANCH(0xD) BRANCH(0xE) BRANCH(0xF)

    case 0x12: return 2;
    case 0x13: c->state = M6809_SYNC; return 4;
    case 0x14: case 0x15: illegal(c); c->state = M6809_HALT; return 2;
    case 0x16: off = fetch16(c); c->pc = (uint16_t)(c->pc + off); return 5;
    case 0x17:
        off = fetch16(c);
        push16(c, &c->s, c->pc);
        c->pc = (uint16_t)(c->pc + off);
        return 9;
    case 0x19: {
        unsigned a = c->a, adj = 0;
        if ((c->cc & CC_H) || (a & 0x0F) > 9)
            adj |= 0x06;
        if ((c->cc & CC_C) || a > 0x99)
            adj |= 0x60;
        unsigned r = a + adj;
        c->a = (uint8_t)r;
        put_cc(c, CC_N | CC_Z | CC_V, N8(r) | Z8(r));
        if (r & 0x100)
            c->cc |= CC_C;
        return 2;
    }
    case 0x1A: c->cc |= fetch(c); return 3;
    case 0x1C: c->cc &= fetch(c); return 3;
    case 0x1D:
        c->a = c->b & 0x80 ? 0xFF : 0x00;
        put_cc(c, CC_N | CC_Z, N16(D) | Z16(D));
        return 2;
    case 0x1E: transfer(c, 1); return 8;
    case 0x1F: transfer(c, 0); return 6;
    case 0x30: c->x = ea_indexed(c); put_cc(c, CC_Z, Z16(c->x)); return 4 + c->extra;
    case 0x31: c->y = ea_indexed(c); put_cc(c, CC_Z, Z16(c->y)); return 4 + c->extra;
    case 0x32: c->s = ea_indexed(c); c->nmi_armed = 1; return 4 + c->extra;
    case 0x33: c->u = ea_indexed(c); return 4 + c->extra;
    case 0x34: pb = fetch(c); return 5 + push_regs(c, &c->s, c->u, pb);
    case 0x35: pb = fetch(c); return 5 + pull_regs(c, &c->s, &c->u, pb);
    case 0x36: pb = fetch(c); return 5 + push_regs(c, &c->u, c->s, pb);
    case 0x37: pb = fetch(c); return 5 + pull_regs(c, &c->u, &c->s, pb);
    case 0x38: illegal(c); c->cc &= fetch(c); return 4;
    case 0x39: c->pc = pull16(c, &c->s); return 5;
    case 0x3A: c->x = (uint16_t)(c->x + c->b); return 3;
    case 0x3B:
        c->cc = pull8(c, &c->s);
        if (c->cc & CC_E) {
            c->a = pull8(c, &c->s);
            c->b = pull8(c, &c->s);
            c->dp = pull8(c, &c->s);
            c->x = pull16(c, &c->s);
            c->y = pull16(c, &c->s);
            c->u = pull16(c, &c->s);
            c->pc = pull16(c, &c->s);
            return 15;
        }
        c->pc = pull16(c, &c->s);
        return 6;
    case 0x3C:
        c->cc &= fetch(c);
        push_entire(c);
        c->state = M6809_CWAI;
        return 20;
    case 0x3D: {
        uint16_t r = (uint16_t)(c->a * c->b);
        set_d(c, r);
        put_cc(c, CC_Z | CC_C, Z16(r) | (r >> 7 & 1u));
        return 11;
    }
    case 0x3E: illegal(c); swi(c, 0xFFFE, CC_I | CC_F); return 19;
    case 0x3F: swi(c, 0xFFFA, CC_I | CC_F); return 19;

    ALU8(0x0, c->a = sub8(c, c->a, m, 0), c->b = sub8(c, c->b, m, 0))                       /* SUB */
    ALU8(0x1, sub8(c, c->a, m, 0), sub8(c, c->b, m, 0))                                     /* CMP */
    ALU8(0x2, c->a = sub8(c, c->a, m, c->cc & CC_C), c->b = sub8(c, c->b, m, c->cc & CC_C)) /* SBC */
    ALU8(0x4, logic8(c, c->a &= m), logic8(c, c->b &= m))                                   /* AND */
    ALU8(0x5, logic8(c, c->a & m), logic8(c, c->b & m))                                     /* BIT */
    ALU8(0x6, logic8(c, c->a = m), logic8(c, c->b = m))                                     /* LD */
    ALU8(0x8, logic8(c, c->a ^= m), logic8(c, c->b ^= m))                                   /* EOR */
    ALU8(0x9, c->a = add8(c, c->a, m, c->cc & CC_C), c->b = add8(c, c->b, m, c->cc & CC_C)) /* ADC */
    ALU8(0xA, logic8(c, c->a |= m), logic8(c, c->b |= m))                                   /* OR */
    ALU8(0xB, c->a = add8(c, c->a, m, 0), c->b = add8(c, c->b, m, 0))                       /* ADD */

    OP16(0x83, 4, set_d(c, sub16(c, D, v)))                                                 /* SUBD */
    OP16(0xC3, 4, set_d(c, add16(c, D, v)))                                                 /* ADDD */
    OP16(0x8C, 4, sub16(c, c->x, v))                                                        /* CMPX */
    OP16(0xCC, 3, set_d(c, v); logic16(c, v))                                               /* LDD */
    OP16(0x8E, 3, c->x = v; logic16(c, v))                                                  /* LDX */
    OP16(0xCE, 3, c->u = v; logic16(c, v))                                                  /* LDU */

    EA3(0x97, 0xA7, 0xB7, 4, WR(ea, c->a); logic8(c, c->a))                                 /* STA */
    EA3(0xD7, 0xE7, 0xF7, 4, WR(ea, c->b); logic8(c, c->b))                                 /* STB */
    EA3(0xDD, 0xED, 0xFD, 5, wr16(c, ea, D); logic16(c, D))                                 /* STD */
    EA3(0x9F, 0xAF, 0xBF, 5, wr16(c, ea, c->x); logic16(c, c->x))                           /* STX */
    EA3(0xDF, 0xEF, 0xFF, 5, wr16(c, ea, c->u); logic16(c, c->u))                           /* STU */
    EA3(0x9D, 0xAD, 0xBD, 7, push16(c, &c->s, c->pc); c->pc = ea)                           /* JSR */

    case 0x87: case 0xC7: {                     /* undefined STA/STB #: stores into its own immediate byte */
        uint8_t v = op == 0x87 ? c->a : c->b;
        illegal(c);
        WR(c->pc, v);
        c->pc = (uint16_t)(c->pc + 1);
        logic8(c, v);
        return 2;
    }
    case 0x8F: case 0xCF: {                     /* undefined STX/STU #: stores into its own immediate bytes */
        uint16_t v = op == 0x8F ? c->x : c->u;
        illegal(c);
        wr16(c, c->pc, v);
        c->pc = (uint16_t)(c->pc + 2);
        logic16(c, v);
        return 3;
    }
    case 0x8D: {                                /* BSR */
        int8_t o = (int8_t)fetch(c);
        push16(c, &c->s, c->pc);
        c->pc = (uint16_t)(c->pc + o);
        return 7;
    }
    case 0xCD:                                  /* undefined $CD: halt and catch fire */
        illegal(c);
        c->state = M6809_HALT;
        return 2;
    default:                                    /* $18, $1B (the $10/$11 prefixes never get here) */
        illegal(c);
        return 2;
    }
}

/* ---- the prefixed pages ---- */

MX_HOT static int page2(m6809 *c, uint8_t op) {       /* 0 when the opcode has no page-2 meaning (nothing fetched) */
    if (op >= 0x20 && op <= 0x2F) {
        uint16_t off = fetch16(c);
        if (op == 0x20)
            illegal(c);                         /* undefined: LBRA */
        if (cond(c, op & 0xF)) {
            c->pc = (uint16_t)(c->pc + off);
            return op == 0x20 ? 5 : 6;
        }
        return 5;
    }
    switch (op) {
    case 0x3F: swi(c, 0xFFF4, 0); return 20;
    OP16(0x83, 5, sub16(c, D, v))                                                           /* CMPD */
    OP16(0x8C, 5, sub16(c, c->y, v))                                                        /* CMPY */
    OP16(0x8E, 4, c->y = v; logic16(c, v))                                                  /* LDY */
    OP16(0xCE, 4, c->s = v; c->nmi_armed = 1; logic16(c, v))                                /* LDS */
    EA3(0x9F, 0xAF, 0xBF, 6, wr16(c, ea, c->y); logic16(c, c->y))                           /* STY */
    EA3(0xDF, 0xEF, 0xFF, 6, wr16(c, ea, c->s); logic16(c, c->s))                           /* STS */
    default:
        return 0;
    }
}

MX_HOT static int page3(m6809 *c, uint8_t op) {
    switch (op) {
    case 0x3F: swi(c, 0xFFF2, 0); return 20;
    OP16(0x83, 5, sub16(c, c->u, v))                                                        /* CMPU */
    OP16(0x8C, 5, sub16(c, c->s, v))                                                        /* CMPS */
    default:
        return 0;
    }
}

/* ---- interrupts ---- */

MX_HOT static int interrupt(m6809 *c) {
    if (c->state == M6809_HALT)
        return 1;
    int nmi = c->nmi_pending && c->nmi_armed;
    int firq = c->firq && !(c->cc & CC_F);
    int irq = c->irq && !(c->cc & CC_I);
    if (c->state == M6809_SYNC) {               /* any asserted line ends SYNC; a masked one just resumes */
        if (!(nmi || c->firq || c->irq))
            return 1;
        c->state = M6809_RUN;
    }
    if (!(nmi || firq || irq))
        return c->state == M6809_CWAI ? 1 : 0;
    int waited = c->state == M6809_CWAI;        /* CWAI already stacked the entire state */
    c->state = M6809_RUN;
    uint16_t vector;
    int n;
    if (nmi) {
        c->nmi_pending = 0;
        if (!waited)
            push_entire(c);
        c->cc |= CC_I | CC_F;
        vector = 0xFFFC;
        n = 19;
    } else if (firq) {
        if (!waited) {
            c->cc &= (uint8_t)~CC_E;
            push16(c, &c->s, c->pc);
            push8(c, &c->s, c->cc);
        }
        c->cc |= CC_I | CC_F;
        vector = 0xFFF6;
        n = 10;
    } else {
        if (!waited)
            push_entire(c);
        c->cc |= CC_I;
        vector = 0xFFF8;
        n = 19;
    }
    c->pc = rd16(c, vector);
    return waited ? 7 : n;
}

/* one step, for a run loop in this unit to inline (mx_machine.c) */
INL int m6809_exec(m6809 *c) {
    int n;
    /* nothing to look at unless a line is asserted and unmasked, an NMI waits, or the core is not plainly running */
    if ((((c->irq & ~(c->cc >> 4)) | (c->firq & ~(c->cc >> 6))) & 1) || c->nmi_pending || c->state) {
        n = interrupt(c);
        if (n)
            goto done;
    }
    c->op_pc = c->pc;
    uint8_t op = fetch(c);
    c->op_code = op;
    n = 0;
    while (op == 0x10 || op == 0x11) {
        uint8_t op2 = fetch(c);
        int k;
        c->op_code = (uint16_t)(op << 8 | op2);
        k = op == 0x10 ? page2(c, op2) : page3(c, op2);
        if (k) {
            n += k;
            goto done;
        }
        illegal(c);                             /* no meaning on this page: the prefix is skipped, at a cycle */
        c->op_code = op2;
        n++;
        op = op2;
    }
    n += page0(c, op);
done:
    c->cycles += (uint64_t)n;
    return n;
}

#ifndef M6809_READ                               /* (a bus of its own runs the core through its own loop) */
MX_HOT int m6809_step(m6809 *c) { return m6809_exec(c); }
#endif

MX_HOT void m6809_set_irq(m6809 *c, int level) { c->irq = level != 0; }
MX_HOT void m6809_set_firq(m6809 *c, int level) { c->firq = level != 0; }

MX_HOT void m6809_nmi(m6809 *c) {
    if (c->nmi_armed)
        c->nmi_pending = 1;
}

/* (from the flash: the reset vector read through the callback, not the RAM code's bus) */
void m6809_reset(m6809 *c) {
    c->a = c->b = c->dp = 0;
    c->x = c->y = c->u = c->s = 0;
    c->cc = CC_I | CC_F;
    c->state = M6809_RUN;
    c->nmi_armed = 0;
    c->nmi_pending = 0;
    c->pc = (uint16_t)(c->read(c->ctx, 0xFFFE) << 8 | c->read(c->ctx, 0xFFFF));
}
