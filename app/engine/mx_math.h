/* Copyright (c) 2026 Conte Audio Lab */
/* Single-precision maths for the engine and the screens, with no libm: the FM-1's firmware links none, and the
 * host builds use these too, so both compute the same samples (build with -ffp-contract=off, as the device has no
 * fused multiply-add). tests/test_engine.c checks each against libm.
 *
 *   mx_exp2f  rel 2e-7 on [-60, 60]       mx_log2f  abs 2e-6 (x > 0, normal)
 *   mx_sinf / mx_cosf  abs 2e-7 on [-50, 50]     mx_tanf  rel 1e-6 on [0, 1.45]     mx_sqrtf  rel 2e-7 */
#pragma once
#include <stdint.h>

typedef union {
    float f;
    uint32_t u;
} mx_bits_t;

static inline float mx_fabsf(float x)
{
    mx_bits_t b;
    b.f = x;
    b.u &= 0x7FFFFFFFu;
    return b.f;
}

static inline int mx_roundi(float x) { return (int)(x < 0.0f ? x - 0.5f : x + 0.5f); }

static inline float mx_exp2f(float x)
{
    mx_bits_t s;
    float f, p;
    int n;
    if (x > 126.0f)
        x = 126.0f;
    if (x < -126.0f)
        x = -126.0f;
    n = mx_roundi(x);
    f = (x - (float)n) * 0.69314718f;              /* e^f, |f| <= 0.347: Taylor to degree 7 */
    p = 1.0f + f * (1.0f + f * (0.5f + f * (1.0f / 6 + f * (1.0f / 24 + f * (1.0f / 120 + f * (1.0f / 720 + f * (1.0f / 5040)))))));
    s.u = (uint32_t)(n + 127) << 23;
    return p * s.f;
}

static inline float mx_log2f(float x)              /* x > 0 */
{
    mx_bits_t b;
    float m, t, t2;
    int e;
    b.f = x;
    e = (int)((b.u >> 23) & 0xFF) - 127;
    b.u = (b.u & 0x007FFFFFu) | 0x3F800000u;       /* m in [1, 2) */
    m = b.f;
    if (m > 1.41421356f) {                         /* to [0.707, 1.414]: |t| <= 0.172 */
        m *= 0.5f;
        e++;
    }
    t = (m - 1.0f) / (m + 1.0f);                   /* ln m = 2 atanh t */
    t2 = t * t;
    return (float)e + 2.0f * t * (1.0f + t2 * (1.0f / 3 + t2 * (1.0f / 5 + t2 * (1.0f / 7 + t2 * (1.0f / 9))))) * 1.44269504f;
}

static inline float mx_sinf(float x)
{
    const float two_pi = 6.28318531f, pi = 3.14159265f;
    float x2;
    x -= two_pi * (float)mx_roundi(x * (1.0f / 6.28318531f));   /* [-pi, pi] */
    if (x > pi * 0.5f)
        x = pi - x;
    else if (x < -pi * 0.5f)
        x = -pi - x;
    x2 = x * x;                                    /* Taylor to degree 11 on [-pi/2, pi/2] */
    return x * (1.0f - x2 * (1.0f / 6 - x2 * (1.0f / 120 - x2 * (1.0f / 5040 - x2 * (1.0f / 362880 - x2 * (1.0f / 39916800))))));
}

static inline float mx_cosf(float x) { return mx_sinf(x + 1.57079633f); }

static inline float mx_tanf(float x) { return mx_sinf(x) / mx_cosf(x); }

static inline float mx_sqrtf(float x)
{
    mx_bits_t b;
    float y;
    int i;
    if (x <= 0.0f)
        return 0.0f;
    b.f = x;
    b.u = (b.u >> 1) + 0x1FC00000u;                 /* a first guess from the exponent */
    y = b.f;
    for (i = 0; i < 4; i++)
        y = 0.5f * (y + x / y);
    return y;
}

static inline float mx_powf(float base, float e) { return mx_exp2f(e * mx_log2f(base)); }
static inline float mx_log10f(float x) { return mx_log2f(x) * 0.30103f; }
static inline float mx_logf(float x) { return mx_log2f(x) * 0.69314718f; }
