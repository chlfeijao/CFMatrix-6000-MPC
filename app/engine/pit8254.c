/* Copyright (c) 2026 Conte Audio Lab */
/* The 82C54 of pit8254.h. */
#include "pit8254.h"

#include "mx_libc.h"
#include "mx_ram.h"

/* (the bus calls these at every access to a timer: inlined there, so an access costs one call, not five; the FM-1
 * stores and reloads the registers of every call in its slow RAM) */
#define PIT_INL static inline __attribute__((always_inline))

void pit_init(pit8254 *p) {
    memset(p, 0, sizeof *p);
    for (int n = 0; n < 3; n++) {
        p->c[n].out = 1;
        p->c[n].rw = 3;
    }
}

PIT_INL uint32_t count_of(uint16_t cr) {
    return cr ? cr : 65536u;
}

/* the count register into the counting element, at a load or at a period's (mode 3: half-period's) end */
PIT_INL void load(pit_counter *c) {
    uint32_t n = count_of(c->cr);
    if (c->mode == 3) {
        if (n & 1)
            n = c->out ? n + 1 : n - 1;  /* an odd count: the high half one clock longer than the low */
        if (n == 0)
            n = 2;                       /* a count of 1, illegal in mode 3: one clock a half */
    }
    c->ce = n;
    c->null_count = 0;
}

PIT_INL void advance(pit_counter *c, uint32_t n) {
    while (n) {
        if (c->load_pending) {           /* the load takes this clock; counting starts on the next */
            c->load_pending = 0;
            load(c);
            c->counting = 1;
            n--;
            continue;
        }
        if (!c->counting)
            return;
        switch (c->mode) {
        case 0:
        case 4: {
            if (c->tc_done) {            /* past the terminal count: the element wraps on, OUT stays high */
                c->out = 1;              /* (mode 4's low clock over) */
                c->ce = (uint32_t)((c->ce - n) & 0xFFFF);
                return;
            }
            uint32_t to_zero = c->ce & 0xFFFF ? c->ce & 0xFFFF : 65536u;
            if (n < to_zero) {
                c->ce -= (uint32_t)n;
                return;
            }
            n -= to_zero;
            c->ce = 0;
            c->tc_done = 1;
            c->out = c->mode == 0;       /* mode 4: low for the one clock of the terminal count */
            break;
        }
        case 2:
            if (c->ce > 1) {
                uint32_t to_one = c->ce - 1;
                if (n < to_one) {
                    c->ce -= (uint32_t)n;
                    return;
                }
                n -= to_one;
                c->ce = 1;
                c->out = 0;              /* low for the clock the element holds 1 */
                break;
            }
            load(c);                     /* the next clock reloads, OUT high again */
            c->out = 1;
            n--;
            n %= count_of(c->cr);        /* whole periods leave the counter as it is */
            break;
        case 3: {
            uint32_t to_end = c->ce / 2;
            if (n < to_end) {
                c->ce -= (uint32_t)(2 * n);
                return;
            }
            n -= to_end;
            c->out ^= 1;
            load(c);
            n %= count_of(c->cr);        /* a whole period, both halves, leaves it as it is */
            break;
        }
        default:
            return;                      /* modes 1 and 5 wait for a GATE edge that never comes */
        }
    }
}

PIT_INL void pit_advance(pit8254 *p, int n, uint32_t clocks) {
    advance(&p->c[n], clocks);
}

/* the clocks counter n can be advanced by with OUT as it is: advance's early returns, read back */
MX_HOT uint32_t pit_quiet(const pit8254 *p, int n) {
    const pit_counter *c = &p->c[n];
    if (c->load_pending)
        return 0;
    if (!c->counting)
        return 0xFFFFFFFFu;
    switch (c->mode) {
    case 0:
    case 4:
        if (c->tc_done)
            return c->mode == 4 && !c->out ? 0 : 0xFFFFFFFFu;
        return (c->ce & 0xFFFF ? c->ce & 0xFFFF : 65536u) - 1u;
    case 2:
        return c->ce > 1 ? c->ce - 2u : 0;
    case 3:
        return c->ce / 2 ? c->ce / 2 - 1u : 0;
    default:
        return 0xFFFFFFFFu;              /* modes 1 and 5: no GATE edge comes */
    }
}

