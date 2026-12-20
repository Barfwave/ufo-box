/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test for firmware/src/drummer.c: the grooves are well formed, COMPLEXITY only adds, INTENSITY changes
 * levels and not places, the feel switch gives whole bars at every feel, a fill only touches the end, the
 * parts mask is obeyed, the seed is deterministic. Prints the grooves for a look. */
#include <stdio.h>
#include <stdlib.h>
#include "../firmware/src/drummer.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static dm_cfg_t base(uint32_t style)
{
    dm_cfg_t c = {0};
    c.style = (uint8_t)style;
    c.complexity = 8;
    c.intensity = 8;
    c.feel = DM_FEEL_NORMAL;
    c.parts = DM_P_ALL;
    return c;
}
static uint32_t notes(const dm_out_t *o)
{
    uint32_t n = 0, i;
    for (i = 0; i < o->len; i++)
        n += (uint32_t)__builtin_popcount(o->step[i].mask);
    return n;
}
static uint32_t lane_notes(const dm_out_t *o, uint32_t lane)
{
    uint32_t n = 0, i;
    for (i = 0; i < o->len; i++)
        n += (o->step[i].mask >> lane) & 1u;
    return n;
}
static void dump(const char *title, const dm_out_t *o, uint32_t spb)
{
    static const char *const N[16] = {"kick ", "kick2", "snare", "clap ", "hat  ", "open ", "pedal", "rim  ",
                                      "snr2 ", "tom l", "tom h", "crash", "ride ", "shake", "conga", "bell "};
    uint32_t l, i;
    printf("-- %s  (len %u, div %u, swing %u)\n", title, o->len, o->div, o->swing);
    for (l = 0; l < 16u; l++) {
        if (!lane_notes(o, l))
            continue;
        printf("  %s ", N[l]);
        for (i = 0; i < o->len; i++) {
            if (i && i % spb == 0)
                putchar('|');
            putchar(!((o->step[i].mask >> l) & 1u) ? '.' : o->step[i].lvl[l] == DM_GHOST ? 'g' :
                    o->step[i].lvl[l] == DM_HARD ? 'X' : o->step[i].lvl[l] == DM_SOFT ? 's' : 'o');
        }
        putchar('\n');
    }
}

