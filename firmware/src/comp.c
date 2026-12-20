/* SPDX-License-Identifier: GPL-3.0-only */
/* COMP: a parallel (New York style) bus compressor. It takes the place of the chorus bus (fx.c fx_buses): each
 * track's CMP send is how much of that track goes into the compressor, and the compressed, made-up signal comes
 * back into the mix. So a send of zero is no compression, and a higher send is more of it; the compressor is
 * always there, as a channel of its own.
 *
 * THRESHOLD (0..127: -3 .. -45 dB below the bus's full scale) and RATIO (0..127: 2:1 .. 20:1), a peak follower
 * (attack ~5 ms, release ~120 ms), the gain worked out once a block and ramped over it, a make-up gain that
 * rises as the threshold falls. Integer only: log2 and exp2 from small tables, no float, no divide per sample.
 *
 * comp_block(): in (the send, the bus's scale: +-65536 is full scale), out (mono, to both channels). Host test:
 * tests/comp_test.c. */
#include <stdint.h>

#define COMP_FS 65536                   /* the bus's full scale */
#define COMP_L0 (16 << 8)               /* log2(COMP_FS) in Q8 */
#define COMP_ATT 148                    /* Q15 coefficients at 44.1 kHz: 5 ms ... */
#define COMP_REL 6                      /* ... and 120 ms */

typedef struct {
    int32_t env;                        /* the follower, Q8 of the bus's scale */
    int32_t gain;                       /* the gain at the end of the last block, Q15 (32768 = 1) */
} comp_t;

/* log2(1 + k/32), k = 0..32, in Q8 */
static const uint16_t CP_LOG[33] = {0, 11, 22, 33, 44, 54, 63, 73, 82, 92, 100, 109, 118, 126, 134, 142, 150, 157, 165, 172, 179, 186, 193, 200, 207, 213, 220, 226, 232, 238, 244, 250, 256};
/* 2^(k/32) - 1, k = 0..32, in Q15 */
static const uint16_t CP_EXP[33] = {0, 718, 1451, 2200, 2966, 3748, 4548, 5365, 6200, 7053, 7925, 8816, 9727, 10657, 11608, 12580, 13573, 14588, 15625, 16684, 17767, 18874, 20005, 21160, 22341, 23548, 24781, 26041, 27329, 28645, 29989, 31364, 32768};

/* log2 of x (> 0) in Q8: the integer part from the leading bit, the fraction from the 10 bits under it */
static int32_t cp_log2(uint32_t x)
{
    int32_t p = 31 - __builtin_clz(x);
    uint32_t nx = p >= 10 ? x >> (p - 10) : x << (10 - p), m = (nx >> 5) & 31u, r = nx & 31u;
    return (p << 8) + (int32_t)CP_LOG[m] + (((int32_t)CP_LOG[m + 1u] - (int32_t)CP_LOG[m]) * (int32_t)r >> 5);
}

/* 2^(v / 256) in Q15 for v <= 0 (and a little above: up to +24 dB of make-up), v in Q8 */
static uint32_t cp_exp2(int32_t v)
{
    int32_t ip = v >> 8, fp = v & 255;              /* floor, fraction (0..255) */
    uint32_t k = (uint32_t)fp >> 3, r = (uint32_t)fp & 7u, e0 = 32768u + CP_EXP[k], e1 = 32768u + CP_EXP[k + 1u];
    uint32_t m = e0 + (((e1 - e0) * r) >> 3);        /* 1 .. 2 in Q15 */
    return ip >= 0 ? (ip > 8 ? 0x7FFFFFFFu : m << ip) : (-ip >= 31 ? 0u : m >> -ip);
}

/* the threshold, in Q8 log2 units under full scale (thr 0..127: -3 .. -45 dB; 1 dB = 42.5 units) */
static int32_t comp_thr_q8(int32_t thr)
{
    return -((3 * 4252 + thr * 42 * 4252 / 127) / 100);
}
/* the slope (1 - 1 / ratio) in Q15, ratio 2:1 .. 20:1 */
static int32_t comp_slope_q15(int32_t rat)
{
    return 32768 - (int32_t)(32768 * 127 / (254 + 18 * rat));
}

/* one block: the send in, the compressed bus out (the same for both channels). thr, rat: 0..127 */
static void comp_block(comp_t *c, const int32_t *in, int32_t *out, uint32_t n, int32_t thr, int32_t rat)
{
    uint32_t i;
    int32_t lt = comp_thr_q8(thr), slope = comp_slope_q15(rat), mk, lv, over, red, g1, g0 = c->gain, env = c->env;
    mk = (-lt * 6) / 10;                              /* make-up: 60 % of the threshold's depth */
    if (mk > 18 * 4252 / 100)
        mk = 18 * 4252 / 100;                         /* at most 18 dB */
    for (i = 0; i < n; i++) {
        int32_t a = in[i] < 0 ? -in[i] : in[i], d;
        if (a > COMP_FS * 4)
            a = COMP_FS * 4;
        a <<= 8;
        d = a - env;
        env += (int32_t)(((int64_t)d * (d > 0 ? COMP_ATT : COMP_REL)) >> 15);
        if (env < 0)
            env = 0;
    }
    c->env = env;
    lv = env > 256 ? cp_log2((uint32_t)env) - 8 * 256 - COMP_L0 : -(30 << 8);   /* env is x 256: level re full scale, Q8 */
    over = lv - lt;
    red = over > 0 ? (int32_t)(((int64_t)over * slope) >> 15) : 0;
    g1 = (int32_t)cp_exp2(mk - red);                 /* Q15 gain, make-up in, reduction out */
    if (g1 > 32768 * 8)
        g1 = 32768 * 8;
    for (i = 0; i < n; i++) {
        int32_t g = g0 + (int32_t)(((int64_t)(g1 - g0) * (int32_t)(i + 1u)) / (int32_t)n);
        out[i] = (int32_t)(((int64_t)in[i] * g) >> 15);
    }
    c->gain = g1;
}
