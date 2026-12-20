/* SPDX-License-Identifier: GPL-3.0-only */
/* DRUMMER: believable, loopable grooves for a guitar / synth jam.
 *
 * Hand-written grooves are the core; the "generative" part only does what a drummer does: it adds layers as
 * COMPLEXITY rises, plays softer or harder with INTENSITY, drops or adds ghost notes with a seed (so a loop
 * does not repeat note for note, while kick and snare stay where the groove puts them), and plays a FILL at
 * the end of the phrase (small: the last beat; big: the last half bar) with a crash on the next downbeat.
 *
 * FEEL (HALF / NORMAL / 3:2 / DOUBLE) changes only the step rate of the pattern. The clock to the amp never
 * changes. The pattern is made to span whole bars at every feel (dm_feel_len), so a loop recorded on the amp
 * keeps landing on the bar.
 *
 * Pure C: no dependence on the rest of the firmware. dm_generate() fills dm_out_t (a lane mask and a level
 * per lane for each step); the sequencer glue turns that into the drum track's dstep_t (dstep_set). Host
 * test: tests/drummer_test.c. Lane numbers are drums.c's (0 KICK .. 15 COWBELL). */
#include <stdint.h>
#if defined(__has_include)
#if __has_include(<string.h>)
#include <string.h>        /* (the host tests; the firmware has libc.c and no header) */
#endif
#endif

#define DM_STEPS 64u                    /* NSTEP */
#define DM_LANES 16u
#define DM_NSTYLE 10u
/* levels, as core.h LV_* */
enum { DM_NORM, DM_GHOST, DM_SOFT, DM_HARD };
/* part toggles */
#define DM_P_KICK 1u                    /* lanes 0, 1 */
#define DM_P_SNARE 2u                   /* 2, 3, 7, 8 */
#define DM_P_HATS 4u                    /* 4, 5, 6 */
#define DM_P_PERC 8u                    /* 13, 14, 15 (shaker, conga, bell) */
#define DM_P_TOMS 32u                   /* 9, 10 (toms) */
#define DM_P_CYMB 16u                   /* 11, 12 (crash, ride) */
#define DM_P_ALL 63u
enum { DM_FEEL_HALF, DM_FEEL_NORMAL, DM_FEEL_32, DM_FEEL_DOUBLE, DM_NFEEL };   /* stepping order */
enum { DM_FILL_NONE, DM_FILL_SMALL, DM_FILL_BIG };
enum { DM_L_KICK = 0, DM_L_SNARE = 2, DM_L_CLAP = 3, DM_L_HAT = 4, DM_L_OPEN = 5, DM_L_RIM = 7,
       DM_L_LTOM = 9, DM_L_HTOM = 10, DM_L_CRASH = 11, DM_L_RIDE = 12, DM_L_SHAKE = 13, DM_L_CONGA = 14 };

typedef struct {
    uint8_t style;                      /* 0 .. DM_NSTYLE - 1 */
    uint8_t complexity;                 /* 0 .. 15: simple .. busy */
    uint8_t intensity;                  /* 0 .. 15: soft .. loud */
    uint8_t feel;                       /* DM_FEEL_* */
    uint8_t parts;                      /* DM_P_* mask of the parts that play */
    uint8_t variation;                  /* 0: main groove, 1: the alternate (bars swapped, a tier busier) */
    uint8_t fill;                       /* DM_FILL_*: a fill at the end of the pattern */
    uint8_t crash_in;                   /* a crash on step 0 (the downbeat after a fill) */
    uint16_t seed;                      /* the ghost notes' dice */
    /* the drummer's detail settings and the kick and snare switch (BARFBEAT): the zero of each is the plain drummer */
    uint8_t ks;                         /* kick and snare feel (the hats keep the rate): 0 / 2 normal, 1 HALF, 3 3:2, 4 DOUBLE (DM_FEEL_* + 1), 5 QUARTER, 6 FOUR ON THE FLOOR, 7 BACKBEAT 1+3, 8 SHUFFLE, 9 HALF-TIME SHUFFLE, 10 PUSH, 11 DRAG */
    uint8_t swing;                      /* 0 = the style's own swing, else 50..75 (%) */
    uint8_t ghost;                      /* 0 normal, 1 none, 2 all of them */
    uint8_t hat;                        /* 0 normal, 1 closed hats only, 2 more open hats */
    uint8_t human;                      /* 0 on the grid, 1 slightly loose, 2 loose (each step nudged, the same every pass) */
    int8_t push;                        /* -2 .. 2: the percussion ahead (+) of or behind (-) the kit (feel) */
} dm_cfg_t;