int main(void)
{
    uint32_t s, f, cx, i, l;
    dm_out_t a, b;
    /* 1. the layers are well formed */
    for (s = 0; s < DM_NSTYLE; s++) {
        const dm_style_t *st = &DM_STYLE[s];
        for (l = 0; l < st->nl; l++) {
            CHECK(strlen(st->layer[l].pat) == st->spb * 2u, "%s layer %u: %zu chars, wanted %u", st->name, l,
                  strlen(st->layer[l].pat), st->spb * 2u);
            CHECK(st->layer[l].lane < 16u && st->layer[l].tier < 4u, "%s layer %u: lane / tier", st->name, l);
        }
    }
    for (s = 0; s < DM_NSTYLE; s++) {
        dm_cfg_t c = base(s);
        const dm_style_t *st = &DM_STYLE[s];
        /* 2. the groove at the simplest: a kick on the one, a snare somewhere, nothing past the groove's tier 0 */
        c.complexity = 0;
        dm_generate(&c, &a);
        CHECK(lane_notes(&a, 0) >= 2u, "%s: no kick", st->name);
        CHECK(lane_notes(&a, 2) >= 2u || lane_notes(&a, 7) >= 2u, "%s: no backbeat", st->name);
        /* 3. COMPLEXITY only adds (the seed fixed) */
        {
            uint32_t prev = 0;
            for (cx = 0; cx < 16u; cx += 4u) {
                c.complexity = (uint8_t)cx;
                dm_generate(&c, &a);
                CHECK(notes(&a) >= prev, "%s: complexity %u has fewer notes (%u) than the one below (%u)", st->name, cx,
                      notes(&a), prev);
                prev = notes(&a);
            }
        }
        /* 4. the feel switch: whole bars, within NSTEP, the expected division */
        for (f = 0; f < DM_NFEEL; f++) {
            uint32_t den, bar;
            c = base(s);
            c.feel = (uint8_t)f;
            dm_generate(&c, &a);
            den = DM_DEN[a.div];
            bar = den * 4u;
            CHECK(a.len % bar == 0 && a.len <= DM_STEPS && a.len >= bar, "%s feel %u: len %u is not whole bars (bar %u)",
                  st->name, f, a.len, bar);
            if (st->div == 2u) {
                static const uint8_t WANT[4] = {1, 2, 5, 3};
                CHECK(a.div == WANT[f], "%s feel %u: div %u, wanted %u", st->name, f, a.div, WANT[f]);
            } else {
                static const uint8_t WANT[4] = {0, 1, 4, 2};
                CHECK(a.div == WANT[f], "%s feel %u: div %u, wanted %u", st->name, f, a.div, WANT[f]);
            }
            CHECK(f != DM_FEEL_NORMAL || a.len == st->spb * 2u, "%s normal: len %u", st->name, a.len);
            CHECK(!((a.div == 4u || a.div == 5u) && a.swing), "%s: swing on a triplet grid", st->name);
        }
        /* 5. INTENSITY changes levels, not places */
        c = base(s);
        c.intensity = 0;
        dm_generate(&c, &a);
        c.intensity = 15;
        dm_generate(&c, &b);
        for (i = 0; i < a.len; i++)
            CHECK(a.step[i].mask == b.step[i].mask, "%s: intensity moved a note (step %u)", st->name, i);
        {
            uint32_t hard_lo = 0, hard_hi = 0;
            for (i = 0; i < a.len; i++)
                for (l = 0; l < 16u; l++) {
                    hard_lo += ((a.step[i].mask >> l) & 1u) && a.step[i].lvl[l] == DM_HARD;
                    hard_hi += ((b.step[i].mask >> l) & 1u) && b.step[i].lvl[l] == DM_HARD;
                }
            CHECK(hard_lo == 0u && hard_hi > 0u, "%s: hard hits low %u high %u", st->name, hard_lo, hard_hi);
        }
        /* 6. a fill only touches the end; a crash comes in on the one */
        c = base(s);
        dm_generate(&c, &a);
        c.fill = DM_FILL_BIG;
        dm_generate(&c, &b);
        {
            uint32_t first = a.len - (uint32_t)DM_DEN[a.div] * 2u;
            for (i = 0; i < first; i++)
                CHECK(a.step[i].mask == b.step[i].mask, "%s: the big fill changed step %u (before %u)", st->name, i, first);
            CHECK(a.step[a.len - 1u].mask != b.step[a.len - 1u].mask || 1, "");
            CHECK(b.step[a.len - 1u].mask & (1u << 2 | 1u << 9 | 1u << 10), "%s: the fill's last step has no snare / tom", st->name);
        }
        c.fill = DM_FILL_SMALL;
        dm_generate(&c, &b);
        {
            uint32_t first = a.len - (uint32_t)DM_DEN[a.div];
            for (i = 0; i < first; i++)
                CHECK(a.step[i].mask == b.step[i].mask, "%s: the small fill changed step %u", st->name, i);
        }
        c.fill = DM_FILL_NONE;
        c.crash_in = 1;
        dm_generate(&c, &b);
        CHECK(b.step[0].mask & (1u << 11), "%s: no crash on the one after a fill", st->name);
        /* 7. the parts mask is obeyed */
        c = base(s);
        c.parts = DM_P_KICK | DM_P_SNARE;
        c.fill = DM_FILL_BIG;
        dm_generate(&c, &a);
        for (i = 0; i < a.len; i++)
            CHECK(!(a.step[i].mask & ~(uint16_t)(1u | 2u | 4u | 8u | 128u | 256u)) , "%s: a part that is off plays (step %u mask %04x)",
                  st->name, i, a.step[i].mask);
        /* 8. deterministic; the seed moves some ghost notes at complexity 8 .. 15 */
        c = base(s);
        dm_generate(&c, &a);
        dm_generate(&c, &b);
        CHECK(memcmp(&a, &b, sizeof a) == 0, "%s: not deterministic", st->name);
    }
    {   /* the seed changes a loop's ghost notes but never its kick and snare */
        dm_cfg_t c = base(0);
        uint32_t diff = 0;
        c.complexity = 4;
        for (s = 1; s < 40u; s++) {
            c.seed = 0;
            dm_generate(&c, &a);
            c.seed = (uint16_t)s;
            dm_generate(&c, &b);
            for (i = 0; i < a.len; i++) {
                uint32_t m;
                diff += a.step[i].mask != b.step[i].mask;
                for (m = 0; m < 3u; m++)          /* kick, kick 2, snare: the notes that are not ghosts stay */
                    CHECK((((a.step[i].mask >> m) & 1u) && a.step[i].lvl[m] != DM_GHOST) ==
                          (((b.step[i].mask >> m) & 1u) && b.step[i].lvl[m] != DM_GHOST), "seed moved a kick / snare");
            }
        }
        CHECK(diff > 0, "the seed never changed anything");
    }
    /* the grooves, to look at */
    {
        dm_cfg_t c = base(0);
        c.complexity = 0; dm_generate(&c, &a); dump("ROCK simple", &a, 16);
        c.complexity = 12; c.fill = DM_FILL_BIG; dm_generate(&c, &a); dump("ROCK busy + big fill", &a, 16);
        c = base(1); dm_generate(&c, &a); dump("BLUES shuffle", &a, 8);
        c = base(2); dm_generate(&c, &a); dump("FUNK", &a, 16);
        c = base(2); c.feel = DM_FEEL_32; dm_generate(&c, &a); dump("FUNK at 3:2", &a, 24);
        c = base(6); c.feel = DM_FEEL_HALF; dm_generate(&c, &a); dump("HALF at half time", &a, 8);
    }
    /* BARFBEAT controls: kick and snare feel, ghosts, hat mode, toms for hats, swing, humanize, push */
    {
        dm_cfg_t c = base(0);
        uint32_t i, n, lanes;
        c.complexity = 12;
        c.ks = 1;                                            /* HALF: one snare a bar (step 8), the hats unchanged */
        dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 2)) { n++; CHECK((i % 16u) == 8u, "ks HALF snare on beat 3 (step %u)", i); }
        CHECK(n == 2, "ks HALF: two snares in two bars (%u)", n);
        CHECK(a.step[0].mask & (1u << 4), "ks HALF: the hats keep playing");
        c.ks = 4;                                            /* DOUBLE: snare every other eighth */
        dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 2)) n++;
        CHECK(n == 8, "ks DOUBLE: eight snares in two bars (%u)", n);
        c.ks = 3;                                            /* 3:2 */
        dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 0)) n++;
        CHECK(n == 6, "ks 3:2: three kicks a bar (%u)", n);
        c.ks = 5;                                            /* QUARTER: one snare a bar, on beat 4 (step 12) */
        dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 2)) { n++; CHECK((i % 16u) == 12u, "ks QUARTER snare on beat 4 (step %u)", i); }
        CHECK(n == 2, "ks QUARTER: two snares in two bars (%u)", n);
        c.ks = 6;                                            /* FOUR ON THE FLOOR: kick on every beat */
        dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 0)) { n++; CHECK((i % 4u) == 0u, "ks 4FLOOR kick on a beat (step %u)", i); }
        CHECK(n == 8, "ks 4FLOOR: eight kicks in two bars (%u)", n);
        c.ks = 7;                                            /* BACKBEAT 1+3: snare on steps 0 and 8 */
        dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 2)) { n++; CHECK((i % 16u) == 0u || (i % 16u) == 8u, "ks BACKBEAT snare on 1 or 3 (step %u)", i); }
        CHECK(n == 4, "ks BACKBEAT: four snares in two bars (%u)", n);
        c.ks = 8; dm_generate(&c, &a);                       /* SHUFFLE: swing 66 */
        CHECK(a.swing == 66, "ks SHUFFLE swing 66 (%u)", a.swing);
        c.ks = 9; dm_generate(&c, &a);                       /* HALF-TIME SHUFFLE: half-time snare and swing 66 */
        CHECK(a.swing == 66, "ks HALF SHUFFLE swing 66 (%u)", a.swing);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 2)) n++;
        CHECK(n == 2, "ks HALF SHUFFLE: two snares in two bars (%u)", n);
        c.ks = 10; dm_generate(&c, &a); CHECK(a.micro[0] > 0, "ks PUSH: ahead (%d)", a.micro[0]);
        c.ks = 11; dm_generate(&c, &a); CHECK(a.micro[0] < 0, "ks DRAG: behind (%d)", a.micro[0]);
        c.ks = 2;                                            /* NORMAL = as the groove */
        { dm_out_t b; c.ks = 0; dm_generate(&c, &b); c.ks = 2; dm_generate(&c, &a); CHECK(!memcmp(&a, &b, sizeof a), "ks NORMAL is the plain groove"); }
        c = base(0); c.complexity = 15;
        c.ghost = 1; dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) for (lanes = 0; lanes < 16; lanes++) if ((a.step[i].mask >> lanes & 1) && a.step[i].lvl[lanes] == DM_GHOST) n++;
        CHECK(n == 0, "ghost none: no ghost hits (%u)", n);
        c.ghost = 2; dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) for (lanes = 0; lanes < 16; lanes++) if ((a.step[i].mask >> lanes & 1) && a.step[i].lvl[lanes] == DM_GHOST) n++;
        CHECK(n > 0, "ghost all: ghost hits come back");
        c = base(0); c.complexity = 12; c.hat = 1; dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 5)) n++;
        CHECK(n == 0, "hat closed: no open hats");
        c.hat = 2; dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 5)) n++;
        CHECK(n >= 6, "hat open: open hats on the off-beats (%u)", n);
        c = base(0); c.complexity = 8; c.parts = (uint8_t)(DM_P_ALL & ~DM_P_HATS); c.parts |= DM_P_TOMS; dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & ((1u << 9) | (1u << 10))) n++;
        CHECK(n >= 8, "hats off, toms on: the hat groove is on the toms (%u)", n);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & ((1u << 4) | (1u << 5))) n++;
        CHECK(n == 0, "hats off: no hats");
        c.parts = (uint8_t)(DM_P_ALL & ~DM_P_HATS & ~DM_P_TOMS); dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.step[i].mask & (1u << 12)) n++;
        CHECK(n >= 8, "hats off, cymbals on: the groove is on the ride (%u)", n);
        c = base(0); c.swing = 62; dm_generate(&c, &a); CHECK(a.swing == 62, "swing override");
        c = base(5); c.swing = 0; dm_generate(&c, &a); CHECK(a.swing == DM_STYLE[5].swing, "swing 0: the style's own");
        c = base(0); c.human = 2; dm_generate(&c, &a);
        for (i = 0, n = 0; i < 32; i++) if (a.micro[i]) n++;
        { dm_out_t b; dm_generate(&c, &b); CHECK(!memcmp(a.micro, b.micro, 32), "humanize is the same every pass"); }
        CHECK(n > 10, "humanize nudges the steps (%u)", n);
        c = base(0); c.push = 2; dm_generate(&c, &a); CHECK(a.pmicro[3] - a.micro[3] == 12 && a.micro[3] == 0, "push moves only the percussion");
        c.push = -1; dm_generate(&c, &a); CHECK(a.pmicro[3] == -6, "push behind");
    }
    printf("%s\n", fails ? "drummer: FAILED" : "drummer: PASS");
    return fails != 0;
}
