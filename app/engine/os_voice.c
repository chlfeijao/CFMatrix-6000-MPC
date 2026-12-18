/* Copyright (c) 2026 Conte Audio Lab */
/* The voices' part of our own operating system (engine/os_voice.h). */
#include "os_voice.h"

#include "mx_libc.h"
#include "mx_ram.h"
#include "os_ram.h"

#define FAST 0x80u
#define WIDE_TOP 0x7FFFu
#define HIGH_RANGE 0x3C80u               /* a pitch from here on uses the converters' high range */
#define SHAPE_LOW 0x1E00u                /* the waveshape between a saw and a triangle */
#define SHAPE_TOP 0x3Fu
#define SHAPE_CV_TOP 0x1FFFu
#define ENV_TOP 0xFC00u
#define GLIDE_PAST 641u                  /* the portamento's step when its modulations take it past the slowest */
#define VOICE_KEYS 3                     /* the voice's number in its block's page: 0, 3, 6 ... */

enum { SRC_ENV3 = 3, SRC_PORTAMENTO = 10, SRC_TRACKING = 11, N_SOURCES = 20 };
enum { DEST_DCO1 = 1, DEST_PW1, DEST_WS1, DEST_DCO2, DEST_PW2, DEST_WS2, DEST_MIX, DEST_FM, DEST_VCF, DEST_RES,
       DEST_VCA1, DEST_VCA2, DEST_ENV = 13, DEST_LFO = 28, DEST_GLIDE = 32 };
enum { AMT_PITCH, AMT_SHAPE, AMT_OTHER, AMT_LEVEL };
enum { TRIG_SINGLE, TRIG_MULTI, TRIG_LFO, TRIG_LFO_GATED, TRIG_EXT, TRIG_EXT_GATED };
enum { ENV_DELAY, ENV_ATTACK, ENV_DECAY, ENV_RELEASE };
enum { RAMP_SINGLE, RAMP_MULTI, RAMP_EXT, RAMP_EXT_GATED };
#define STAGE_ATTACK 0x80u
#define STAGE_SUSTAIN 0x40u
#define ENV_DADR 0x40u
#define ENV_RESET 0x01u

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static void wr16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

/* ------------------------------------------------------------------ the compiler --- */
/* each source's word (its value, then its fast flag): the address, and whether it is in the voice's block */
static const struct { uint16_t at; uint8_t per_voice, is_signed; } SOURCE[N_SOURCES] = {
    {VB_ENV1, 1, 0}, {VB_ENV2, 1, 0}, {VB_ENV3, 1, 0}, {VB_LFO1, 1, 1}, {VB_LFO2, 1, 1}, {OS_VIB_AREA, 0, 1},
    {VB_RAMP1, 1, 0}, {VB_RAMP2, 1, 0}, {VB_KEY_SRC, 1, 0}, {VB_GLIDE_SRC, 1, 0}, {VB_TRACK, 1, 0},
    {VB_GATE_SRC, 1, 0}, {VB_VEL_NOW, 1, 0}, {VB_REL_VEL, 1, 0}, {VB_PRESSURE, 1, 0}, {VB_PEDAL1, 1, 0},
    {OS_PEDAL2, 0, 0}, {VB_BEND, 1, 1}, {OS_LEVER2, 0, 0}, {OS_LEVER3, 0, 0}
};

/* the modulations with a place of their own on the panel: the amount's patch byte, the source, the destination */
static const uint8_t FIXED[18][3] = {
    {86, 4, DEST_DCO1}, {87, 5, DEST_PW1}, {88, 4, DEST_DCO2}, {89, 5, DEST_PW2}, {90, 1, DEST_VCF}, {91, 15, DEST_VCF},
    {92, 13, DEST_VCA1}, {93, 2, DEST_VCA2}, {94, 13, 17}, {95, 13, 22}, {96, 13, 27}, {97, 7, 29}, {98, 8, 31},
    {99, 13, DEST_GLIDE}, {100, 3, DEST_FM}, {101, 15, DEST_FM}, {102, 15, 28}, {103, 9, 30}
};

typedef struct { uint8_t source, amount, dest; } os_route_t;

static uint8_t full(uint8_t six_bits) { return six_bits == 63 ? 255 : (uint8_t)(six_bits << 2); }

static int source_signed(const uint8_t *p, uint8_t source)
{
    if (source == SRC_TRACKING) {        /* it takes its input's sign; with no input, what it last gave is signed */
        uint8_t in = p[76];
        return in == 0 || (in <= N_SOURCES && in != SRC_TRACKING && SOURCE[in - 1].is_signed);
    }
    return SOURCE[source - 1].is_signed;
}

static int route_to(const os_route_t *r, uint8_t dest)
{
    return r->dest == dest && r->source >= 1 && r->source <= N_SOURCES && (r->amount & 0x3F || 0);
}

static uint8_t magnitude(uint8_t amount) { return (uint8_t)((amount & 0x80 ? -amount : amount) & 0x3F); }

static os_tap_t *add_tap(os_program_t *prog, os_taps_t *list, const uint8_t *p, const os_route_t *r)
{
    os_tap_t *t = &prog->tap[prog->n_taps++];
    list->n++;
    t->at = SOURCE[r->source - 1].at;
    t->per_voice = SOURCE[r->source - 1].per_voice;
    t->is_signed = (uint8_t)source_signed(p, r->source);
    t->negative = r->amount >> 7;
    t->wide = 0;
    t->shift = 8;
    return t;
}

/* the modulations of a modulator: their amounts through the curve, or raw for the LFOs' speeds; turned over for the
 * envelopes' rates, whose times they lengthen */