typedef struct {
    uint16_t mask;                      /* lane bit per sounding lane */
    uint8_t lvl[DM_LANES];              /* DM_* per lane (only where the mask bit is set) */
} dm_step_t;

typedef struct {
    uint8_t len;                        /* steps in the pattern (a whole number of bars at this feel) */
    uint8_t div;                        /* N_SDIV index (params.c): 0 1/4, 1 1/8, 2 1/16, 3 1/32, 4 8T, 5 16T */
    uint8_t swing;                      /* the style's P_SSWING, 0..100 */
    dm_step_t step[DM_STEPS];
    int8_t micro[DM_STEPS];             /* each step's nudge (core.h MICRO_*), the humanize */
    int8_t pmicro[DM_STEPS];            /* the percussion track's nudge: humanize plus the push */
} dm_out_t;

/* ---- the grooves: a layer is one lane's two bars; '.' rest, 'g' ghost, 'o' normal, 'X' accent.
 * tier 0 is the groove, tiers 1..3 are added as COMPLEXITY rises (0..3: tier 0, 4..7: 1, 8..11: 2, 12..15: 3) */
typedef struct {
    uint8_t lane, tier;
    const char *pat;                    /* 2 bars: 2 * steps a bar characters */
} dm_layer_t;
#define B(a, b) a b
typedef struct {
    const char *name;
    uint8_t spb;                        /* steps a bar: 16 (1/16 grid) or 8 (1/8 grid) */
    uint8_t div;                        /* the grid's N_SDIV index */
    uint8_t swing;
    uint8_t nl;
    const dm_layer_t *layer;
} dm_style_t;

