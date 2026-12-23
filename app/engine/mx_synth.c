/* Copyright (c) 2026 Conte Audio Lab */
/* The instrument (engine/mx_synth.h): the board, block by block, and the six voices. */
#include "mx_synth.h"

#include "mx_libc.h"
#include "mx_math.h"

#define RTCT_LOW 7.34e-4f         /* MODEL: the wave converter's Rt x Ct, MTRX-1K's: the calibrated ramp 2.5 V (saw) to 5 V (triangle) */
#define RTCT_HIGH (RTCT_LOW / 13.8f)   /* MODEL: the high range's ratio, MTRX-1K's */
#define STOPPED_COUNT 1u          /* the timer gives no edge: the converter is held (the DCO's click) */
#define COUNT_STAYS 2u            /* control steps a new count must stay before it is believed (0.36 ms) */
#define HEIGHT_LAG 0.006f         /* seconds, each of the two stages following the ramp height (MTRX-1K) */
#define RANGE_SETTLES 0.012f      /* seconds the waveshape voltage takes after a change of range */
#define OUTPUT_GAIN 0.18f         /* MTRX-1K's, into its soft clip */
#define CV_TAU (1e6f * 33e-9f * 6.8e-9f / (33e-9f + 6.8e-9f))   /* the S&H network's time constant */
#define CYCLES_NUM 20000u
#define CYCLES_DEN 441u
#define BOOT_STEP 0.1f            /* seconds of the board a step of the boot */
#define BOOT_LOOK 2000u           /* cycles between two looks at whether the OS calibrates, or is up */
#define BOOT_RUNS 4u              /* engine runs after which the OS is up */
#define INIT_RELEASE_CYCLES (400u * 2000u)   /* the init boot lets go of ENTER after the boot's check (~260 ms) */
#define PULSE_HYSTERESIS 2e-3f    /* MTRX-1K's: the noise floor alone does not switch the comparator */
#define LIN_SHUT 0.1f             /* volts at or below which the VCAs let nothing through (mx_cem.c) */
#define LOG_SHUT 0.3f
#define LIN_ON 0.2f               /* volts on VCA 2 above which a voice counts as sounding (for the screens) */

static float expf_neg(float x) { return mx_exp2f(-x * 1.44269504f); }   /* e^-x */

void mx_synth_init(mx_synth_t *s, const uint8_t *rom, const uint8_t *patch)
{
    int v;
    mx_machine_init(&s->m, rom, patch);
    for (v = 0; v < MX_NVOICES; v++)
        mx_cem_init(&s->voice[v], MX_RATE);
    s->cv_k_ctl = 1.0f - expf_neg((float)MX_CTL / (CV_TAU * MX_RATE));
    s->cv_k_sample = 1.0f - expf_neg(1.0f / (CV_TAU * MX_RATE));
    s->height_k = 1.0f - expf_neg((float)MX_CTL / (HEIGHT_LAG * MX_RATE));
    s->dc_coeff = 1.0f - 2.0f * 3.14159265f * 5.0f / MX_RATE;
    s->split = 0;
    s->clock = 0;
}

void mx_synth_split(mx_synth_t *s, const mx_split_t *split) { s->split = split; }

void mx_synth_start(mx_synth_t *s)
{
    int v;
    mx_machine_reset(&s->m);
    for (v = 0; v < MX_NVOICES; v++)
        mx_cem_reset(&s->voice[v]);
    memset(s->dco, 0, sizeof s->dco);
    s->noise_state = 0x1234567u;
    s->low_state = 0.f;
    s->dc_in = s->dc_out = 0.0f;
    s->cycle_acc = 0;
    s->pulse = 0;
    s->sample_cycle = s->m.cpu.cycles;
    if (!s->m.rom)
        os_start(&s->os, &s->m);
    s->cur = 0;
    s->cur_n = 0;
}

static float white(mx_synth_t *s)
{
    uint32_t x = s->noise_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->noise_state = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}

/* a DCO's period from its timer's count, believed once it has stayed */
static uint16_t track_count(mx_dco_track_t *t, uint16_t count)
{
    if (count != t->seen) {
        t->seen = count;
        t->seen_for = 0;
    } else if (t->seen_for < 0xFFFFu) {
        t->seen_for++;
    }
    if (t->seen_for >= COUNT_STAYS || !t->target)
        t->target = count;
    return t->target;
}