static os_taps_t modulator_taps(os_program_t *prog, const os_tables_t *tab, const uint8_t *p, const os_route_t *r, uint8_t dest,
                                int raw, int turned)
{
    os_taps_t list = {prog->n_taps, 0};
    int i;
    for (i = 0; i < OS_MAX_TAPS; i++) {
        os_tap_t *t;
        if (!route_to(&r[i], dest))
            continue;
        t = add_tap(prog, &list, p, &r[i]);
        t->amount = raw ? magnitude(r[i].amount) : tab->curve[magnitude(r[i].amount)];
        t->negative ^= (uint8_t)turned;
        prog->tap_cost[3]++;
    }
    return list;
}

/* the modulations of a control voltage: three curves, each in three ranges of fineness; wide ones take an envelope's
 * whole 16 bits */
static os_taps_t cv_taps(os_program_t *prog, const os_tables_t *tab, const uint8_t *p, const os_route_t *r, uint8_t dest, int curve,
                         int wide)
{
    static const uint8_t FINE[3] = {42, 24, 16}, MIDDLE[3] = {63, 57, 49};
    os_taps_t list = {prog->n_taps, 0};
    int i;
    for (i = 0; i < OS_MAX_TAPS; i++) {
        uint8_t a = magnitude(r[i].amount);
        os_tap_t *t;
        if (!route_to(&r[i], dest))
            continue;
        t = add_tap(prog, &list, p, &r[i]);
        if (curve == AMT_LEVEL) {
            t->amount = (uint8_t)(full(a) * 252 >> 8);
            t->shift = 1;
        } else {
            t->amount = tab->amount[curve][a];
            t->shift = a <= FINE[curve] ? 8 : a <= MIDDLE[curve] ? 3 : 1;
        }
        if (wide && r[i].source <= SRC_ENV3)
            t->wide = 1;
        prog->tap_cost[t->wide ? 0 : 1]++;
        prog->tap_cost[2] += t->shift != 8;
    }
    return list;
}

/* a modulator runs only when something uses it: the bits of patch bytes 0 to 4, as 1.11 leaves them over the name */
static void mark(uint8_t *use, uint8_t source)
{
    static const uint8_t WHERE[12] = {0, 0x01, 0x02, 0x04, 0x11, 0x12, 0, 0x21, 0x22, 0, 0x41, 0x31};
    if (source < 12 && WHERE[source])
        use[WHERE[source] >> 4] |= WHERE[source] & 15;
}

static void find_used(const uint8_t *p, const os_route_t *r, uint8_t use[5])
{
    int i, pass, n;
    memset(use, 0, 5);
    for (i = 0; i < OS_MAX_TAPS; i++)
        if (r[i].dest && r[i].amount)
            mark(use, r[i].source);
    if ((p[21] | p[23] | p[29]) & 1)
        use[4] = 1;
    for (pass = 0; pass < 3; pass++) {   /* (a modulator's own inputs, through the chain of them) */
        if (use[3])
            mark(use, p[76]);
        for (n = 0; n < 3; n++)
            if ((use[0] >> n & 1) && p[56 + 9 * n])
                use[1] |= 1;
        for (n = 0; n < 2; n++)
            if ((use[1] >> n & 1) && (p[38 + 7 * n] & 7) >= 6)
                mark(use, p[40 + 7 * n]);
    }
}

static uint16_t retrigger_phase(uint8_t point)
{
    uint8_t b = (uint8_t)((point & 0x3E) ^ 0x20), hi = (uint8_t)(b << 3);
    return (uint16_t)(hi << 8 | (hi & 0x80 ? 0xFE : 0) | (b >> 5 & 1));
}

static void compile_lfo(os_program_t *prog, const os_tables_t *tab, const uint8_t *p, const os_route_t *r, int n)
{
    const uint8_t *q = p + 35 + 7 * n;   /* speed, trigger, lag, wave, retrigger point, sampled source, amplitude */
    os_lfo_t *l = &prog->lfo[n];
    uint8_t wave = q[3], source = q[5] >= 1 && q[5] <= N_SOURCES ? q[5] : 10;
    l->speed = q[0] & 63;
    l->speed_mod = modulator_taps(prog, tab, p, r, (uint8_t)(DEST_LFO + 2 * n), 1, 0);
    if ((wave & 7) > 5)
        wave = source_signed(p, source) ? 7 : 6;
    l->index = (uint8_t)(((q[1] << 1 | q[2]) << 3 | wave) & 0x3F);
    l->retrigger = retrigger_phase(q[4]);
    l->sample_at = SOURCE[source - 1].at;
    l->sample_per_voice = SOURCE[source - 1].per_voice;
    l->amplitude = full(q[6]);
    l->amp_mod = modulator_taps(prog, tab, p, r, (uint8_t)(DEST_LFO + 1 + 2 * n), 0, 0);
}

static void compile_env(os_program_t *prog, const os_tables_t *tab, const uint8_t *p, const os_route_t *r, int n)
{
    const uint8_t *q = p + 49 + 9 * n;   /* trigger, delay, attack, decay, sustain, release, amplitude, LFO trigger, mode */
    os_env_t *e = &prog->env[n];
    uint8_t dest = (uint8_t)(DEST_ENV + 5 * n);
    int i;
    e->flags = (uint8_t)((q[8] & 3) << 6 | (q[0] & ENV_RESET));
    e->sustain = (uint8_t)(q[4] << 2);
    e->time[ENV_DELAY] = tab->curve[q[1] & 63];
    e->time[ENV_ATTACK] = tab->rate[q[2] & 63];
    e->time[ENV_DECAY] = tab->rate[q[3] & 63];
    e->time[ENV_RELEASE] = tab->rate[q[5] & 63];
    for (i = 0; i < 4; i++)
        e->time_mod[i] = modulator_taps(prog, tab, p, r, (uint8_t)(dest + i), 0, i != ENV_DELAY);
    e->amplitude = full(q[6]);
    e->amp_mod = modulator_taps(prog, tab, p, r, (uint8_t)(dest + 4), 0, 0);
    if (q[0] & 4)
        e->trigger = q[7] & 1 ? TRIG_EXT_GATED : TRIG_EXT;
    else if (q[7])
        e->trigger = q[7] & 1 ? TRIG_LFO_GATED : TRIG_LFO;
    else
        e->trigger = q[0] & 2 ? TRIG_MULTI : TRIG_SINGLE;
}