static const dm_layer_t DM_ROCK[] = {
    {0, 0, B("X.......o.o.....", "X.....o.o.......")},
    {2, 0, B("....X.......X...", "....X.......X...")},
    {4, 0, B("o.o.o.o.o.o.o.o.", "o.o.o.o.o.o.o.o.")},
    {2, 1, B(".......g..g.....", ".....g.....g....")},
    {5, 1, B("..............o.", "..............o.")},
    {4, 2, B(".g.g.g.g.g.g.g.g", ".g.g.g.g.g.g.g.g")},
    {0, 2, B(".......o........", "..............o.")},
    {5, 2, B("......o.........", "......o.......o.")},
    {11, 3, B("X...............", "................")},
    {7, 3, B("..g...g...g...g.", "..g...g...g...g.")},
};
static const dm_layer_t DM_BLUES[] = {                       /* 1/8 grid, swung: a shuffle */
    {0, 0, B("X...X...", "X...X...")},
    {2, 0, B("..X...X.", "..X...X.")},
    {4, 0, B("ogogogog", "ogogogog")},
    {0, 1, B("...o....", "...o..o.")},
    {5, 1, B("......o.", "......o.")},
    {2, 2, B(".....g..", ".g...g..")},
    {11, 3, B("X.......", "........")},
    {9, 3, B("........", "......g.")},
};
static const dm_layer_t DM_FUNK[] = {
    {0, 0, B("X.....o...o.....", "X.....o.......o.")},
    {2, 0, B("....X.......X...", "....X.......X...")},
    {4, 0, B("o.o.o.o.o.o.o.o.", "o.o.o.o.o.o.o.o.")},
    {4, 1, B(".g.g.g.g.g.g.g.g", ".g.g.g.g.g.g.g.g")},
    {2, 1, B(".....g.g.g..g.g.", ".g...g.g...g..g.")},
    {5, 2, B("......o.......o.", "..o.......o.....")},
    {0, 2, B(".......o..o.....", "..o....o........")},
    {7, 3, B("............g...", "..........g.g...")},
    {11, 3, B("X...............", "................")},
};
static const dm_layer_t DM_POP[] = {                          /* four on the floor, off-beat open hats */
    {0, 0, B("X...X...X...X...", "X...X...X...X...")},
    {2, 0, B("....X.......X...", "....X.......X...")},
    {5, 0, B("..o...o...o...o.", "..o...o...o...o.")},
    {4, 1, B("o.o.o.o.o.o.o.o.", "o.o.o.o.o.o.o.o.")},
    {3, 1, B("....o.......o...", "....o.......o...")},
    {4, 2, B(".g.g.g.g.g.g.g.g", ".g.g.g.g.g.g.g.g")},
    {13, 2, B("o.g.o.g.o.g.o.g.", "o.g.o.g.o.g.o.g.")},
    {11, 3, B("X...............", "................")},
    {10, 3, B("................", "............g.g.")},
};
static const dm_layer_t DM_REGGAE[] = {                       /* one drop: the weight on beat three */
    {0, 0, B("........X.......", "........X.......")},
    {7, 0, B("........X.......", "........X.......")},
    {4, 0, B("o.o.o.o.o.o.o.o.", "o.o.o.o.o.o.o.o.")},
    {5, 1, B("......o.......o.", "......o.......o.")},
    {4, 2, B(".g.g.g.g.g.g.g.g", ".g.g.g.g.g.g.g.g")},
    {13, 2, B("g.g.g.g.g.g.g.g.", "g.g.g.g.g.g.g.g.")},
    {0, 2, B("..............o.", "........X.....o.")},
    {14, 3, B("....o.......o...", "....o..o....o...")},
};
static const dm_layer_t DM_HIPHOP[] = {                       /* boom bap, swung sixteenths */
    {0, 0, B("X.....o...o.....", "X.........o...o.")},
    {2, 0, B("....X.......X...", "....X.......X...")},
    {4, 0, B("o.o.o.o.o.o.o.o.", "o.o.o.o.o.o.o.o.")},
    {4, 1, B(".g.g.g.g.g.g.g.g", ".g.g.g.g.g.g.g.g")},
    {2, 1, B("...........g....", ".......g.......g")},
    {5, 2, B("..............o.", "......o.......o.")},
    {0, 2, B("..o.............", "..........o.....")},
    {7, 3, B("..........g.....", ".....g..........")},
    {11, 3, B("X...............", "................")},
};
static const dm_layer_t DM_HALF[] = {                         /* half time: the snare on three */
    {0, 0, B("X.......X.......", "X.......X...o...")},
    {2, 0, B("........X.......", "........X.......")},
    {4, 0, B("o.o.o.o.o.o.o.o.", "o.o.o.o.o.o.o.o.")},
    {2, 1, B("..............g.", "......g.......g.")},
    {5, 2, B("..o...........o.", "..o.............")},
    {0, 2, B("..........o.....", "..o...o.........")},
    {4, 2, B(".g.g.g.g.g.g.g.g", ".g.g.g.g.g.g.g.g")},
    {11, 3, B("X...............", "................")},
};
static const dm_layer_t DM_BREAK[] = {                        /* a chopped, funky break: the kick pushes around the snare */
    {0, 0, B("X.o.......X.....", "X.o.......X.o...")},
    {2, 0, B("....X.......X...", "....X.......X...")},
    {4, 0, B("o.o.o.o.o.o.o.o.", "o.o.o.o.o.o.o.o.")},
    {2, 1, B(".g.....g.g.....g", ".g...g..g.g.g..g")},
    {5, 1, B("......o.......o.", "......o.........")},
    {0, 2, B(".....o.......o..", "......o.o.....o.")},
    {4, 2, B(".g.g.g.g.g.g.g.g", ".g.g.g.g.g.g.g.g")},
    {7, 3, B("..g...g...g...g.", "..g...g...g...g.")},
    {11, 3, B("X...............", "................")},
    {2, 3, B("..............g.", "..........g.g.g.")},
};
static const dm_layer_t DM_JUNGLE[] = {                       /* fast rolling jungle: 16th snare ghosts, kicks in pairs */
    {0, 0, B("X.....X...X.....", "X.....X.....X...")},
    {2, 0, B("....X.......X...", "....X.......X...")},
    {4, 0, B("o.o.o.o.o.o.o.o.", "o.o.o.o.o.o.o.o.")},
    {2, 1, B("..g.g..g.g..g.g.", "..g.g..g.g.g..g.")},
    {5, 1, B("..............o.", "..o...........o.")},
    {0, 2, B("...o........o...", "...o....o.......")},
    {4, 2, B(".g.g.g.g.g.g.g.g", ".g.g.g.g.g.g.g.g")},
    {13, 3, B("g.g.g.g.g.g.g.g.", "g.g.g.g.g.g.g.g.")},
    {11, 3, B("X...............", "................")},
    {2, 3, B(".....g.g.g.g.g..", "......g.g.g.ggg.")},
};
static const dm_layer_t DM_LOFIPUNK[] = {                     /* simple, scrappy four on the floor; snare on 2 and 4, straight eighths */
    {0, 0, B("X...o...o...o...", "X...o...o...o...")},
    {2, 0, B("....X.......X...", "....X.......X...")},
    {4, 0, B("o.o.o.o.o.o.o.o.", "o.o.o.o.o.o.o.o.")},
    {5, 1, B("..............o.", "..............o.")},
    {2, 1, B("...............g", "...............g")},
    {0, 2, B("..............o.", "......o.......o.")},
    {4, 2, B("g.g.g.g.g.g.g.g.", "g.g.g.g.g.g.g.g.")},
    {11, 3, B("X...............", "................")},
    {2, 3, B("............g.g.", "..........g.g.gg")},
};
#define NL(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))
static const dm_style_t DM_STYLE[DM_NSTYLE] = {
    {"ROCK", 16, 2, 0, NL(DM_ROCK), DM_ROCK},
    {"BLUES", 8, 1, 66, NL(DM_BLUES), DM_BLUES},
    {"FUNK", 16, 2, 55, NL(DM_FUNK), DM_FUNK},
    {"POP", 16, 2, 0, NL(DM_POP), DM_POP},
    {"REGGAE", 16, 2, 0, NL(DM_REGGAE), DM_REGGAE},
    {"HIPHOP", 16, 2, 58, NL(DM_HIPHOP), DM_HIPHOP},
    {"HALF", 16, 2, 0, NL(DM_HALF), DM_HALF},
    {"BREAK", 16, 2, 54, NL(DM_BREAK), DM_BREAK},
    {"JUNGLE", 16, 2, 0, NL(DM_JUNGLE), DM_JUNGLE},
    {"LOFI PUNK", 16, 2, 0, NL(DM_LOFIPUNK), DM_LOFIPUNK},
};