/* the waveshape voltage for the ramp height the OS means at this pitch, followed with a lag (MTRX-1K) */
static float waveshape(mx_synth_t *s, mx_dco_track_t *t, float volts, float rtct, uint32_t count)
{
    float pitch, height;
    if (count <= STOPPED_COUNT || mx_calibrating(&s->m)) {   /* (the OS measures the voltage it has just written) */
        t->h1 = t->h2 = t->pitch = t->rtct = 0.0f;
        return volts;
    }
    if (rtct != t->rtct) {
        if (t->rtct > 0.0f)
            t->range_hold = (uint32_t)(RANGE_SETTLES * MX_RATE / (float)MX_CTL);
        t->rtct = rtct;
    }
    pitch = 1.0f / (float)count;
    if (t->pitch <= 0.0f)
        t->pitch = pitch;
    t->pitch += (pitch - t->pitch) * s->cv_k_ctl;
    height = volts / (t->pitch * rtct);
    if (t->h2 <= 0.0f)
        t->h1 = t->h2 = height;
    if (t->range_hold) {
        t->range_hold--;
    } else {
        t->h1 += (height - t->h1) * s->height_k;
        t->h2 += (t->h1 - t->h2) * s->height_k;
    }
    return t->h2 * rtct * pitch;
}

static void controls(mx_synth_t *s, int v, mx_cem_ctl_t *c)
{
    const mx_machine_t *m = &s->m;
    const float *pin = m->pin + v * 8;
    int d;
    for (d = 0; d < 2; d++) {
        mx_dco_track_t *t = &s->dco[v][d];
        uint16_t raw = mx_dco_count(m, v, d);
        int calibrating = mx_calibrating(m);
        uint32_t count = calibrating ? raw : track_count(t, raw);
        float rtct = mx_range_high(m, v, d) ? RTCT_HIGH : RTCT_LOW;
        float period = (float)(count ? count : 65536u) / MX_DCO_CLOCK;
        if (s->vintage && !calibrating) {
            static const float spread[2][6]={{.8f,-.52f,.35f,-1.f,.64f,-.27f},{-.68f,.92f,-.29f,.73f,-.82f,.14f}};
            period *= 1.f + .001733f * s->vintage * spread[d][v];
        }
        float ws = waveshape(s, t, pin[d ? MX_CV_WSB : MX_CV_WSA], rtct, count ? count : 65536u);
        if (d) {
            c->period_b = period;
            c->hold_b = count == STOPPED_COUNT && !calibrating;
            c->rtct_b = rtct;
            c->ws_b = ws;
        } else {
            c->period_a = period;
            c->hold_a = count == STOPPED_COUNT && !calibrating;
            c->rtct_a = rtct;
            c->ws_a = ws;
        }
    }
    c->pw_a = pin[MX_CV_PWA];
    c->pw_b = pin[MX_CV_PWB];
    c->freq = pin[MX_CV_FREQ];
    if (s->vintage_filter && !mx_calibrating(m)) {
        static const float spread[6] = {.8f,-.5f,1,-1,.5f,-.8f};
        c->freq -= .0145833f * s->vintage_filter * spread[v];
    }
    c->res_comp = s->res_comp;
    c->log_gain = pin[MX_CV_VCA1];
    c->lin_gain = pin[MX_CV_VCA2];
    c->mod = pin[MX_CV_FM];
    c->balance = m->pin[MX_CV_MIX(v)];
    c->resonance = m->pin[MX_CV_RES(v)];
    /* $1D00: bits 5-4 the wave select levels; bit 3 low restarts DCO 1's timer with DCO 2, bit 2 low discharges */
    switch ((m->vctl >> 4) & 3) {
    case 3: c->sloped_a = 1; c->sloped_b = 0; break;
    case 2: c->sloped_a = 0; c->sloped_b = 0; break;
    case 1: c->sloped_a = 0; c->sloped_b = 1; break;
    default: c->sloped_a = 1; c->sloped_b = 1; break;
    }
    c->sync = (uint8_t)(3 - ((m->vctl >> 2) & 3));
    c->noise_b = (m->lat259[0] >> 6) & 1;
}