static void compile_vibrato(os_program_t *prog, const os_tables_t *tab, const uint8_t *q)
{
    os_lfo_t *l = &prog->vibrato;        /* speed, its source and amount, wave, amplitude, its source and amount */
    int i;
    l->speed = q[0] & 63;
    l->index = (q[3] & 7) > 5 ? 4 : q[3] & 7;    /* (nothing to sample: the random wave) */
    l->amplitude = full(q[4]);
    for (i = 0; i < 2; i++) {
        os_taps_t list = {prog->n_taps, 0};
        uint8_t source = q[i ? 5 : 1], amount = q[i ? 6 : 2], size = (uint8_t)(amount & 0x80 ? -amount : amount);
        if (source && amount) {
            os_tap_t *t = &prog->tap[prog->n_taps++];
            memset(t, 0, sizeof *t);
            t->at = source == 1 ? OS_LEVER2 : VB_PEDAL1;     /* (pedal 1 as the first voice has it) */
            t->negative = amount >> 7;
            t->amount = i ? tab->curve[size & 63] : size;
            t->shift = 8;
            list.n = 1;
        }
        if (i)
            l->amp_mod = list;
        else
            l->speed_mod = list;
    }
}

static void compile_global(mx_machine_t *m, const uint8_t *p)
{
    /* the wave selects by DCO 1's wave on and DCO 2's on or its noise, then the sync of DCO 2 */
    static const uint8_t SELECT[4] = {0x20, 0x30, 0x10, 0x00};
    uint8_t v = SELECT[(p[13] >> 1 & 1) | ((p[18] & 2) | (p[18] >> 1 & 2))];
    v |= (uint8_t)(~(p[25] << 2) & 0x0C);
    v |= m->ram[OS_VCTL] & 3;
    m->ram[OS_VCTL] = v;
    m->vctl = v & 0x3F;
    m->lat259[0] = (uint8_t)((m->lat259[0] & ~0x40) | (p[18] >> 2 & 1) << 6);
}

static uint8_t tracked(uint8_t flags) { return flags & 1 ? 2 : flags & 2 ? 1 : 0; }

void os_compile(mx_machine_t *m, const os_tables_t *tab, os_program_t *prog)
{
    uint8_t *p = m->ram + OS_EDIT;
    const uint8_t *master = m->ram + OS_MASTER;
    const int8_t tune = (int8_t)m->ram[OS_TUNE];
    os_route_t r[OS_MAX_TAPS];
    int i, vcf;
    memset(prog, 0, sizeof *prog);
    for (i = 0; i < 10; i++) {
        r[i].source = p[104 + 3 * i];
        r[i].amount = p[105 + 3 * i];
        r[i].dest = p[106 + 3 * i];
    }
    for (i = 0; i < 18; i++) {
        r[10 + i].source = FIXED[i][1];
        r[10 + i].amount = p[FIXED[i][0]];
        r[10 + i].dest = FIXED[i][2];
    }
    find_used(p, r, p);
    prog->unison = m->ram[OS_UNISON];
    for (i = 0; i < 2; i++)
        if ((prog->lfo[i].on = p[1] >> i & 1) != 0)
            compile_lfo(prog, tab, p, r, i);
    for (i = 0; i < 2; i++) {
        uint8_t rate = p[82 + 2 * i], trig = p[83 + 2 * i], s = (uint8_t)(tab->rate[rate & 63] - 2);
        prog->ramp[i].on = p[2] >> i & 1;
        prog->ramp[i].trigger = trig & 2 ? (trig & 1 ? RAMP_EXT_GATED : RAMP_EXT) : trig & 1 ? RAMP_MULTI : RAMP_SINGLE;
        prog->ramp[i].step = rate ? (uint16_t)(s * s) : 0xFFFFu;
    }
    for (i = 0; i < 3; i++)
        if ((prog->env[i].on = p[0] >> i & 1) != 0)
            compile_env(prog, tab, p, r, i);
    if ((p[3] & 1) && p[76] >= 1 && p[76] <= N_SOURCES) {
        prog->track.on = 1;
        prog->track.is_signed = (uint8_t)source_signed(p, p[76]);
        prog->track.at = SOURCE[p[76] - 1].at;
        prog->track.per_voice = SOURCE[p[76] - 1].per_voice;
        for (i = 0; i < 5; i++)
            prog->track.point[i] = full(p[77 + i]);
    }
    if (p[4]) {
        prog->glide.on = 1;
        prog->glide.rate = p[32] & 63;
        prog->glide.base = full((uint8_t)(p[32] << 1));
        prog->glide.mod = modulator_taps(prog, tab, p, r, DEST_GLIDE, 0, 0);
        prog->glide.mode = p[33] & 3;
        prog->glide.legato = p[34];
    }
    /* DCO 1 always follows something; DCO 2 and the VCF may stay */
    prog->click[0] = p[22] & 1;
    prog->click[1] = p[24] & 1;
    prog->dco[0].source = p[21] & 1 ? 2 : 1;
    prog->dco[0].base = (uint16_t)((uint8_t)(p[9] + p[5]) << 8);
    prog->dco[0].offset = (uint16_t)(tune * 4);
    prog->dco[0].levers = p[12] & 3;
    prog->dco[0].mod = cv_taps(prog, tab, p, r, DEST_DCO1, AMT_PITCH, 1);
    prog->shape[0].base = (uint16_t)((p[10] << 7) + 0x1F00);
    if (p[13] & 2)
        prog->shape[0].mod = cv_taps(prog, tab, p, r, DEST_WS1, AMT_SHAPE, 0);
    prog->width[0].off = !(p[13] & 1);
    prog->width[0].base = (uint16_t)((2 * p[11] + 2 > 127 ? 127 : 2 * p[11] + 2) << 8);
    if (!prog->width[0].off)
        prog->width[0].mod = cv_taps(prog, tab, p, r, DEST_PW1, AMT_OTHER, 0);
    {
        int8_t d = (int8_t)p[19];
        uint8_t size = (uint8_t)((d < 0 ? -d : d) & 31);
        int fine = d < 0 ? -(int)tab->detune[size] : tab->detune[size];
        prog->detune2 = (int8_t)((fine >= 0 ? fine >> 2 : -((3 - fine) >> 2)) + tune);
    }
    prog->dco[1].source = tracked(p[23]);
    prog->dco[1].base = (uint16_t)((uint8_t)(p[14] + p[5]) << 8);
    prog->dco[1].offset = (uint16_t)(prog->detune2 * 4);
    prog->dco[1].levers = p[17] & 3;
    prog->dco[1].mod = cv_taps(prog, tab, p, r, DEST_DCO2, AMT_PITCH, 1);
    prog->shape[1].base = (uint16_t)((p[15] << 7) + 0x1F00);
    if (p[18] & 2)
        prog->shape[1].mod = cv_taps(prog, tab, p, r, DEST_WS2, AMT_SHAPE, 0);
    prog->width[1].off = !(p[18] & 1) || (p[18] & 4);
    prog->width[1].base = (uint16_t)((2 * p[16] + 2 > 127 ? 127 : 2 * p[16] + 2) << 8);
    if (!prog->width[1].off)
        prog->width[1].mod = cv_taps(prog, tab, p, r, DEST_PW2, AMT_OTHER, 0);
    prog->vcf.source = tracked(p[29]);
    vcf = (int8_t)p[5] + ((int8_t)(2 * tune) < 0 ? -1 : 0);
    vcf += p[26];
    prog->vcf.base = vcf > 127 ? 0x7FFF : (uint16_t)((uint8_t)vcf << 8 | (uint8_t)(2 * tune));
    prog->vcf.levers = p[28] & 3;
    prog->vcf.mod = cv_taps(prog, tab, p, r, DEST_VCF, AMT_OTHER, 1);
    prog->fm.base = (uint16_t)((uint8_t)(p[30] << 1) << 8);
    prog->fm.mod = cv_taps(prog, tab, p, r, DEST_FM, AMT_OTHER, 0);
    prog->resonance.base = p[27];
    prog->resonance.mod = cv_taps(prog, tab, p, r, DEST_RES, AMT_OTHER, 0);
    prog->mix.base = (uint16_t)((uint8_t)((p[20] << 1) + 1) << 8);
    prog->mix.mod = cv_taps(prog, tab, p, r, DEST_MIX, AMT_OTHER, 0);
    prog->vca1.base = (uint16_t)((full(p[31]) * 252 >> 9) << 8);
    prog->vca1.mod = cv_taps(prog, tab, p, r, DEST_VCA1, AMT_LEVEL, 0);
    prog->vca2.mod = cv_taps(prog, tab, p, r, DEST_VCA2, AMT_OTHER, 1);
    compile_vibrato(prog, tab, master + 1);
    compile_global(m, p);
}