static const uint8_t DM_DEN[6] = {1, 2, 4, 8, 3, 6};          /* core.h DIV_DEN: steps a beat for N_SDIV 0..5 */

static uint32_t dm_hash(uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t x = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ (c + 1u) * 0xC2B2AE35u;
    x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
    return x;
}

/* the part a lane belongs to */
static uint32_t dm_part(uint32_t lane)
{
    switch (lane) {
    case 0: case 1: return DM_P_KICK;
    case 2: case 3: case 7: case 8: return DM_P_SNARE;
    case 4: case 5: case 6: return DM_P_HATS;
    case 11: case 12: return DM_P_CYMB;
    case 9: case 10: return DM_P_TOMS;
    default: return DM_P_PERC;
    }
}

/* the N_SDIV index at `feel` for a grid at `base`, or -1 when that rate has no division.
 * Rate x 1/2, x 1, x 3/2, x 2 of the base grid: 1/16 -> 1/8, 1/16, 16T, 1/32; 1/8 -> 1/4, 1/8, 8T, 1/16 */
static int dm_feel_div(uint32_t base, uint32_t feel)
{
    static const uint8_t NUM[DM_NFEEL] = {1, 2, 3, 4};        /* the rate is NUM / 2 */
    uint32_t t2, i;
    if (base > 5u)
        return -1;
    t2 = (uint32_t)DM_DEN[base] * NUM[feel % DM_NFEEL];
    if (t2 & 1u)
        return -1;
    for (i = 0; i < 6u; i++)
        if (DM_DEN[i] == t2 / 2u)
            return (int)i;
    return -1;
}