/* the board through the block: its controls every MX_CTL samples */
static void run_board(mx_synth_t *s, uint32_t n)
{
    uint32_t i, slice = 0, on = 0, ta, tb, run = 0, ctl = 0, steps0 = s->m.n_steps, lines0 = s->m.n_lines;
    int v;
    for (i = 0; i < n; i += MX_CTL, slice++) {
        uint32_t len = n - i < MX_CTL ? n - i : MX_CTL;
        uint64_t cycles;
        s->cycle_acc += len * CYCLES_NUM;      /* 2 MHz / 44.1 kHz = 20000 / 441 cycles a sample, kept exact */
        cycles = s->cycle_acc / CYCLES_DEN;
        s->cycle_acc -= cycles * CYCLES_DEN;
        s->sample_cycle += cycles;
        ta = s->clock ? s->clock() : 0u;
        if (s->m.rom)
            mx_run(&s->m, s->sample_cycle);
        else
            os_run(&s->os, &s->m, s->sample_cycle);
        tb = s->clock ? s->clock() : 0u;
        mx_cv_advance(&s->m, len == MX_CTL ? s->cv_k_ctl : 1.0f - expf_neg((float)len / (CV_TAU * MX_RATE)));
        for (v = 0; v < MX_NVOICES; v++)
            controls(s, v, &s->ctl[s->cur][slice][v]);
        run += tb - ta;
        ctl += (s->clock ? s->clock() : 0u) - tb;
    }
    s->t_run = run;
    s->t_ctl = ctl;
    s->steps = s->m.n_steps - steps0;
    s->looks = s->m.n_lines - lines0;
    for (i = 0; i < n; i++)
        s->noise[s->cur][i] = white(s);
    for (v = 0; v < MX_NVOICES; v++)
        if (s->m.pin[v * 8 + MX_CV_VCA2] > LIN_ON && s->m.pin[v * 8 + MX_CV_VCA1] > 0.3f)
            on |= 1u << v;
    s->voices_on = on;
}

/* MX_CTL samples of the board while it calibrates: the voices first (only those whose VCAs are open), then the OS with
 * each edge of their mix on PULSE where it falls within its sample */
static void measure(mx_synth_t *s)
{
    float sum[MX_CTL] = {0.0f}, one[MX_CTL], noise[MX_CTL];
    uint32_t i;
    int v;
    mx_cv_advance(&s->m, s->cv_k_ctl);
    for (i = 0; i < MX_CTL; i++)
        noise[i] = white(s);
    for (v = 0; v < MX_NVOICES; v++) {
        mx_cem_ctl_t c;
        if (s->m.pin[v * 8 + MX_CV_VCA2] < LIN_SHUT || s->m.pin[v * 8 + MX_CV_VCA1] < LOG_SHUT)
            continue;
        controls(s, v, &c);
        mx_cem_block(&s->voice[v], &c, noise, one, MX_CTL);
        for (i = 0; i < MX_CTL; i++)
            sum[i] += one[i];
    }
    for (i = 0; i < MX_CTL; i++) {
        float before = s->dc_out, y = sum[i] - s->dc_in + s->dc_coeff * before;
        float level = s->pulse ? -PULSE_HYSTERESIS : PULSE_HYSTERESIS;
        uint32_t cycles;
        s->dc_in = sum[i];
        s->dc_out = y;
        s->cycle_acc += CYCLES_NUM;
        cycles = s->cycle_acc / CYCLES_DEN;
        s->cycle_acc -= cycles * CYCLES_DEN;
        if (s->pulse ? y < level : y > level) {
            float at = (before - level) / (before - y);
            s->pulse ^= 1u;
            at = at < 0.0f ? 0.0f : at > 1.0f ? 1.0f : at;
            mx_pulse(&s->m, s->pulse, s->sample_cycle + (uint32_t)(at * (float)cycles));
        } else {
            mx_pulse(&s->m, s->pulse, s->sample_cycle);
        }
        s->sample_cycle += cycles;
        mx_run(&s->m, s->sample_cycle);
    }
}

void mx_init_boot_begin(mx_synth_t *s)
{
    mx_synth_start(s);
    s->m.row[1] = MX_SW1_ENTER;
}

int mx_boot_step(mx_synth_t *s, uint32_t max_s)
{
    uint64_t to = s->m.cpu.cycles + (uint64_t)(BOOT_STEP * (float)MX_CLOCK_HZ);
    while (s->m.cpu.cycles < to) {
        if (s->m.cpu.cycles >= INIT_RELEASE_CYCLES)
            s->m.row[1] = 0;                 /* ENTER let go */
        if (mx_calibrating(&s->m)) {
            measure(s);
            continue;
        }
        if (s->m.runs >= BOOT_RUNS)
            return 1;
        mx_run(&s->m, s->m.cpu.cycles + BOOT_LOOK);
        s->sample_cycle = s->m.cpu.cycles;
    }
    return s->m.cpu.cycles >= (uint64_t)max_s * MX_CLOCK_HZ ? -1 : 0;
}