/* ------------------------------------------------------------------ the modulators --- */
static const uint8_t *tap_source(const uint8_t *ram, const uint8_t *vb, const os_tap_t *t)
{
    return (t->per_voice ? vb : ram) + t->at;
}

/* a modulator's sum: 16 bits, not limited here */
static uint16_t sum_taps(const uint8_t *ram, uint8_t *vb, const os_program_t *prog, os_taps_t list, uint16_t d)
{
    const os_tap_t *t = prog->tap + list.first, *end = t + list.n;
    for (; t < end; t++) {
        const uint8_t *s = tap_source(ram, vb, t);
        int down = t->negative;
        uint8_t v = s[0];
        vb[VB_FAST] |= s[1];
        if (t->is_signed && v & 0x80) {
            v = (uint8_t)-v;
            down = !down;
        }
        d = (uint16_t)(down ? d - (v * t->amount >> 8) : d + (v * t->amount >> 8));
    }
    return d;
}

static uint8_t to_byte(uint16_t d) { return d & 0x8000 ? 0 : d >> 8 ? 255 : (uint8_t)d; }

/* a 16-bit shift register with two taps, for the random wave and the noise */
static uint16_t next_random(uint16_t r)
{
    uint8_t lo = (uint8_t)r;
    /* three rotations from a clear carry, the register's low byte over them, one more: its carry comes in on top */
    uint8_t turned = (uint8_t)(lo >> 3 | (lo & 1) << 6 | (lo & 2) << 6);
    return (uint16_t)(((turned ^ lo) & 1) << 15 | r >> 1);
}