/* the pattern's length at a feel: whole bars (4 beats a bar), at least the source phrase, at most DM_STEPS */
static uint32_t dm_feel_len(uint32_t src_len, uint32_t div)
{
    uint32_t bar = (uint32_t)DM_DEN[div] * 4u, n;
    n = (src_len + bar - 1u) / bar * bar;
    while (n > DM_STEPS && n >= bar * 2u)
        n -= bar;
    return n > DM_STEPS ? DM_STEPS : n;
}

static uint32_t dm_lvl(char c, uint32_t intensity)
{
    if (c == 'g')
        return DM_GHOST;
    if (c == 'X')
        return intensity < 5u ? DM_NORM : DM_HARD;
    return intensity < 5u ? DM_SOFT : DM_NORM;                /* 'o' */
}

static void dm_put(dm_step_t *s, uint32_t lane, uint32_t lvl)
{
    s->mask |= (uint16_t)(1u << lane);
    s->lvl[lane] = (uint8_t)lvl;
}

/* a fill over the end of the pattern: snare and toms rising to a hard hit; everything else stops under
 * it (a crash stays), and a kick opens it. SMALL: the last beat (snare 16ths); BIG: the last half bar (snare, hi toms, lo toms).
 * beat: steps a beat at this feel. Parts that are off stay off (no snare: the toms or nothing play) */
static void dm_fill(dm_out_t *o, uint32_t kind, uint32_t parts, uint32_t beat)
{
    static const uint8_t BIG[8] = {2, 2, 10, 10, 9, 9, 9, 9};
    static const uint8_t SMALL[4] = {2, 255, 2, 2};
    uint32_t n, i, len = o->len, first;
    if (kind == DM_FILL_NONE || !len)
        return;
    n = kind == DM_FILL_BIG ? beat * 2u : beat;
    if (n > len)
        n = len;
    first = len - n;
    for (i = first; i < len; i++) {
        uint32_t k = (i - first) * (kind == DM_FILL_BIG ? 8u : 4u) / n;
        uint32_t lane = kind == DM_FILL_BIG ? BIG[k] : SMALL[k];
        dm_step_t *s = &o->step[i];
        s->mask &= (uint16_t)(1u << DM_L_CRASH);               /* only a crash (the fill is on its own) stays */
        if (lane == 255u)
            continue;
        if ((lane == 9u || lane == 10u) && !(parts & DM_P_TOMS))
            lane = 2u;
        if (lane == 2u && !(parts & DM_P_SNARE))
            continue;
        dm_put(s, lane, i == len - 1u ? DM_HARD : (i - first) * 2u >= n ? DM_NORM : DM_SOFT);
    }
    if (parts & DM_P_KICK)
        dm_put(&o->step[first], DM_L_KICK, DM_NORM);
}

