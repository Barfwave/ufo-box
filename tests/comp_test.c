/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test for firmware/src/comp.c: log2 / exp2 against libm, a steady tone above and below the threshold,
 * the ratio, attack and release, silence in, no overflow on a full-scale burst. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "../firmware/src/comp.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

/* a sine of amplitude amp (bus scale), run for secs, the last block's gain in dB */
static double run_tone(comp_t *c, double amp, double secs, int thr, int rat, double *peak_out)
{
    int32_t in[32], out[32];
    uint32_t blocks = (uint32_t)(secs * 44100 / 32), b, i, t = 0;
    double db = 0, pk = 0;
    for (b = 0; b < blocks; b++) {
        double mi = 0, mo = 0;
        for (i = 0; i < 32; i++, t++)
            in[i] = (int32_t)lrint(amp * sin(2 * M_PI * 220 * t / 44100.0));
        comp_block(c, in, out, 32, thr, rat);
        for (i = 0; i < 32; i++) {
            double a = fabs((double)in[i]), o = fabs((double)out[i]);
            if (a > mi) mi = a;
            if (o > mo) mo = o;
        }
        if (mi > 100)
            db = 20 * log10(mo / mi);
        if (mo > pk) pk = mo;
    }
    if (peak_out) *peak_out = pk;
    return db;
}

int main(void)
{
    uint32_t x;
    double maxerr = 0;
    int thr, rat;
    /* 1. log2 and exp2 */
    for (x = 1; x < 4000000u; x = x + 1u + x / 37u) {
        double e = fabs((double)cp_log2(x) / 256.0 - log2((double)x));
        if (e > maxerr) maxerr = e;
    }
    CHECK(maxerr < 0.01, "log2 error %.4f octaves", maxerr);
    maxerr = 0;
    for (thr = -8 * 256; thr <= 3 * 256; thr += 7) {
        double want = 32768.0 * pow(2.0, thr / 256.0), got = (double)cp_exp2(thr), e = fabs(got - want) / (want + 1);
        if (want > 2000 && e > maxerr) maxerr = e;
    }
    CHECK(maxerr < 0.002, "exp2 relative error %.4f", maxerr);
    /* 2. a tone well under the threshold only gets the make-up; well over it, it is held down by the ratio */
    {
        comp_t c = {0, 32768};
        double lo, hi1, hi2, mk;
        thr = 64; rat = 127;                                          /* threshold -24 dB, 20:1 */
        mk = run_tone(&c, 65536 * 0.003, 1.0, thr, rat, 0);           /* -50 dB: far under */
        printf("threshold %d (%.1f dB), ratio %d: gain %.1f dB far under the threshold\n", thr, -3 - thr * 42.0 / 127.0, rat, mk);
        CHECK(mk > 8.0 && mk < 20.0, "make-up %.1f dB", mk);
        lo = run_tone(&c, 65536 * 0.5, 1.0, thr, rat, 0);             /* -6 dB: 18 over */
        hi1 = run_tone(&c, 65536 * 1.0, 1.0, thr, rat, 0);            /* 0 dB: 24 over */
        printf("gain %.1f dB at -6 dB in, %.1f dB at 0 dB in\n", lo, hi1);
        CHECK(lo < mk - 5.0, "no gain reduction over the threshold (%.1f vs %.1f)", lo, mk);
        CHECK(hi1 < lo, "a louder tone is not turned down more (%.1f vs %.1f)", hi1, lo);
        /* output level grows slower than input: 6 dB more in gives well under 6 dB more out */
        CHECK((hi1 + 6.0) - lo < 2.0, "the output grows %.1f dB for 6 dB in", (hi1 + 6.0) - lo);
        (void)hi2;
    }
    /* 3. the ratio: a lower ratio reduces less */
    {
        comp_t a = {0, 32768}, b = {0, 32768};
        double ga = run_tone(&a, 65536 * 0.7, 1.0, 64, 0, 0), gb = run_tone(&b, 65536 * 0.7, 1.0, 64, 127, 0);
        printf("2:1 gain %.1f dB, 20:1 gain %.1f dB\n", ga, gb);
        CHECK(ga > gb, "2:1 reduces more than 20:1");
    }
    /* 4. the threshold: a lower threshold reduces more and lifts quiet parts more */
    {
        comp_t a = {0, 32768}, b = {0, 32768};
        double ga = run_tone(&a, 65536 * 0.003, 1.0, 20, 64, 0), gb = run_tone(&b, 65536 * 0.003, 1.0, 100, 64, 0);
        printf("quiet tone: threshold 20 -> %.1f dB, threshold 100 -> %.1f dB\n", ga, gb);
        CHECK(gb > ga, "a lower threshold lifts the quiet part more");
    }
    /* 5. silence and overflow */
    {
        comp_t c = {0, 32768};
        int32_t in[32] = {0}, out[32];
        double pk;
        uint32_t i;
        comp_block(&c, in, out, 32, 64, 127);
        for (i = 0; i < 32; i++)
            CHECK(out[i] == 0, "silence is not silent");
        run_tone(&c, 65536.0 * 4, 0.5, 127, 127, &pk);
        CHECK(pk < 65536.0 * 4 * 8, "overflow-sized output %.0f", pk);
    }
    /* 6. attack and release: a burst after quiet is caught within tens of ms and let go in 100s of ms */
    {
        comp_t c = {0, 32768};
        double g0 = run_tone(&c, 65536 * 0.02, 0.5, 64, 127, 0), g1 = run_tone(&c, 65536 * 0.9, 0.02, 64, 127, 0);
        double g2 = run_tone(&c, 65536 * 0.9, 0.5, 64, 127, 0), g3 = run_tone(&c, 65536 * 0.02, 0.05, 64, 127, 0);
        double g4 = run_tone(&c, 65536 * 0.02, 1.0, 64, 127, 0);
        printf("quiet %.1f dB; burst after 20 ms %.1f, settled %.1f; 50 ms after it ends %.1f, 1 s after %.1f\n", g0, g1, g2, g3, g4);
        CHECK(g2 < g0 - 8.0, "the burst is not compressed");
        CHECK(g1 > g2 - 0.1, "the attack is not gradual");
        CHECK(g4 > g3 - 0.1 && g4 > g2 + 5.0, "the release does not recover");
    }
    printf("comp: %s\n", fails ? "FAILED" : "PASS");
    return fails != 0;
}