static void run_lfo(const uint8_t *ram, uint8_t *vb, uint8_t *a, const os_tables_t *tab, const os_program_t *prog, const os_lfo_t *l)
{
    const int wave = l->index & 7, lag = l->index >> 3 & 1, trig = l->index >> 4;
    uint32_t step = tab->lfo_step[l->speed], phase;
    uint8_t w, amp, flag;
    uint16_t d;
    int restarted = 0;
    if (l->speed_mod.n) {
        d = sum_taps(ram, vb, prog, l->speed_mod, l->speed);
        step = d == 0 || d & 0x8000 ? 0x002Cu : d > 63 ? 0x8002u : tab->lfo_step[d];
    }
    vb[VB_FAST] = 0;
    phase = rd16(a + 2) + step;
    a[4] = 0;
    if (phase > 0xFFFFu) {                   /* the other half of the wave: its number in bit 0 */
        vb[VB_FAST] = FAST;
        phase = (phase + 1u) & 1u;
        a[4] = (uint8_t)phase;
    }
    flag = trig == 1 ? vb[VB_NEW_NOW] : trig == 2 ? vb[VB_SERVICE] : trig == 3 ? ram[OS_EXT_TRIG] : 0;
    if (wave == 5) {
        if (!lag)
            vb[VB_FAST] = FAST;
    } else {
        if (flag & 0x80) {
            phase = l->retrigger;
            restarted = 1;
        }
        if (wave == 0)
            vb[VB_FAST] = restarted ? FAST : 0;
        else if (lag)
            vb[VB_FAST] = 0;
        else if (restarted)
            vb[VB_FAST] = FAST;
    }
    wr16(a + 2, phase);
    switch (wave) {
    case 0:
        w = (uint8_t)((phase & 1 ? ~(phase >> 8) : phase >> 8) ^ 0x80);
        break;
    case 1:
    case 2:
        w = (uint8_t)(phase >> 9);
        if (phase & 1) {
            vb[VB_FAST] = 0;
            w |= 0x80;
        }
        w = (uint8_t)(wave == 2 ? w ^ 0x7F : w ^ 0x80);
        break;
    case 3:
        w = phase & 1 ? 0 : 127;
        break;
    case 4:
        if (phase != 1u)
            vb[VB_FAST] = 0;
        else
            wr16(a + 7, next_random(rd16(a + 7)));
        w = a[7] ^ 0x80;
        break;
    case 5:
        wr16(a + 7, next_random(rd16(a + 7)));
        w = a[7] ^ 0x80;
        break;
    default:
        if (phase == 1u)
            a[5] = (l->sample_per_voice ? vb : ram)[l->sample_at];
        w = wave == 6 ? a[5] ^ 0x80 : a[5];
        break;
    }
    amp = l->amplitude;
    if (l->amp_mod.n)
        amp = to_byte(sum_taps(ram, vb, prog, l->amp_mod, amp));
    a[0] = w & 0x80 ? (uint8_t)-((uint8_t)-w * amp >> 8) : (uint8_t)(w * amp >> 8);
    a[1] = amp >= 16 ? vb[VB_FAST] : 0;
}

static void run_ramp(const uint8_t *ram, uint8_t *vb, uint8_t *a, const os_ramp_t *r)
{
    uint8_t t = r->trigger == RAMP_SINGLE ? vb[VB_NEW_NOW] : r->trigger == RAMP_MULTI ? vb[VB_SERVICE]
        : r->trigger == RAMP_EXT ? ram[OS_EXT_TRIG] : ram[OS_EXT_TRIG] & vb[VB_GATE_NOW];
    uint32_t level = t & 0x80 ? 0 : rd16(a + 2);
    vb[VB_FAST] = t & 0x80 ? t : 0;
    level += r->step;
    if (level > 0xFFFFu)
        level = 0xFFFFu;
    wr16(a + 2, level);
    a[0] = (uint8_t)(level >> 8);
    a[1] = vb[VB_FAST];
}

/* a rate of 255 moves past the smoothing */
static void rate_flag(uint8_t *vb, uint8_t rate) { vb[VB_FAST] = (vb[VB_FAST] | (rate == 255 ? FAST : 0)) & FAST; }

/* one of the envelope's rates, 1 to 255; 256 when its modulations take it past the end: the stage is over at once */
static uint32_t env_rate(const uint8_t *ram, uint8_t *vb, const os_program_t *prog, const os_env_t *e, int which)
{
    uint16_t d;
    if (!e->time_mod[which].n)
        return which != ENV_ATTACK && e->time[which] == 255 ? 254u : e->time[which];
    d = sum_taps(ram, vb, prog, e->time_mod[which], e->time[which]);
    return d == 0 || d & 0x8000 ? 1u : d > 255 ? 256u : d;
}

static uint32_t env_fall(uint8_t above, uint32_t rate)
{
    uint32_t step = (above * rate >> 8) * rate;
    return step ? step : (rate >> 2) + 1u;
}

/* what the trigger asks for: start it over, go on, or let it fall */
enum { ENV_START, ENV_GO_ON, ENV_FALL, ENV_STAGES };
static int env_triggered(const uint8_t *ram, const uint8_t *vb, const uint8_t *a, const os_env_t *e)
{
    const uint8_t held = (vb[VB_GATE_NOW] | a[7]) & 0x80;
    const uint8_t half = vb[VB_LFO1 + 3] & 1, turned = vb[VB_LFO1 + 4] & 1;
    switch (e->trigger) {
    case TRIG_SINGLE:
        return !held ? ENV_FALL : vb[VB_NEW_NOW] & 0x80 ? ENV_START : ENV_GO_ON;
    case TRIG_MULTI:
        return vb[VB_SERVICE] & 0x80 ? ENV_START : held ? ENV_GO_ON : ENV_FALL;
    case TRIG_LFO:
    case TRIG_LFO_GATED:
        if (!(half && (e->trigger == TRIG_LFO || vb[VB_GATE_NOW] & 0x80)) && !(a[7] & 0x80))
            return ENV_FALL;
        return turned ? ENV_START : ENV_GO_ON;
    case TRIG_EXT:
        return !((ram[OS_EXT_GATE] | a[7]) & 0x80) ? ENV_FALL : ram[OS_EXT_TRIG] & 0x80 ? ENV_START : ENV_GO_ON;
    default:
        return vb[VB_SERVICE] & 0x80 ? ENV_START : held || (ram[OS_PEDAL2] && a[6] & 0x80) ? ENV_GO_ON : ENV_FALL;
    }
}

static void env_hold(uint8_t *a, const os_env_t *e)
{
    a[6] = STAGE_SUSTAIN;
    a[7] = 0;
    a[3] = e->sustain;
    a[4] = 0;
}