/* the kick and snare of both bars re-laid at half time, 3:2 or double time (positions on a 16 grid, scaled to spb) */
static void dm_ks(dm_step_t *src, uint32_t spb, uint32_t ks, uint32_t parts, uint32_t tier, uint32_t intensity)
{
    static const uint8_t KH[2] = {0, 10}, SH[1] = {8};
    static const uint8_t K32[3] = {0, 6, 12}, S32[2] = {4, 10};
    static const uint8_t KD[4] = {0, 8, 3, 11}, SD[4] = {2, 6, 10, 14};
    static const uint8_t KQ[2] = {0, 10}, SQ[1] = {12};                 /* QUARTER TIME: the snare on beat 4 only */
    static const uint8_t KF[4] = {0, 4, 8, 12};                         /* FOUR ON THE FLOOR: the kick on every beat */
    static const uint8_t KB[2] = {4, 12}, SB[2] = {0, 8};               /* BACKBEAT 1+3: the snare on beats 1 and 3, the kick on 2 and 4 */
    const uint8_t *k, *sn;
    uint32_t nk, ns, bar, i, j;
    uint16_t keep = (uint16_t)~((1u << 0) | (1u << 1) | (1u << 2) | (1u << 8));
    if (ks == 5u)                                           /* four on the floor keeps the groove's snare */
        keep = (uint16_t)~((1u << 0) | (1u << 1));
    for (i = 0; i < spb * 2u; i++)                          /* clear: kick (0, 1), snare (2, 8) */
        src[i].mask &= keep;
    switch (ks) {
    case 4: k = KQ; nk = tier ? 2u : 1u; sn = SQ; ns = 1u; break;
    case 5: k = KF; nk = 4u; sn = SQ; ns = 0u; break;
    case 6: k = KB; nk = 2u; sn = SB; ns = 2u; break;
    case 8: k = KH; nk = tier ? 2u : 1u; sn = SH; ns = 1u; break;     /* HALF-TIME SHUFFLE (the swing is set in dm_generate) */
    case DM_FEEL_HALF: k = KH; nk = tier ? 2u : 1u; sn = SH; ns = 1u; break;
    case DM_FEEL_32: k = K32; nk = 3u; sn = S32; ns = 2u; break;
    default: k = KD; nk = tier ? 4u : 2u; sn = SD; ns = 4u; break;
    }
    for (bar = 0; bar < 2u; bar++) {
        if (parts & DM_P_KICK)
            for (j = 0; j < nk; j++)
                dm_put(&src[bar * spb + k[j] * spb / 16u], DM_L_KICK, j ? DM_NORM : DM_HARD);
        if (parts & DM_P_SNARE)
            for (j = 0; j < ns; j++)
                dm_put(&src[bar * spb + sn[j] * spb / 16u], DM_L_SNARE, DM_HARD);
    }
    (void)intensity;
}

