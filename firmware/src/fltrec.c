/* SPDX-License-Identifier: GPL-3.0-only */
/* BARFBEAT: FILTER RECORDING. On the FX page, with REC on and the transport playing, turning KNOB 4 (the selected
 * track's FILT) writes its value against the loop position (16ths, the same loop as the FX takes) and plays it back
 * every pass: a swell you record once comes round again. A slot with nothing in it leaves the filter where it is.
 * Turning the knob again takes over at once (a live move wins) and overwrites the slots it passes. FX + OCT- undoes
 * the last pass of moves (FX + OCT+ brings it back), both OCT clear all. Nothing is saved with the project. */
#define FLT_N 128u                       /* slots: 8 bars of 16ths */
#define FLT_NONE (-128)
static int8_t flt_a[NTRK][FLT_N];        /* the recorded value per 16th (FLT_NONE: nothing) */
static int8_t flt_b[NTRK][FLT_N];        /* the pass before (undo / redo swap the two) */
static uint8_t flt_init;
static int16_t flt_last[NTRK];           /* the slot last written (-1: a new pass starts) */
static uint32_t flt_touch_ms[NTRK];      /* when the knob last moved */
static void flt_clear(void)
{
    memset(flt_a, 0x80, sizeof flt_a);
    memset(flt_b, 0x80, sizeof flt_b);
    memset(flt_last, 0xFF, sizeof flt_last);
    flt_init = 1;
}
static void flt_clear_t(uint32_t ti)         /* one track's moves */
{
    if (!flt_init)
        flt_clear();
    if (ti < NTRK) {
        memset(flt_a[ti], 0x80, FLT_N);
        memset(flt_b[ti], 0x80, FLT_N);
        flt_last[ti] = -1;
    }
}
static void flt_swap_t(uint32_t ti)          /* undo / redo one track's last pass */
{
    uint32_t j;
    if (!flt_init)
        flt_clear();
    if (ti < NTRK)
        for (j = 0; j < FLT_N; j++) {
            int8_t x = flt_a[ti][j];
            flt_a[ti][j] = flt_b[ti][j];
            flt_b[ti][j] = x;
        }
}
static void flt_swap(void)
{
    uint32_t i, j;
    if (!flt_init)
        flt_clear();
    for (i = 0; i < NTRK; i++)
        for (j = 0; j < FLT_N; j++) {
            int8_t x = flt_a[i][j];
            flt_a[i][j] = flt_b[i][j];
            flt_b[i][j] = x;
        }
}
/* the knob moved (ui_layers.c): called with the track's new FILT while recording */
static void flt_touch(uint32_t ti, int32_t v, uint32_t pos)
{
    uint32_t p, lim = fxr_len16 > FLT_N ? FLT_N : (fxr_len16 ? fxr_len16 : 16u);
    if (!flt_init)
        flt_clear();
    if (ti >= NTRK)
        return;
    if (fm1_ms - flt_touch_ms[ti] > 1500u || flt_last[ti] < 0) {      /* a new pass of moves: keep the old one for undo */
        memcpy(flt_b[ti], flt_a[ti], FLT_N);
        flt_last[ti] = -1;
    }
    flt_touch_ms[ti] = fm1_ms | 1u;
    p = pos % lim;
    if (flt_last[ti] >= 0) {                                          /* fill the 16ths between (the swell is a ramp) */
        uint32_t q = (uint32_t)flt_last[ti];
        int32_t v0 = flt_a[ti][q];
        uint32_t n = (p + lim - q) % lim, i;
        if (n > 1u && n < lim / 2u && v0 != FLT_NONE)
            for (i = 1; i < n; i++)
                flt_a[ti][(q + i) % lim] = (int8_t)(v0 + (v - v0) * (int32_t)i / (int32_t)n);
    }
    flt_a[ti][p] = (int8_t)v;
    flt_last[ti] = (int16_t)p;
}
/* once a 16th: the replay (a knob moved in the last 0.6 s wins) */
static void flt_service(uint32_t pos)
{
    uint32_t ti, lim = fxr_len16 > FLT_N ? FLT_N : (fxr_len16 ? fxr_len16 : 16u);
    if (!flt_init)
        return;
    for (ti = 0; ti < NTRK; ti++) {
        int8_t v = flt_a[ti][pos % lim];
        if (v != FLT_NONE && fm1_ms - flt_touch_ms[ti] > 600u)
            trk[ti].p[P_TFLT] = v;
    }
}