static void run_env(const uint8_t *ram, uint8_t *vb, uint8_t *a, const os_program_t *prog, const os_env_t *e)
{
    int todo = env_triggered(ram, vb, a, e);
    uint32_t level, rate;
    uint8_t amp;
    if (todo == ENV_START) {
        a[7] = e->flags;
        if (e->flags & ENV_RESET) {
            a[3] = a[4] = 0;
            vb[VB_FAST] = 0xFF;
        }
        a[6] = STAGE_ATTACK;
        a[10] = e->time[ENV_DELAY];
        if (e->time_mod[ENV_DELAY].n)
            a[10] = to_byte(sum_taps(ram, vb, prog, e->time_mod[ENV_DELAY], e->time[ENV_DELAY]));
        todo = a[10] ? ENV_FALL : ENV_STAGES;
    } else if (todo == ENV_GO_ON) {
        todo = a[10] ? ENV_FALL : ENV_STAGES;
        if (a[10])
            a[10]--;
    }
    level = rd16(a + 3);
    if (todo == ENV_STAGES) {
        if (a[6] & STAGE_ATTACK) {
            rate = env_rate(ram, vb, prog, e, ENV_ATTACK);
            level += rate * rate;
            if (rate > 255u || level >= ENV_TOP) {
                level = ENV_TOP;
                a[6] = 0;
            }
            wr16(a + 3, level);
            rate_flag(vb, rate > 255u ? 255 : (uint8_t)rate);
        } else if (!(a[6] & STAGE_SUSTAIN)) {
            rate = env_rate(ram, vb, prog, e, ENV_DECAY);
            if (rate > 255u) {
                env_hold(a, e);
            } else {
                uint32_t fall = env_fall((uint8_t)(a[3] - e->sustain), rate);
                if (fall > level || level - fall < (uint32_t)e->sustain << 8)
                    env_hold(a, e);
                else
                    wr16(a + 3, level - fall);
            }
            rate_flag(vb, rate > 255u ? 255 : (uint8_t)rate);
        } else if (e->flags & ENV_DADR) {
            todo = ENV_FALL;
        } else {
            vb[VB_FAST] = 0;
            a[3] = e->sustain;
            a[4] = 0;
        }
    }
    if (todo == ENV_FALL) {
        if (!level) {
            vb[VB_FAST] = 0;
        } else {
            rate = env_rate(ram, vb, prog, e, ENV_RELEASE);
            if (rate <= 255u) {
                uint32_t fall = env_fall(a[3], rate);
                level = fall > level ? 0 : level - fall;
            } else {
                level = 0;
            }
            wr16(a + 3, level);
            rate_flag(vb, rate > 255u ? 255 : (uint8_t)rate);
        }
    }
    amp = e->amplitude;
    if (e->amp_mod.n)
        amp = to_byte(sum_taps(ram, vb, prog, e->amp_mod, amp));
    level = (uint32_t)amp * a[3] + ((uint32_t)amp * a[4] >> 8);
    a[0] = (uint8_t)(level >> 8);
    a[1] = vb[VB_FAST];
    a[2] = (uint8_t)level;
}

static void run_tracking(const uint8_t *ram, uint8_t *vb, const os_program_t *prog)
{
    const uint8_t *s = (prog->track.per_voice ? vb : ram) + prog->track.at;
    uint8_t v = (uint8_t)(prog->track.is_signed ? s[0] ^ 0x80 : s[0]), out;
    int k = v >> 6, lo = prog->track.point[k], hi = prog->track.point[k + 1], part = (v & 63) << 2;
    out = (uint8_t)(hi >= lo ? lo + ((hi - lo) * part >> 8) : lo - ((lo - hi) * part >> 8));
    vb[VB_TRACK + 1] = s[1];
    vb[VB_TRACK] = prog->track.is_signed ? out ^ 0x80 : out;
}

/* the portamento: towards the key at a constant speed, in a constant time, or slowing down */
static void run_glide(const uint8_t *ram, uint8_t *vb, const os_tables_t *tab, const os_program_t *prog, int v)
{
    int32_t now, to, step;
    uint8_t fine;
    if (prog->glide.mod.n) {
        uint16_t d = sum_taps(ram, vb, prog, prog->glide.mod, prog->glide.base);
        wr16(vb + VB_GLIDE_STEP, d & 0x8000 ? tab->glide[0] : d > 255 ? GLIDE_PAST : tab->glide[d >> 2]);
    } else {
        step = tab->glide[prog->glide.rate];
        if (prog->unison)                    /* the voices of a unison do not glide as one */
            step += v & 1 ? -(v * VOICE_KEYS >> 1) : v * VOICE_KEYS >> 1;
        wr16(vb + VB_GLIDE_STEP, (uint32_t)step);
    }
    if (prog->glide.legato && vb[VB_NEW_NOW] & 0x80) {
        vb[VB_GLIDE_SRC] = vb[VB_KEY2];
        vb[VB_GLIDE_SRC + 1] = vb[VB_KEY2 + 1];
        vb[VB_GLIDE] = vb[VB_KEY2];
        vb[VB_GLIDE + 1] = 0;
        return;
    }
    vb[VB_GLIDE_SRC + 1] = vb[VB_KEY2 + 1];
    to = vb[VB_KEY2] << 8;
    now = rd16(vb + VB_GLIDE);
    if (prog->glide.mode == 0) {
        step = rd16(vb + VB_GLIDE_STEP);
        if (to < now)
            step = -step;
    } else if (prog->glide.mode == 1 && !(vb[VB_SERVICE] & 0x80)) {
        step = rd16(vb + VB_GLIDE_INC);
        if (to < now)
            step = step ? step - 0x10000 : -0x10000;
    } else {
        int32_t away = to - now;
        uint8_t part = (uint8_t)(away < 0 ? -(uint8_t)((uint32_t)away >> 8) : away >> 8);
        if (part) {
            step = (int32_t)((uint32_t)part * rd16(vb + VB_GLIDE_STEP) >> 8) + 1;
            wr16(vb + VB_GLIDE_INC, (uint32_t)(away < 0 ? -step : step));
            if (away < 0)
                step = -step;
        } else {
            step = (rd16(vb + VB_GLIDE_INC) + 1) & 0xFFFF;
            if (away < 0)
                step -= 0x10000;
        }
    }
    if (to >= now)
        now = now + step > to ? to : now + step;
    else
        now = now + step < to ? to : now + step;
    wr16(vb + VB_GLIDE, (uint32_t)now);
    fine = (uint8_t)(now >> 8);
    fine = (uint8_t)(fine - 0x48);
    vb[VB_GLIDE_SRC] = fine & 0x80 ? 0 : (uint8_t)(fine << 1);
}