/* voices lo..hi-1 through n frames on the controls in buffer b */
static void render_voices(mx_synth_t *s, int lo, int hi, uint32_t b, uint32_t n)
{
    int v;
    uint32_t i;
    for (v = lo; v < hi; v++) {
        mx_cem_t *c = &s->voice[v];
        float *o = s->out[v];
        for (i = 0; i < n; i += MX_CTL)
            mx_cem_block(c, &s->ctl[b][i / MX_CTL][v], s->noise[b] + i, o + i, n - i < MX_CTL ? n - i : MX_CTL);
    }
}

/* the next voice for core me (0 this one, from the top; 1 the second, from the bottom), or -1 when none is left.
 * Peterson's lock around the take, the cores' reads and writes ordered by the split's barrier. The wait is bounded
 * (a few hundred microseconds at most): a second core given up inside the lock lets this one through */
#define CLAIM_SPINS 4000u
static int claim(mx_synth_t *s, uint32_t me)
{
    uint32_t other = me ^ 1u, spins = 0;
    int v = -1;
    void (*sync)(void) = s->split ? s->split->sync : 0;
    s->want[me] = 1u;
    s->turn = other;
    if (sync)
        sync();
    while (s->want[other] && s->turn == other && ++spins < CLAIM_SPINS)
        ;
    if (s->lo < s->hi)
        v = me ? (int)s->lo++ : (int)--s->hi;
    if (sync)
        sync();
    s->want[me] = 0u;
    return v;
}

static void voices_2(void *arg)                /* the second core's share: voices from the bottom until they meet */
{
    mx_synth_t *s = arg;
    int v;
    while ((v = claim(s, 1u)) >= 0) {
        render_voices(s, v, v + 1, s->block_buf, s->block_n);
        s->done2 |= 1u << v;
        if (s->split && s->split->sync)
            s->split->sync();
    }
}

void mx_synth_render(mx_synth_t *s, float *out, uint32_t n)
{
    uint32_t i, t0 = s->clock ? s->clock() : 0u, t1, t2;
    int ahead, on_core2 = 0;
    if (n > MX_MAX_BLOCK)
        n = MX_MAX_BLOCK;
    /* the voices on the block before's controls, beside the board; silent at the start and when the block's length
     * changes, while there are none */
    ahead = s->cur_n == n;
    s->block_n = n;
    s->block_buf = s->cur ^ 1u;
    s->lo = 0u;
    s->hi = MX_NVOICES;
    s->done2 = 0u;
    if (ahead)
        on_core2 = s->split && s->split->start(voices_2, s);
    run_board(s, n);
    t1 = s->clock ? s->clock() : 0u;
    if (!ahead) {
        memset(s->out, 0, sizeof s->out);
        t2 = t1;
    } else if (on_core2) {
        int v;
        while ((v = claim(s, 0u)) >= 0)
            render_voices(s, v, v + 1, s->block_buf, n);
        t2 = s->clock ? s->clock() : 0u;
        if (s->split->wait() != 0)            /* given up, its job dropped: what it took and did not finish */
            for (v = 0; v < (int)s->lo; v++)
                if (!(s->done2 >> v & 1u))
                    render_voices(s, v, v + 1, s->block_buf, n);
    } else {
        render_voices(s, 0, MX_NVOICES, s->block_buf, n);
        t2 = s->clock ? s->clock() : 0u;
    }
    s->cur ^= 1u;
    s->cur_n = n;
    if (s->clock) {
        uint32_t t3 = s->clock();
        s->t_board = t1 - t0;
        s->t_voices = t2 - t1;
        s->t_wait = t3 - t2;
    }
    for (i = 0; i < n; i++) {
        float sum = s->out[0][i] + s->out[1][i] + s->out[2][i] + s->out[3][i] + s->out[4][i] + s->out[5][i];
        float y = sum - s->dc_in + s->dc_coeff * s->dc_out, x2;
        s->dc_in = sum;
        s->dc_out = y;
        s->low_state += .024626f * (y - s->low_state);
        y = (y + .85f*s->body*s->low_state) * OUTPUT_GAIN * (1.f+2.3f*s->drive);                     /* a soft clip, tanh-like */
        if (y > 3.0f)
            y = 3.0f;
        if (y < -3.0f)
            y = -3.0f;
        x2 = y * y;
        out[i] = y * (27.0f + x2) / ((27.0f + 9.0f * x2)*(1.f+.6f*s->drive));
    }
}
