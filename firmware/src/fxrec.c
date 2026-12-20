/* SPDX-License-Identifier: GPL-3.0-only */
/* BARFBEAT: FX RECORDING. With REC on and the transport playing, the punch-in FX you hold are written down against the
 * loop position (in 16ths) as a "take" (one hold gesture: from the first key down to the last key up) and played back
 * every pass. The newest take wins where two overlap. FX + OCT- undoes the newest take, FX + OCT+ brings it back; both
 * wait for the next bar line (two presses before it: two takes). FX + both OCT clears all. A new take after an undo
 * drops what was undone. History is capped (FXR_TAKES). Pure bookkeeping: no audio, no UI (the host test drives it). */
#ifndef FXREC_C
#define FXREC_C
#define FXR_N 96u                     /* events kept */
#define FXR_TAKES 8u                  /* takes kept */
typedef struct { uint16_t pos; int8_t a, b; uint8_t take; } fxr_ev_t;   /* at pos: the first and second effect (-1 none) */
typedef struct {
    fxr_ev_t ev[FXR_N];
    uint8_t n;                        /* events used */
    uint8_t next;                     /* the next take number */
    uint8_t cur;                      /* the take being recorded (0: none) */
    uint8_t off[256];                 /* 1: the take is undone */
    int8_t pend;                      /* undo (-) / redo (+) presses waiting for the bar line */
} fxr_t;
static fxr_t fxr_s[2] = {{.next = 1}, {.next = 1}};     /* BARFBEAT: a recording a drum channel (0 BEAT, 1 PERCUSSION) */
static uint16_t fxr_len16 = 16;       /* the loop in 16ths (the drummer's pattern length) */
#define FXR(ch) fxr_t *F = &fxr_s[(ch) & 1u]

static void fxr_clear(uint32_t ch)
{
    FXR(ch);
    F->n = 0; F->cur = 0; F->pend = 0; F->next = 1;
    memset(F->off, 0, sizeof F->off);
}
static void fxr_drop_take(fxr_t *F, uint8_t t)  /* remove a take's events */
{
    uint32_t i, o = 0;
    for (i = 0; i < F->n; i++)
        if (F->ev[i].take != t)
            F->ev[o++] = F->ev[i];
    F->n = (uint8_t)o;
}
static uint32_t fxr_takes(fxr_t *F)       /* how many takes exist */
{
    uint32_t i, c = 0;
    uint8_t last = 0;
    for (i = 0; i < F->n; i++)
        if (F->ev[i].take != last) {
            last = F->ev[i].take;
            c++;
        }
    return c;
}
static uint8_t fxr_oldest(fxr_t *F)
{
    uint32_t i;
    uint8_t m = 255;
    for (i = 0; i < F->n; i++)
        if (F->ev[i].take < m)
            m = F->ev[i].take;
    return m;
}
/* a gesture begins (the first key down while recording): a new take; the undone ones are dropped (redo is gone) */
static void fxr_begin(uint32_t ch)
{
    FXR(ch);
    uint32_t i;
    for (i = 0; i < F->n;) {
        if (F->off[F->ev[i].take]) {
            uint8_t t = F->ev[i].take;
            fxr_drop_take(F, t);
            F->off[t] = 0;
            i = 0;
        } else {
            i++;
        }
    }
    while (fxr_takes(F) >= FXR_TAKES || F->n + 2u > FXR_N) {     /* capped: the oldest take goes */
        if (!F->n)
            break;
        fxr_drop_take(F, fxr_oldest(F));
    }
    F->pend = 0;
    F->cur = F->next++;
    if (!F->next)
        F->next = 1;
}
/* the effects held at pos changed (a, b; -1 none) */
static void fxr_rec(uint32_t ch, uint32_t pos, int32_t a, int32_t b)
{
    FXR(ch);
    if (!F->cur || F->n >= FXR_N)
        return;
    F->ev[F->n].pos = (uint16_t)pos;
    F->ev[F->n].a = (int8_t)a;
    F->ev[F->n].b = (int8_t)b;
    F->ev[F->n].take = F->cur;
    F->n++;
}
static void fxr_end(uint32_t ch, uint32_t pos) { FXR(ch); fxr_rec(ch, pos, -1, -1); F->cur = 0; }
/* what the takes ask for at pos: the newest enabled take that has an effect there decides each of the two */
static void fxr_at(uint32_t ch, uint32_t pos, int32_t *a, int32_t *b)
{
    FXR(ch);
    uint32_t i;
    int32_t best_a = -1, best_b = -1;
    uint8_t ta = 0, tb = 0;
    *a = *b = -1;
    for (i = 0; i < F->n; i++) {                         /* per take: the last event at or before pos */
        uint8_t t = F->ev[i].take;
        uint32_t j;
        int32_t sa = -1, sb = -1;
        uint32_t bestpos = 0;
        int seen = 0;
        if (F->off[t] || t == F->cur || (i && F->ev[i - 1u].take == t))
            continue;                                       /* (once per take, at its first event; not the one recording) */
        for (j = i; j < F->n; j++)
            if (F->ev[j].take == t && F->ev[j].pos <= pos && (!seen || F->ev[j].pos >= bestpos)) {
                seen = 1;
                bestpos = F->ev[j].pos;
                sa = F->ev[j].a;
                sb = F->ev[j].b;
            }
        if (sa >= 0 && t >= ta) { best_a = sa; ta = t; }
        if (sb >= 0 && t >= tb) { best_b = sb; tb = t; }
    }
    *a = best_a;
    *b = best_b;
}
static void fxr_undo(uint32_t ch) { FXR(ch); if (F->pend > -8) F->pend--; }
static void fxr_redo(uint32_t ch) { FXR(ch); if (F->pend < 8) F->pend++; }
/* the bar line: the waiting undo / redo presses take effect */
static void fxr_bar(uint32_t ch)
{
    FXR(ch);
    while (F->pend < 0) {
        uint32_t i;
        uint8_t m = 0;
        for (i = 0; i < F->n; i++)                       /* the newest take still on */
            if (!F->off[F->ev[i].take] && F->ev[i].take > m)
                m = F->ev[i].take;
        if (m)
            F->off[m] = 1;
        F->pend++;
    }
    while (F->pend > 0) {
        uint32_t i;
        uint8_t m = 255;
        for (i = 0; i < F->n; i++)                       /* the take undone last = the lowest number among the undone */
            if (F->off[F->ev[i].take] && F->ev[i].take < m)
                m = F->ev[i].take;
        if (m != 255)
            F->off[m] = 0;
        F->pend--;
    }
}
#endif