/* ------------------------------------------------------------------ the control voltages --- */
static uint16_t cv_sum(const uint8_t *ram, uint8_t *vb, const os_program_t *prog, os_taps_t list, uint16_t d)
{
    const os_tap_t *t = prog->tap + list.first, *end = t + list.n;
    for (; t < end; t++) {
        const uint8_t *s = tap_source(ram, vb, t);
        int down = t->negative;
        uint32_t x;
        vb[VB_FAST] |= s[1];
        if (t->wide) {
            x = (uint32_t)s[0] * t->amount + ((uint32_t)s[2] * t->amount >> 8);
        } else {
            uint8_t v = s[0];
            if (t->is_signed && v & 0x80) {
                v = (uint8_t)-v;
                down = !down;
            }
            x = (uint32_t)v * t->amount;
        }
        x >>= t->shift;
        d = (uint16_t)(down ? d - x : d + x);
        if (d & 0x8000)
            d = down ? 0 : WIDE_TOP;
    }
    return d;
}

/* a pitch before its modulations: where it starts, and the levers' bend and vibrato */
static uint16_t pitch_start(const uint8_t *ram, uint8_t *vb, const os_pitch_t *c)
{
    int32_t d = (int16_t)c->base;
    if (c->source == 0) {
        vb[VB_FAST] = 0;
    } else if (c->source == 1) {
        vb[VB_FAST] = vb[VB_KEY_FLAG];
        d += vb[VB_KEY] << 8;
    } else {
        vb[VB_FAST] = vb[VB_GLIDE_SRC + 1];
        d += rd16(vb + VB_GLIDE) >> 1;
    }
    d = d < 0 ? 0 : d > 0x7FFF ? 0x7FFF : d;
    if (c->levers & 2)
        vb[VB_FAST] |= ram[OS_VIB_AREA + 1];
    if (c->levers & 2) {
        d += (int8_t)ram[OS_VIB_AREA] * 4;
        if (d > 0x7FFF)                      /* (the vibrato's overflow leaves no room for a bend down) */
            return WIDE_TOP;
    }
    if (c->levers & 1) {
        int b = (int8_t)vb[VB_BEND];
        if (!(c->levers & 2))                /* (the bend's ends are whole semitones) */
            b = b == 127 ? 128 : b == -127 ? -128 : b;
        d += b * (uint8_t)(ram[OS_BEND_RANGE] << 1);
    }
    return (uint16_t)(d < 0 ? 0 : d > 0x7FFF ? 0x7FFF : d);
}

/* a channel of the converter: the last code it gave, the capacitors behind it, FAST straight to the chip's pin */
static void cv_out(mx_machine_t *m, int ch, int range, uint16_t d, uint8_t fast) { mx_cv_write(m, ch, range, d & 0x7FFF, fast & 0x80); }

static uint16_t between(const uint16_t *t, uint16_t at)
{
    int a = t[at >> 8], b = t[(at >> 8) + 1], part = at & 255;
    return (uint16_t)(b >= a ? a + ((b - a) * part >> 8) : a - ((a - b) * part >> 8));
}

static void run_dco(mx_machine_t *m, uint8_t *vb, const os_tables_t *tab, const os_program_t *prog, int v, int n)
{
    uint16_t pitch, count, height, shape;
    uint8_t high, moved;
    uint32_t x;
    int32_t h;
    int click = prog->click[n] && vb[VB_SERVICE];
    pitch = cv_sum(m->ram, vb, prog, prog->dco[n].mod, pitch_start(m->ram, vb, &prog->dco[n]));
    x = pitch + (uint32_t)(int32_t)(int16_t)prog->dco[n].offset;
    if (n == 1 && prog->unison) {            /* a unison spreads its voices' second DCOs */
        int k = v * VOICE_KEYS;
        x += (uint32_t)(int32_t)(k & 1 ? -2 * k : 2 * k);
    }
    pitch = x & 0x8000 ? WIDE_TOP : (uint16_t)x;
    count = between(tab->count, pitch);
    high = pitch >= HIGH_RANGE;
    if (high) {
        h = pitch - (int32_t)HIGH_RANGE + (int16_t)rd16(vb + VB_HEIGHT + 4 + 2 * n);
        h = h > 0x7FFF ? 0x7FFF : h;
    } else {
        h = pitch + (int16_t)rd16(vb + VB_HEIGHT + 2 * n);
    }
    height = between(tab->height, (uint16_t)h & 0x7FFF);
    moved = (vb[VB_HIGH1 + n] != 0) != high ? FAST : 0;
    vb[VB_HIGH1 + n] = high ? 0xFF : 0;
    if (click)
        count = 1;
    wr16(vb + (n ? VB_COUNT2 : VB_COUNT1), count);
    mx_dco_write(m, v, n, count);

    shape = cv_sum(m->ram, vb, prog, prog->shape[n].mod, prog->shape[n].base);
    if (shape >> 8 > SHAPE_TOP)
        shape = (uint16_t)(SHAPE_TOP << 8 | (shape & 255));
    if (shape < SHAPE_LOW)
        shape = SHAPE_LOW;
    x = ((uint32_t)(shape >> 8) * (height & 255) + (uint32_t)(shape & 255) * (height >> 8)) >> 8;
    x += (uint32_t)(shape >> 8) * (height >> 8);
    x = x > SHAPE_CV_TOP ? SHAPE_CV_TOP : x;
    cv_out(m, v * 8 + (n ? MX_CV_WSB : MX_CV_WSA), 0, (uint16_t)(x << 2), vb[VB_FAST] | moved);
    mx_range_write(m, v, n, high);

    if (prog->width[n].off) {
        cv_out(m, v * 8 + (n ? MX_CV_PWB : MX_CV_PWA), 1, 0, 0);
    } else {
        uint16_t w = cv_sum(m->ram, vb, prog, prog->width[n].mod, prog->width[n].base);
        x = ((uint32_t)(w >> 8) * (shape & 255) + (uint32_t)(w & 255) * (shape >> 8)) >> 8;
        x += (uint32_t)(w >> 8) * (shape >> 8);
        x <<= 2;
        cv_out(m, v * 8 + (n ? MX_CV_PWB : MX_CV_PWA), 0, (uint16_t)x, vb[VB_FAST] | (uint8_t)(x >> 8 & 0x80));
    }
}