static void dm_generate(const dm_cfg_t *c, dm_out_t *o)
{
    const dm_style_t *st = &DM_STYLE[c->style % DM_NSTYLE];
    uint32_t src_len = st->spb * 2u, tier_max, i, l, base = st->div;
    int d = dm_feel_div(base, c->feel);
    uint32_t div = d < 0 ? base : (uint32_t)d, len;
    dm_step_t src[DM_STEPS];
    memset(o, 0, sizeof *o);
    memset(src, 0, sizeof src);
    tier_max = c->complexity / 4u + (c->variation ? 1u : 0u);
    if (tier_max > 3u)
        tier_max = 3u;
    for (l = 0; l < st->nl; l++) {
        const dm_layer_t *ly = &st->layer[l];
        uint32_t lane0 = ly->lane, hat_as = 0;
        if (ly->tier > tier_max)
            continue;
        if (!(c->parts & dm_part(lane0))) {
            /* the hats off, the toms (or the ride) on: the hat groove moves there */
            if (dm_part(lane0) == DM_P_HATS && lane0 == DM_L_HAT && (c->parts & DM_P_TOMS))
                hat_as = 1u;
            else if (dm_part(lane0) == DM_P_HATS && lane0 == DM_L_HAT && (c->parts & DM_P_CYMB))
                hat_as = 2u;
            else
                continue;
        }
        for (i = 0; i < src_len; i++) {
            char ch = ly->pat[(i + (c->variation ? st->spb : 0u)) % src_len];
            uint32_t lane = lane0;
            if (ch == '.')
                continue;
            if (ch == 'g' && (c->ghost == 1u || (c->ghost == 0u && ly->tier == tier_max && tier_max > 0u &&
                (dm_hash(c->seed, i, lane0) & 3u) == 0u)))   /* ghosts: none / the busiest tier's one in four stays out / all */
                continue;
            if (hat_as == 1u) {                           /* hats -> toms: low on the beat, high on the off-beat */
                if (i % 4u == 0u)
                    lane = DM_L_LTOM;
                else if (i % 4u == 2u)
                    lane = DM_L_HTOM;
                else
                    continue;
            } else if (hat_as == 2u) {                    /* hats -> ride on the eighths */
                if (i % 2u)
                    continue;
                lane = DM_L_RIDE;
            } else if (lane0 == DM_L_OPEN && c->hat == 1u) {
                lane = DM_L_HAT;                          /* closed hats only: the open hat closes */
            } else if (lane0 == DM_L_HAT && c->hat == 2u && i % 4u == 2u) {
                lane = DM_L_OPEN;                         /* more open hats: the off-beat eighths open */
            }
            dm_put(&src[i], lane, dm_lvl(ch, c->intensity));
        }
    }
    if (c->ks == 1u || (c->ks >= 3u && c->ks <= 7u) || c->ks == 9u)   /* the kick and snare in their own feel, the hats keep the rate */
        dm_ks(src, st->spb, c->ks - 1u, c->parts, tier_max, c->intensity);
    len = dm_feel_len(src_len, div);
    for (i = 0; i < len; i++)
        o->step[i] = src[i % src_len];
    if (c->crash_in && (c->parts & DM_P_CYMB))
        dm_put(&o->step[0], DM_L_CRASH, DM_HARD);
    o->len = (uint8_t)len;
    dm_fill(o, c->fill, c->parts, (uint32_t)DM_DEN[div]);
    o->len = (uint8_t)len;
    o->div = (uint8_t)div;
    o->swing = (uint8_t)(div == 4u || div == 5u ? 0u : c->swing ? c->swing : st->swing);   /* no swing on triplet grids */
    if ((c->ks == 8u || c->ks == 9u) && !c->swing && !(div == 4u || div == 5u))
        o->swing = 66u;                                    /* SHUFFLE / HALF-TIME SHUFFLE: the 12/8 swing, whatever the style's own */
    /* humanize: every step a small fixed nudge (the same every pass: it is the player's pocket, not dice thrown each time);
     * the push moves the percussion ahead of or behind the kit. MICRO is 1/64 of a step */
    for (i = 0; i < len; i++) {
        int32_t m = 0, pm;
        if (c->human)
            m = (int32_t)(dm_hash(c->seed, i, 77u) % (c->human == 1u ? 5u : 9u)) - (c->human == 1u ? 2 : 4);
        if (c->ks == 10u)                                  /* PUSH: the whole groove a little ahead of the beat */
            m += 8;
        else if (c->ks == 11u)                             /* DRAG: a little behind it */
            m -= 8;
        pm = m + (int32_t)c->push * 6;
        o->micro[i] = (int8_t)(m < -32 ? -32 : m > 31 ? 31 : m);
        o->pmicro[i] = (int8_t)(pm < -32 ? -32 : pm > 31 ? 31 : pm);
    }
}
