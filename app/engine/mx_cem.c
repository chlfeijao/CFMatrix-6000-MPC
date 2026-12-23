/* SPDX-License-Identifier: GPL-3.0-only */
/* One CEM3396 voice (engine/mx_cem.h): a C port of cem3396.cpp from Retromulator, by discoDSP (George Reales), GPL-3.0,
 * as MTRX-1K (GPR Music Project, GPL-3.0) carries it. The port and its changes, 2026: Conte Audio Lab. */
#include "mx_cem.h"

#include "mx_math.h"

#define SHAPER_PEAK 2.5f            /* 5/24 Vcc: the sloped output at its top */
#define SHAPER_END 5.0f             /* 5/12 Vcc: back at its bottom */
#define RAMP_LIMIT 10.0f            /* where a capacitor that is not discharged stops */
#define MAX_RAMP_PERIODS 64.0f
#define PI_F 3.14159265f
#define NEAR_ONE 0.9999f

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* tanh and atan for the ladder's saturation and damping: fits, bounded, and of slope 1 at 0: the atan acts on the first
 * stage's state every sample, and a slope of 0.97 there drains it, most at a low cutoff */
static float tanh_fast(float x)
{
    float x2;
    if (x > 3.0f)
        return 1.0f;
    if (x < -3.0f)
        return -1.0f;
    x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static float atan_fast(float x)
{
    float a = mx_fabsf(x), r;
    if (a > 1.0f) {
        float i = 1.0f / a;
        r = 1.57079633f - i * (1.0f - i * i * (0.33f - 0.1154f * i * i));
    } else {
        r = a * (1.0f - a * a * (0.33f - 0.1154f * a * a));
    }
    return x < 0.0f ? -r : r;
}

/* the sloped waveform for a ramp voltage, 0..1, and its slope */
static float shaper(float v)
{
    if (v <= 0.0f)
        return 0.0f;
    if (v <= SHAPER_PEAK)
        return v * (1.0f / SHAPER_PEAK);
    if (v <= SHAPER_END)
        return (SHAPER_END - v) * (1.0f / SHAPER_PEAK);
    return 0.0f;
}

static float shaper_slope(float v)
{
    if (v < SHAPER_PEAK)
        return 1.0f / SHAPER_PEAK;
    if (v < SHAPER_END)
        return -1.0f / SHAPER_PEAK;
    return 0.0f;
}

/* cubic B-spline BLEP and BLAMP residuals, t samples from the event, zero outside +-2 */
static float blep(float t)
{
    float a = mx_fabsf(t), i;
    if (a >= 2.0f)
        return 0.0f;
    if (a < 1.0f) {
        i = 0.5f + (4.0f * a - 2.0f * a * a * a + 0.75f * a * a * a * a) * (1.0f / 6.0f);
    } else {
        float u = 2.0f - a;
        i = 1.0f - u * u * u * u * (1.0f / 24.0f);
    }
    return t < 0.0f ? 1.0f - i : i - 1.0f;
}

static float blamp(float t)
{
    float a = mx_fabsf(t), u;
    if (a >= 2.0f)
        return 0.0f;
    if (a < 1.0f)
        return 7.0f / 30.0f - 0.5f * a + (2.0f * a * a - 0.5f * a * a * a * a + 0.15f * a * a * a * a * a) * (1.0f / 6.0f);
    u = 2.0f - a;
    return u * u * u * u * u * (1.0f / 120.0f);
}

/* corrections for the samples n-2 .. n+1 around the current one */
typedef struct {
    float t[4];
} corr_t;

static void corr_step(corr_t *c, float h, float d)
{
    int k;
    for (k = 0; k < 4; k++)
        c->t[k] += h * blep(d + (float)(k - 2));
}

static void corr_kink(corr_t *c, float slope_delta, float d)
{
    int k;
    for (k = 0; k < 4; k++)
        c->t[k] += slope_delta * blamp(d + (float)(k - 2));
}

typedef struct {
    float sloped, pulse;
    int fell;                   /* the timer's output went low, half way through its period */
    float fall_d;               /* samples since that edge */
} conv_out_t;

/* the shaper's corners and the pulse edge between two phases of one ramp; after = samples from the segment's end */
static void crossings(corr_t *sl, corr_t *pu, float vp, float offset, float dv, float pw, float p0, float p1,
                      float after)
{
    float v0 = vp * (p0 + offset), v1 = vp * (p1 + offset), dvs = maxf(1e-9f, dv);
#define AT(v) minf(NEAR_ONE, (v1 - (v)) / dvs + after)
    if (v0 < SHAPER_PEAK && v1 >= SHAPER_PEAK)
        corr_kink(sl, -2.0f / SHAPER_PEAK * dv, AT(SHAPER_PEAK));
    if (v0 < SHAPER_END && v1 >= SHAPER_END)
        corr_kink(sl, 1.0f / SHAPER_PEAK * dv, AT(SHAPER_END));
    if (pw > 0.0f && v0 < pw && v1 >= pw)
        corr_step(pu, -2.0f, AT(pw));
#undef AT
}

/* one converter's constants while its controls hold still (a block) */
typedef struct {
    float rtct, ws, pw;
    int off, hold;              /* off: no period or no timing resistance, silent */
    float dvh;                  /* held: the ramp's rise a sample */
    float dphase, vp, dv, duty; /* running (dphase < 0.5): the phase a sample, the ramp's peak and rise, the duty */
} conv_k_t;

static void conv_setup(conv_k_t *k, float period, int hold, float rtct, float ws, float pw, float inv_rate)
{
    k->rtct = rtct;
    k->ws = ws;
    k->pw = pw;
    k->hold = hold;
    k->off = period <= 0.0f || rtct <= 0.0f;
    k->dphase = 0.0f;
    if (k->off)
        return;
    if (hold) {
        k->dvh = maxf(0.0f, ws) / rtct * inv_rate;
        return;
    }
    k->dphase = inv_rate / period;
    if (k->dphase >= 0.5f)
        return;
    k->vp = maxf(0.0f, ws) * period / rtct;  /* the ramp's peak for this period */
    k->dv = k->vp * k->dphase;
    /* centred on its own duty cycle, so a change of width does not step the DC level */
    k->duty = pw <= 0.0f ? 0.0f : (pw < k->vp ? pw / k->vp : 1.0f);
}

/* one converter through one sample: band-limited sloped and pulse outputs */
static conv_out_t run_conv(mx_conv_t *st, const conv_k_t *k, corr_t *sl, corr_t *pu)
{
    conv_out_t out = {0.0f, 0.0f, 0, 0.0f};
    float dphase, vp, dv, start, end, offset, v, pw = k->pw;
    if (k->off)
        return out;
    if (k->hold) {
        /* no discharge: the capacitor charges on past the ramp's top, the sloped output runs through its peak and
         * rests at its bottom, the pulse falls once */
        float dvh = k->dvh, v0 = st->last_ramp, v1 = minf(v0 + dvh, RAMP_LIMIT);
        if (v1 > v0) {
#define ATH(x) minf(NEAR_ONE, (v1 - (x)) / dvh)
            if (v0 < SHAPER_PEAK && v1 >= SHAPER_PEAK)
                corr_kink(sl, -2.0f / SHAPER_PEAK * dvh, ATH(SHAPER_PEAK));
            if (v0 < SHAPER_END && v1 >= SHAPER_END)
                corr_kink(sl, 1.0f / SHAPER_PEAK * dvh, ATH(SHAPER_END));
            if (pw > 0.0f && v0 < pw && v1 >= pw)
                corr_step(pu, -2.0f, ATH(pw));
#undef ATH
        }
        st->last_ramp = v1;
        st->held = 1;
        out.sloped = shaper(v1) * 2.0f - 1.0f;
        out.pulse = (v1 < pw ? 2.0f : 0.0f) - 2.0f * st->duty;
        return out;
    }
    dphase = k->dphase;
    if (dphase >= 0.5f) {                    /* discharged faster than it charges: the ramp stays near 0 V */
        st->phase = st->offset = st->last_ramp = 0.0f;
        st->held = 0;
        return out;
    }
    vp = k->vp;
    dv = k->dv;
    if (st->held) {                          /* the pulses are back: the first discharges what the capacitor holds */
        float vh = st->last_ramp;
        corr_step(sl, -shaper(vh), NEAR_ONE);
        corr_kink(sl, (shaper_slope(0.0f) - shaper_slope(vh)) * dv, NEAR_ONE);
        if (pw > 0.0f && vh >= pw)
            corr_step(pu, 2.0f, NEAR_ONE);
        st->phase = st->offset = 0.0f;
        st->held = 0;
    }
    start = st->phase;
    end = start + dphase;
    offset = st->offset;
    if (end >= 1.0f) {
        float d, v_end;
        end -= 1.0f;
        d = end / dphase;
        crossings(sl, pu, vp, offset, dv, pw, start, 1.0f, d);
        v_end = minf(vp * (1.0f + offset), RAMP_LIMIT);
        corr_step(sl, -shaper(v_end), d);
        corr_kink(sl, (shaper_slope(0.0f) - shaper_slope(v_end)) * dv, d);
        if (pw > 0.0f && v_end >= pw)
            corr_step(pu, 2.0f, d);
        offset = 0.0f;                       /* its own pulse brings ramp and timer together again */
        crossings(sl, pu, vp, offset, dv, pw, 0.0f, end, 0.0f);
    } else {
        crossings(sl, pu, vp, offset, dv, pw, start, end, 0.0f);
        if (start < 0.5f && end >= 0.5f) {
            out.fell = 1;
            out.fall_d = (end - 0.5f) / dphase;
        }
    }
    st->phase = end;
    st->offset = offset;
    v = minf(vp * (end + offset), RAMP_LIMIT);
    out.sloped = shaper(v) * 2.0f - 1.0f;
    out.pulse = (pw > 0.0f && v < pw ? 2.0f : 0.0f) - 2.0f * k->duty;
    st->last_ramp = v;
    st->duty = k->duty;
    return out;
}

void mx_cem_init(mx_cem_t *c, float rate)
{
    c->rate = rate;
    c->inv_rate = 1.0f / rate;
    c->damp = 0.2f * mx_sqrtf(44000.0f / rate);
    c->damp_inv = 1.0f / c->damp;
    c->cv_k = 1.0f - mx_exp2f(-1.44269504f / (0.001f * rate));
    c->noise_gain = mx_sqrtf(rate / 96000.0f);
    mx_cem_reset(c);
}

void mx_cem_reset(mx_cem_t *c)
{
    int i;
    c->a.phase = c->a.offset = c->a.last_ramp = c->a.duty = 0.0f;
    c->a.held = 0;
    c->b = c->a;
    for (i = 0; i < 3; i++)
        c->hist_a[i] = c->hist_b[i] = 0.0f;
    for (i = 0; i < 4; i++)
        c->s[i] = 0.0f;
    c->log_gain = c->lin_gain = 0.0f;
    c->comp_low = c->comp_low2 = 0.f;
    c->logv_at = c->logv = 0.0f;              /* (the log VCA shut at 0 V) */
    c->init = 0;
}

/* the ladder's coefficients for a cutoff */
typedef struct {
    float gg, inv, g2, g3, g4;
} ladder_k_t;

static void ladder_setup(ladder_k_t *l, float cutoff, float inv_rate)
{
    float g = mx_tanf(PI_F * cutoff * inv_rate);
    l->gg = g / (1.0f + g);
    l->inv = 1.0f / (1.0f + g);
    l->g2 = l->gg * l->gg;
    l->g3 = l->g2 * l->gg;
    l->g4 = l->g3 * l->gg;
}

static float ladder(mx_cem_t *c, const ladder_k_t *l, float in, float k)
{
    float gg = l->gg, inv = l->inv, x;
    float s_sum = l->g3 * c->s[0] * inv + l->g2 * c->s[1] * inv + gg * c->s[2] * inv + c->s[3] * inv;
    int i;
    /* zero delay feedback with the input stage saturating, then OB-Xd style damping of the first stage */
    x = tanh_fast((in - k * s_sum) / (1.0f + k * l->g4));
    for (i = 0; i < 4; i++) {
        float v = (x - c->s[i]) * gg, y = v + c->s[i];
        c->s[i] = y + v;
        if (i == 0)
            c->s[0] = atan_fast(c->s[0] * c->damp) * c->damp_inv;
        x = y;
    }
    return x;
}

/* the history of a converter's output: two samples back, for the BLEP's pre-event half */
static float delayed(float *h, float naive, const corr_t *pu, const corr_t *sl, int use_sloped)
{
    float cc[4], out;
    int k;
    for (k = 0; k < 4; k++)
        cc[k] = pu->t[k] + (use_sloped ? sl->t[k] * 2.0f : 0.0f);
    out = h[0] + cc[0];
    h[0] = h[1] + cc[1];
    h[1] = h[2] + naive + cc[2];
    h[2] = cc[3];
    return out;
}

/* the audio taper VCA: exponential to -15 dB at 3.3 V, then linear to 0 dB at 5 V */
static float log_vca(float v)
{
    if (v <= 0.3f)
        return 0.0f;
    if (v < 3.3f)
        return mx_exp2f((-90.0f + (v - 0.3f) * 25.0f) * 0.05f * 3.32192809f);
    return 0.178f + (minf(v, 5.0f) - 3.3f) * (0.822f / 1.7f);
}

/* what a block's controls fix */
typedef struct {
    conv_k_t a, b;
    float d_b;                  /* converter B under the noise: its timer's phase a sample */
    float g_a, depth, fc0, k, post;
    ladder_k_t lad;             /* without FM, the ladder's for the whole block */
} block_k_t;

/* The FM-1's RAM answers a load in some 8 cycles, and the cache serves only the flash: the sample loop keeps the
 * voice's state in locals, and what is rare (a corner, an edge or a discharge within the sample, sync, a held
 * capacitor) goes the long way below, through the state in memory, as the loop leaves it there for it. */

/* converter B through one sample the long way, and its output two samples late */
static __attribute__((noinline)) float conv_b_slow(mx_cem_t *c, const mx_cem_ctl_t *in, const block_k_t *K,
                                                   conv_out_t *b)
{
    corr_t slb = {{0}}, pub = {{0}};
    *b = run_conv(&c->b, &K->b, &slb, &pub);
    return delayed(c->hist_b, b->pulse + (in->sloped_b ? b->sloped : 0.0f), &pub, &slb, in->sloped_b);
}

/* converter A the long way: sync as the voice board does it (B's falling edge discharges A's capacitor, bit 0, and/or
 * restarts A's timer through its GATE, bit 1, which discharges too only if A's output was low: its period's second
 * half), then its sample, and its output two samples late */
static __attribute__((noinline)) float conv_a_slow(mx_cem_t *c, const mx_cem_ctl_t *in, const block_k_t *K,
                                                   conv_out_t b)
{
    corr_t sla = {{0}}, pua = {{0}};
    conv_out_t a;
    if (b.fell && in->sync && !in->hold_a && in->period_a > 0.0f && in->rtct_a > 0.0f) {
        float d_a = K->a.dphase, timer = c->a.phase + d_a * (1.0f - b.fall_d);
        if (d_a < 0.5f && timer < 1.0f) {
            int restart = (in->sync & 2) != 0, discharge = (in->sync & 1) != 0 || timer >= 0.5f;
            float ramp = timer + c->a.offset;
            if (discharge && ramp > 0.0f) {
                float vp = K->a.vp, v = minf(vp * ramp, RAMP_LIMIT);
                corr_step(&sla, -shaper(v), b.fall_d);
                corr_kink(&sla, (shaper_slope(0.0f) - shaper_slope(v)) * vp * d_a, b.fall_d);
                if (in->pw_a > 0.0f && v >= in->pw_a)
                    corr_step(&pua, 2.0f, b.fall_d);
            }
            if (restart) {
                c->a.phase = -d_a * (1.0f - b.fall_d);
                c->a.offset = discharge ? 0.0f : minf(ramp, MAX_RAMP_PERIODS);
            } else {
                c->a.offset = -timer;
            }
        }
    }
    a = run_conv(&c->a, &K->a, &sla, &pua);
    return delayed(c->hist_a, a.pulse + (in->sloped_a ? a.sloped : 0.0f), &pua, &sla, in->sloped_a);
}

static __attribute__((noinline)) float ladder_fm(mx_cem_t *c, const block_k_t *K, float conv_a, float in)
{
    ladder_k_t lad;
    ladder_setup(&lad, clampf(K->fc0 * maxf(0.0f, 1.0f + K->depth * conv_a * 0.5f), 5.0f, c->rate * 0.45f),
                 c->inv_rate);
    return ladder(c, &lad, in, K->k);
}

/* a running converter's sample when nothing happens within it, no discharge, corner or edge, and its output two
 * samples late (h: its history); 0 when something does, nothing changed */
static inline __attribute__((always_inline)) int conv_fast(const conv_k_t *k, float *ph, float off, float *last,
                                                           float *h, int sloped_on, float *out, conv_out_t *o)
{
    float end = *ph + k->dphase, v0, v1, pw = k->pw, v, sloped, pulse;
    if (end >= 1.0f)
        return 0;
    v0 = k->vp * (*ph + off);
    v1 = k->vp * (end + off);
    if ((v0 < SHAPER_PEAK && v1 >= SHAPER_PEAK) || (v0 < SHAPER_END && v1 >= SHAPER_END) ||
        (pw > 0.0f && v0 < pw && v1 >= pw))
        return 0;
    if (*ph < 0.5f && end >= 0.5f) {
        o->fell = 1;
        o->fall_d = (end - 0.5f) / k->dphase;
    }
    *ph = end;
    v = minf(v1, RAMP_LIMIT);
    sloped = shaper(v) * 2.0f - 1.0f;
    pulse = (pw > 0.0f && v < pw ? 2.0f : 0.0f) - 2.0f * k->duty;
    *last = v;
    *out = h[0];
    h[0] = h[1];
    h[1] = h[2] + (pulse + (sloped_on ? sloped : 0.0f));
    h[2] = 0.0f;
    return 1;
}

/* a silent converter's output: its history runs on */
static inline __attribute__((always_inline)) float hist_run(float *h, float naive)
{
    float out = h[0];
    h[0] = h[1];
    h[1] = h[2] + naive;
    h[2] = 0.0f;
    return out;
}

void mx_cem_block(mx_cem_t *c, const mx_cem_ctl_t *in, const float *noise, float *out, uint32_t n)
{
    block_k_t K;
    uint32_t i;
    float lg, ln, cv_k = c->cv_k, t_lg = in->log_gain, t_ln = in->lin_gain, logv_at, logv;
    float a_ph, a_off, a_last, b_ph, b_last, ha[3], hb[3], s0, s1, s2, s3;
    float g_b, den, damp = c->damp, damp_inv = c->damp_inv, noise_gain = c->noise_gain;
    int a_run, b_run, sl_a = in->sloped_a, sl_b = in->sloped_b, noise_b = in->noise_b;

    conv_setup(&K.a, in->period_a, in->hold_a, in->rtct_a, in->ws_a, in->pw_a, c->inv_rate);
    if (noise_b)
        K.d_b = in->period_b > 0.0f && !in->hold_b ? c->inv_rate / in->period_b : 1.0f;
    else
        conv_setup(&K.b, in->period_b, in->hold_b, in->rtct_b, in->ws_b, in->pw_b, c->inv_rate);
    /* balance: a differential pair, 80 dB of the other converter at about +-2 V */
    K.g_a = 1.0f / (1.0f + mx_exp2f(-4.6f * 1.44269504f * in->balance));
    g_b = 1.0f - K.g_a;
    /* cutoff -0.5 V an octave, FM from converter A up to 2x */
    K.depth = clampf(in->mod * (1.0f / 4.5f), 0.0f, 1.1f) * 2.0f;
    K.fc0 = 974.0f * mx_exp2f(-in->freq * 2.0f);
    K.k = clampf(in->resonance, 0.0f, 5.0f);
    K.post = 1.0f + 0.25f * minf(K.k, 4.0f);
    /* Restore low-frequency gain lost to ladder feedback. Keep the resonant peak out of the boost. */
    const float g = clampf(1.45f * K.fc0 * c->inv_rate, .0001f, .55f);
    const float extra = in->res_comp * .705f * K.k / (1.f + .25f * K.k);
    den = 0.0f;
    if (K.depth == 0.0f) {
        ladder_setup(&K.lad, clampf(K.fc0, 5.0f, c->rate * 0.45f), c->inv_rate);
        den = 1.0f + K.k * K.lad.g4;
    }
    /* the converters that can take the short way: running, their ramp discharged each period */
    a_run = !K.a.off && !K.a.hold && K.a.dphase < 0.5f;
    b_run = !noise_b && !K.b.off && !K.b.hold && K.b.dphase < 0.5f;

    if (!c->init) {
        c->log_gain = t_lg;
        c->lin_gain = t_ln;
        c->init = 1;
    }
    lg = c->log_gain, ln = c->lin_gain, logv_at = c->logv_at, logv = c->logv;
    a_ph = c->a.phase, a_off = c->a.offset, a_last = c->a.last_ramp;
    b_ph = c->b.phase, b_last = c->b.last_ramp;
    ha[0] = c->hist_a[0], ha[1] = c->hist_a[1], ha[2] = c->hist_a[2];
    hb[0] = c->hist_b[0], hb[1] = c->hist_b[1], hb[2] = c->hist_b[2];
    s0 = c->s[0], s1 = c->s[1], s2 = c->s[2], s3 = c->s[3];

    for (i = 0; i < n; i++) {
        conv_out_t b = {0.0f, 0.0f, 0, 0.0f}, a = b;     /* (a: its edge unused) */
        float conv_a, conv_b, mix, x, y, lin;

        lg += (t_lg - lg) * cv_k;
        ln += (t_ln - ln) * cv_k;

        /* converter B first: with sync its timer acts on A */
        if (noise_b) {
            float d_b = K.d_b;
            if (d_b < 0.5f) {                 /* the timer runs on under the noise */
                float end = b_ph + d_b;
                if (b_ph < 0.5f && end >= 0.5f) {
                    b.fell = 1;
                    b.fall_d = (end - 0.5f) / d_b;
                }
                b_ph = end >= 1.0f ? end - 1.0f : end;
            }
            conv_b = hist_run(hb, 0.0f + (sl_b ? noise[i] * noise_gain : 0.0f));
        } else if (!(b_run && !c->b.held && conv_fast(&K.b, &b_ph, c->b.offset, &b_last, hb, sl_b, &conv_b, &b))) {
            if (K.b.off) {
                conv_b = hist_run(hb, 0.0f);
            } else {
                c->b.phase = b_ph, c->b.last_ramp = b_last;
                c->hist_b[0] = hb[0], c->hist_b[1] = hb[1], c->hist_b[2] = hb[2];
                conv_b = conv_b_slow(c, in, &K, &b);
                b_ph = c->b.phase, b_last = c->b.last_ramp;
                hb[0] = c->hist_b[0], hb[1] = c->hist_b[1], hb[2] = c->hist_b[2];
            }
        }

        if (!(a_run && !c->a.held && !(b.fell && in->sync) &&
              conv_fast(&K.a, &a_ph, a_off, &a_last, ha, sl_a, &conv_a, &a))) {
            if (K.a.off) {
                conv_a = hist_run(ha, 0.0f);
            } else {
                c->a.phase = a_ph, c->a.offset = a_off, c->a.last_ramp = a_last;
                c->hist_a[0] = ha[0], c->hist_a[1] = ha[1], c->hist_a[2] = ha[2];
                conv_a = conv_a_slow(c, in, &K, b);
                a_ph = c->a.phase, a_off = c->a.offset, a_last = c->a.last_ramp;
                ha[0] = c->hist_a[0], ha[1] = c->hist_a[1], ha[2] = c->hist_a[2];
            }
        }
        mix = conv_a * K.g_a + conv_b * g_b;

        x = mix * 0.5f + noise[i] * 1e-4f;
        if (K.depth != 0.0f) {                /* FM from converter A: the cutoff moves each sample */
            c->s[0] = s0, c->s[1] = s1, c->s[2] = s2, c->s[3] = s3;
            y = ladder_fm(c, &K, conv_a, x);
            s0 = c->s[0], s1 = c->s[1], s2 = c->s[2], s3 = c->s[3];
        } else {                              /* ladder() with its state in locals */
            float gg = K.lad.gg, inv = K.lad.inv, v;
            float s_sum = K.lad.g3 * s0 * inv + K.lad.g2 * s1 * inv + gg * s2 * inv + s3 * inv;
            x = tanh_fast((x - K.k * s_sum) / den);
            v = (x - s0) * gg, y = v + s0, s0 = y + v;
            s0 = atan_fast(s0 * damp) * damp_inv;
            x = y;
            v = (x - s1) * gg, y = v + s1, s1 = y + v, x = y;
            v = (x - s2) * gg, y = v + s2, s2 = y + v, x = y;
            v = (x - s3) * gg, y = v + s3, s3 = y + v;
        }
        y = y * 2.0f * K.post;

        if (lg != logv_at) {                  /* (a gain at rest keeps its value) */
            logv_at = lg;
            logv = log_vca(lg);
        }
        /* the linear VCA, shut below its 0.1 V threshold (the OS leaves VCA 2 a little open on some patches) */
        lin = clampf((ln - 0.1f) * (1.0f / (4.5f - 0.1f)), 0.0f, 1.1f);
        c->comp_low += g * (y - c->comp_low);
        c->comp_low2 += g * (c->comp_low - c->comp_low2);
        out[i] = (y + extra * c->comp_low2) * logv * lin;
    }

    c->log_gain = lg, c->lin_gain = ln, c->logv_at = logv_at, c->logv = logv;
    c->a.phase = a_ph, c->a.offset = a_off, c->a.last_ramp = a_last;
    c->b.phase = b_ph, c->b.last_ramp = b_last;
    if (a_run)
        c->a.duty = K.a.duty;
    if (b_run)
        c->b.duty = K.b.duty;
    c->hist_a[0] = ha[0], c->hist_a[1] = ha[1], c->hist_a[2] = ha[2];
    c->hist_b[0] = hb[0], c->hist_b[1] = hb[1], c->hist_b[2] = hb[2];
    c->s[0] = s0, c->s[1] = s1, c->s[2] = s2, c->s[3] = s3;
}