/* the filter's voltage falls as its frequency rises, and each voice has its own correction along the way */
static uint16_t vcf_voltage(const uint8_t *vb, uint16_t d)
{
    const uint8_t *cal = vb + VB_CAL_VCF + 2 * (d >> 12);
    int a = rd16(cal), b = rd16(cal + 2), part = d >> 4 & 255;
    int32_t y = WIDE_TOP - d + (b >= a ? a + ((b - a) * part >> 8) : a - ((a - b) * part >> 8));
    return (uint16_t)(y & 0x8000 ? WIDE_TOP : y);
}

static uint16_t resonance_base(const uint8_t *vb, uint16_t r)
{
    uint32_t c = (uint16_t)-rd16(vb + VB_CAL_RES) >> 4, x;
    uint16_t d;
    if (r == 63)
        return WIDE_TOP;
    x = (r ? r + 1u : 0u) * c >> 8;          /* (the calibration's share, as the resonance opens) */
    d = (uint16_t)((r << 9) - (x << 6));
    return d & 0x8000 ? 0 : d;
}

void os_voice_run(mx_machine_t *m, const os_tables_t *tab, const os_program_t *prog, int v)
{
    const uint8_t *ram = m->ram;
    uint8_t *vb = m->ram + OS_VOICE(v);
    uint16_t d;
    int n;
    if (prog->lfo[0].on)
        run_lfo(ram, vb, vb + VB_LFO1, tab, prog, &prog->lfo[0]);
    if (prog->lfo[1].on)
        run_lfo(ram, vb, vb + VB_LFO2, tab, prog, &prog->lfo[1]);
    for (n = 0; n < 2; n++)
        if (prog->ramp[n].on)
            run_ramp(ram, vb, vb + (n ? VB_RAMP2 : VB_RAMP1), &prog->ramp[n]);
    for (n = 0; n < 3; n++)
        if (prog->env[n].on)
            run_env(ram, vb, vb + VB_ENV1 + n * (VB_ENV2 - VB_ENV1), prog, &prog->env[n]);
    if (prog->track.on)
        run_tracking(ram, vb, prog);
    if (prog->glide.on)
        run_glide(ram, vb, tab, prog, v);

    vb[VB_FAST] = 0;
    d = cv_sum(ram, vb, prog, prog->vca1.mod, prog->vca1.base);
    cv_out(m, v * 8 + MX_CV_VCA1, 0, d, vb[VB_FAST]);
    vb[VB_FAST] = 0;
    d = cv_sum(ram, vb, prog, prog->vca2.mod, 0);
    if (ram[OS_CC_PEDAL1] != 7)              /* (unless a pedal has taken the volume's controller) */
        d = (uint16_t)((uint32_t)(d >> 8) * vb[VB_VOLUME] + ((uint32_t)(d & 255) * vb[VB_VOLUME] >> 8));
    /* a level that falls goes out before the pitch moves, one that rises after everything else */
    if (d <= rd16(vb + VB_VCA2))
        cv_out(m, v * 8 + MX_CV_VCA2, 0, d, vb[VB_FAST]);
    wr16(vb + VB_VCA2, d | (uint32_t)vb[VB_FAST] << 8);
    vb[VB_FAST] = 0;

    run_dco(m, vb, tab, prog, v, 0);
    run_dco(m, vb, tab, prog, v, 1);

    d = cv_sum(ram, vb, prog, prog->vcf.mod, pitch_start(ram, vb, &prog->vcf));
    cv_out(m, v * 8 + MX_CV_FREQ, 2, vcf_voltage(vb, d), vb[VB_FAST]);
    vb[VB_FAST] = 0;
    d = cv_sum(ram, vb, prog, prog->fm.mod, prog->fm.base);
    cv_out(m, v * 8 + MX_CV_FM, 1, d, vb[VB_FAST]);
    vb[VB_FAST] = 0;
    d = cv_sum(ram, vb, prog, prog->resonance.mod, resonance_base(vb, prog->resonance.base));
    cv_out(m, MX_CV_RES(v), 0, d, vb[VB_FAST]);
    vb[VB_FAST] = 0;
    d = cv_sum(ram, vb, prog, prog->mix.mod, prog->mix.base);
    cv_out(m, MX_CV_MIX(v), 2, d, vb[VB_FAST]);
    cv_out(m, v * 8 + MX_CV_VCA2, 0, rd16(vb + VB_VCA2), vb[VB_VCA2]);
    vb[VB_VCA2] &= 0x7F;
}

void os_vibrato_run(mx_machine_t *m, const os_tables_t *tab, const os_program_t *prog, int v)
{
    run_lfo(m->ram, m->ram + OS_VOICE(v), m->ram + OS_VIB_AREA, tab, prog, &prog->vibrato);
}