MX_HOT static void latch_count(pit_counter *c) {
    if (!c->ol_latched) {
        c->ol = (uint16_t)c->ce;
        c->ol_latched = 1;
    }
}

MX_HOT static void latch_status(pit_counter *c) {
    if (!c->status_latched) {
        c->status = (uint8_t)(c->out << 7 | c->null_count << 6 | c->ctrl);
        c->status_latched = 1;
    }
}

MX_HOT static void control(pit8254 *p, uint8_t v) {
    int sc = v >> 6;
    if (sc == 3) {                       /* read-back: bit 5 low latches the counts, bit 4 low the statuses */
        for (int n = 0; n < 3; n++) {
            if (!(v & (2 << n)))
                continue;
            if (!(v & 0x20))
                latch_count(&p->c[n]);
            if (!(v & 0x10))
                latch_status(&p->c[n]);
        }
        return;
    }
    pit_counter *c = &p->c[sc];
    int rw = (v >> 4) & 3;
    if (rw == 0) {
        latch_count(c);
        return;
    }
    c->ctrl = v & 0x3F;
    c->rw = (uint8_t)rw;
    c->mode = (v >> 1) & 7;
    if (c->mode > 5)
        c->mode -= 4;                    /* 6 and 7 are modes 2 and 3 */
    if (v & 1)
        p->bcd_seen = 1;
    c->write_msb = c->read_msb = 0;
    c->ol_latched = c->status_latched = 0;
    c->counting = c->load_pending = c->tc_done = 0;
    c->null_count = 1;
    c->out = c->mode == 0 ? 0 : 1;
}

MX_HOT void pit_write(pit8254 *p, int reg, uint8_t v) {
    if (reg == 3) {
        control(p, v);
        return;
    }
    pit_counter *c = &p->c[reg];
    if (c->rw == 1) {
        c->cr = v;
    } else if (c->rw == 2) {
        c->cr = (uint16_t)(v << 8);
    } else if (!c->write_msb) {
        c->cr = (uint16_t)((c->cr & 0xFF00) | v);
        c->write_msb = 1;
        if (c->mode == 0) {              /* mode 0: the first byte stops the counting */
            c->counting = 0;
            c->out = 0;
        }
        return;
    } else {
        c->cr = (uint16_t)((c->cr & 0x00FF) | v << 8);
        c->write_msb = 0;
    }
    p->writes[reg]++;
    c->null_count = 1;
    switch (c->mode) {
    case 0:
        c->out = 0;
        c->tc_done = 0;
        c->load_pending = 1;
        break;
    case 4:
        c->tc_done = 0;
        c->load_pending = 1;
        break;
    case 2:
    case 3:
        if (!c->counting)
            c->load_pending = 1;         /* otherwise loaded at the end of the (half-)period */
        break;
    default:
        break;                           /* modes 1 and 5: loaded by a GATE trigger */
    }
}

PIT_INL uint8_t pit_read(pit8254 *p, int reg) {
    if (reg == 3)
        return 0xFF;
    pit_counter *c = &p->c[reg];
    if (c->status_latched) {
        c->status_latched = 0;
        return c->status;
    }
    uint16_t v = c->ol_latched ? c->ol : (uint16_t)c->ce;
    uint8_t b;
    if (c->rw == 1) {
        b = (uint8_t)v;
        c->ol_latched = 0;
    } else if (c->rw == 2) {
        b = (uint8_t)(v >> 8);
        c->ol_latched = 0;
    } else if (!c->read_msb) {
        b = (uint8_t)v;
        c->read_msb = 1;
    } else {
        b = (uint8_t)(v >> 8);
        c->read_msb = 0;
        c->ol_latched = 0;
    }
    return b;
}
