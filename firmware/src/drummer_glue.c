/* SPDX-License-Identifier: GPL-3.0-only */
/* DRUMMER glue: the drummer's pattern (drummer.c) written into the drum track, and the live state the UI changes.
 * included after seq.c. A change waits for the next bar (drummer_tick, called once a bar from the transport) so the
 * loops recorded on the amp stay on the grid; stopped, it is applied at once. */
#ifndef DRUMMER_GLUE_C
#define DRUMMER_GLUE_C
#include "drummer.c"
#include "fxrec.c"

#ifndef DM_PERC
#define DM_PERC (&trk[DRUM2])        /* the percussion track (part slot 2) */
#endif
#define DM_PERC_LANE(l) ((l) == 3u || (l) >= 13u)   /* clap, shaker, conga, cowbell: the percussion track's */
static dm_cfg_t dmc = {0, 6, 9, DM_FEEL_NORMAL, DM_P_ALL, 0, DM_FILL_NONE, 0, 1, 2, 0, 0, 0, 0, 0};
static uint8_t dm_pstyle, dm_pcx = 6, dm_pin = 9;   /* the percussion track's own: style (0 = the main one), complexity, intensity */
static uint8_t dm_auto, dm_auto_big;   /* a fill every 4 / 8 bars (0 off), small or big */
static uint8_t dm_pending;           /* a change waits for the next bar */
static uint8_t dm_fill_req;          /* the FILL key: the fill goes into the end of this bar's pattern */

/* write one generated pattern into the drum track (the IRQ off: the sequencer reads it) */
static void drummer_write(const dm_cfg_t *c)
{
    static dm_out_t o, o2;           /* (big: kept off the stack) */
    dm_cfg_t pc = *c;
    uint32_t i, l;
    dm_generate(c, &o);
    pc.parts = (c->parts & DM_P_PERC) ? DM_P_PERC : 0;            /* the percussion track: its own style, complexity and intensity, only its lanes */
    pc.fill = DM_FILL_NONE;
    pc.complexity = dm_pcx;
    pc.intensity = dm_pin;
    if (dm_pstyle)
        pc.style = (uint8_t)(dm_pstyle - 1u);
    dm_generate(&pc, &o2);
    fm1_irq_off();
    for (i = 0; i < NSTEP; i++) {
        memset(&TDRUM->dstep[i], 0, sizeof(dstep_t));
        memset(&DM_PERC->dstep[i], 0, sizeof(dstep_t));
        if (i < o.len)
            for (l = 0; l < DM_LANES; l++)
                if ((o.step[i].mask & (1u << l)) && l < 13u)   /* (3: the clap; 13..15 from the percussion pattern) */
                    dstep_set(DM_PERC_LANE(l) ? &DM_PERC->dstep[i] : &TDRUM->dstep[i], l, o.step[i].lvl[l], 0);
        if (i < o.len && o2.len)         /* its lanes 13..15, from its own pattern (repeated or cut to the main length) */
            for (l = 13u; l < DM_LANES; l++)
                if (o2.step[i % o2.len].mask & (1u << l))
                    dstep_set(&DM_PERC->dstep[i], l, o2.step[i % o2.len].lvl[l], 0);
        TDRUM->micro[i] = i < o.len ? o.micro[i] : 0;                    /* the humanize; the push on the percussion */
        DM_PERC->micro[i] = i < o.len && o2.len ? o2.pmicro[i % o2.len] : 0;
    }
    TDRUM->p[P_SLEN] = (int16_t)o.len;
    TDRUM->p[P_SDIV] = (int16_t)o.div;
    TDRUM->p[P_SSWING] = (int16_t)o.swing;
    TDRUM->seq_active = 1;
    DM_PERC->p[P_SLEN] = (int16_t)o.len;               /* the same length and grid: the two tracks stay in step */
    DM_PERC->p[P_SDIV] = (int16_t)o.div;
    DM_PERC->p[P_SSWING] = (int16_t)o.swing;
    DM_PERC->seq_active = 1;
    fm1_irq_on();
}

/* the UI changed something: now when stopped, else at the next bar */
static void drummer_changed(void)
{
    if (song.playing)
        dm_pending = 1;
    else
        drummer_write(&dmc);
}
/* bars in a pattern of len steps at grid div (at least 1) */
static uint32_t dm_bars(uint32_t len, uint32_t div)
{
    uint32_t b = len / ((uint32_t)DM_DEN[div % 6u] * 4u);
    return b ? b : 1u;
}
static uint8_t dm_skip;              /* after a fill: leave the fill's last beat alone, restore the plain pattern one bar later */
/* once a bar, from the main loop when the last beat of the bar begins (seq.c dm_bar_flag). bar = the number of the
 * bar that is about to start (counted from Play at 0). A fill goes in at once (it sits at the end of the phrase). A
 * waiting plain pattern goes in only at a phrase start, so a two bar groove never begins on its second bar. */
static void drummer_tick(uint32_t bar)
{
    dm_cfg_t c = dmc;
    fxr_bar(0);                      /* the waiting FX undo / redo, on the bar line */
    fxr_bar(1);
    static dm_out_t o;
    uint32_t nb, ob;
    if (dm_skip) {
        dm_skip = 0;
        return;
    }
    if (dm_fill_req) {
        c.fill = dm_fill_req;
        dm_fill_req = 0;
        drummer_write(&c);
        dm_pending = 1;              /* and the plain pattern again after it */
        dm_skip = 1;
        return;
    }
    if (((dm_auto && ((bar + 1u) % dm_auto) == 0u) || (dm_auto_big && ((bar + 1u) % dm_auto_big) == 0u)) && !dm_pending) {      /* the automatic fill at the end of the 4 / 8 bars */
        c.fill = (dm_auto_big && ((bar + 1u) % dm_auto_big) == 0u) ? DM_FILL_BIG : DM_FILL_SMALL;
        drummer_write(&c);
        dm_pending = 1;
        dm_skip = 1;
        return;
    }
    if (dm_pending) {
        dm_generate(&dmc, &o);
        nb = dm_bars(o.len, o.div);
        ob = dm_bars((uint32_t)TDRUM->p[P_SLEN], (uint32_t)TDRUM->p[P_SDIV]);
        if (nb < ob)
            nb = ob;
        (void)nb;                    /* BARFBEAT: a changed setting goes in at the very next bar, not the phrase start */
        dm_pending = 0;
        drummer_write(&dmc);
    }
}
/* the replay of the recorded FX: once a 16th, when no key is held (a live hold wins) */
#ifndef BARFBEAT_FXREC
static void fxrec_service(void) {}      /* (the glue test has no transport FX) */
#else
static void fxrec_service(void)
{
    int32_t a, b;
    uint32_t pos;
    fxr_len16 = (uint16_t)(dm_bars((uint32_t)TDRUM->p[P_SLEN], (uint32_t)TDRUM->p[P_SDIV]) * 16u);
    if (song.playing) {
        static uint32_t flast = 0xFFFFFFFFu;
        uint32_t fp = fxr_pos16();
        if (fp != flast) {
            flast = fp;
            flt_service(fp);                    /* the recorded filter moves */
        }
    }
    {
        static uint32_t lastp[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
        uint32_t ch;
        for (ch = 0; ch < 2u; ch++) {                   /* BARFBEAT: each drum channel replays its own recording */
            fxr_t *F = &fxr_s[ch];
            px_t *pp = &pxset[ch].p;
            if (!song.playing || (fx_nheld && fx_ch == ch) || F->cur || !F->n) {
                lastp[ch] = 0xFFFFFFFFu;
                continue;
            }
            pos = fxr_pos16();
            if (pos == lastp[ch])
                continue;
            lastp[ch] = pos;
            fxr_at(ch, pos, &a, &b);
            if (a == fxr_applied_a[ch] && b == fxr_applied_b[ch])
                continue;
            if (b >= 0 && !px_free(b))
                b = -1;
            pxset[ch].req2 = (int8_t)b;
            pp->keybit = 0;
            pp->req = (int8_t)a;
            fxr_applied_a[ch] = (int16_t)a;
            fxr_applied_b[ch] = (int16_t)b;
        }
    }
}
#endif
/* the main loop calls this */
static void drummer_service(void)
{
    fxrec_service();
    if (dm_bar_flag) {
        dm_bar_flag = 0;
        dm_beat_flag = 0;
        drummer_tick((clk_beat + 1u) >> 2);
    } else if (dm_beat_flag) {                       /* BARFBEAT: a changed setting goes in on the next beat */
        dm_beat_flag = 0;
        if (dm_pending && !dm_skip) {
            dm_pending = 0;
            drummer_write(&dmc);
        }
    }
}

#ifndef DRUMMER_NO_UI
/* ---- the drum track's HOME: five banks of four knobs (ARP tapped again on the drum track steps through them, then leaves) ----
 * 0 STYLE CMPLX INTENS FEEL | 1 KICK SNARE HATS TOMS | 2 CYMB PERC K+S VARI | 3 SWING FILLS GHOST HAT | 4 HUMAN PUSH GRIT | 5 KIT PKIT LEVEL PLEVEL | 6 PSTYLE PCMPLX PINTENS */
static const char *const N_DMSTYLE[] = {"ROCK", "BLUES", "FUNK", "POP", "REGGAE", "HIPHOP", "HALF", "BREAK", "JUNGLE", "LOFI PUNK"};
static const char *const N_DMFEEL[] = {"HALF", "NORMAL", "3:2", "DOUBLE"};
static const char *const N_DMKS[] = {"HALF", "NORMAL", "3:2", "DOUBLE", "QUARTER", "4 FLOOR", "BACKBEAT", "SHUFFLE", "HLF SHUF", "PUSH", "DRAG"};
static const char *const N_DMONOFF[] = {"OFF", "ON"};
static const char *const N_DMVAR[] = {"A", "B"};
static const char *const N_DMSWING[] = {"STYLE", "54", "58", "62", "66", "70"};
static const uint8_t DM_SWINGV[] = {0, 54, 58, 62, 66, 70};
static const char *const N_DMFILL[] = {"OFF", "2 BAR", "4 BAR", "8 BAR", "16 BAR"};
static const char *const N_DMFBIG[] = {"OFF", "4 BAR", "8 BAR", "16 BAR", "32 BAR"};
static const char *const N_DMGHOST[] = {"NORMAL", "NONE", "ALL"};
static const char *const N_DMHAT[] = {"NORMAL", "CLOSED", "OPEN"};
static const char *const N_DMHUMAN[] = {"OFF", "LIGHT", "LOOSE"};
static const char *const N_DMNONE[] = {""};
static const char *const N_DMPSTYLE[] = {"SAME", "ROCK", "BLUES", "FUNK", "POP", "REGGAE", "HIPHOP", "HALF", "BREAK", "JUNGLE", "LOFI PUNK"};
#define DM_NBANK 7u
#define DM_NPAGE 7u
static const param_desc_t DM_DESC[DM_NBANK * 4u] = {
    PE("STYLE", N_DMSTYLE, 0), PD("CMPLX", F_INT, 0, 15, 6), PD("INTENS", F_INT, 0, 15, 9), PE("FEEL", N_DMFEEL, 1),
    PE("KICK", N_DMONOFF, 1), PE("SNARE", N_DMONOFF, 1), PE("HATS", N_DMONOFF, 1), PE("TOMS", N_DMONOFF, 1),
    PE("CYMB", N_DMONOFF, 1), PE("PERC", N_DMONOFF, 1), PE("K+S", N_DMKS, 1), PE("VARI", N_DMVAR, 0),
    PE("SWING", N_DMSWING, 0), PE("SMALL", N_DMFILL, 0), PE("GHOST", N_DMGHOST, 0), PE("HAT", N_DMHAT, 0),
    PE("HUMAN", N_DMHUMAN, 0), PD("PUSH", F_INT, -2, 2, 0), PD("GRIT", F_INT, 0, 15, 0), PE("BIG", N_DMFBIG, 0),
    {"KIT", F_ENUM, 0, (int16_t)(DRUM_KITS - 1u), 5, DRUM_KIT_NAMES, 0}, {"PKIT", F_ENUM, 0, (int16_t)(DRUM_KITS - 1u), 5, DRUM_KIT_NAMES, 0},
    PD("LEVEL", F_INT, 0, 127, 100), PD("PLEVEL", F_INT, 0, 127, 104),
    PE("PSTYLE", N_DMPSTYLE, 0), PD("PCMPLX", F_INT, 0, 15, 6), PD("PINTENS", F_INT, 0, 15, 9), PE("", N_DMNONE, 0),
};
static int16_t dm_ui[DM_NBANK * 4u] = {0, 6, 9, DM_FEEL_NORMAL, 1, 1, 1, 1, 1, 1, DM_FEEL_NORMAL, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                       0, 0, 0, 0, 0, 6, 9, 0};   /* (banks 6: the kits and levels live in the tracks; this is the percussion style) */
static uint8_t dm_bank;              /* which page the four knobs edit (0..DM_NPAGE-1) */
/* BARFBEAT: the drummer's settings in four sections, one button each (a slot is a dm_ui index; 28..31 are the kit and
 * level specials, 255 an empty knob):  SEL: the beat itself   ENV: the parts on / off   LFO: the playing   EDIT: the rest */
static const uint8_t DM_PAGES[2][DM_NPAGE][4] = {
    {   /* the beat channel */
        {0, 3, 10, 11},          /* SEL:  STYLE, FEEL, K+S, VARIATION */
        {4, 5, 6, 7},            /* ENV:  KICK, SNARE, HATS, TOMS on / off */
        {8, 255, 255, 255},      /*       CYMB */
        {1, 2, 17, 255},         /* LFO:  COMPLEXITY, INTENSITY, PUSH */
        {12, 14, 15, 16},        /* EDIT: SWING, GHOST, HAT, HUMAN */
        {18, 28, 30, 255},       /*       GRIT, KIT, LEVEL */
        {13, 19, 12, 14},        /* ARP:  SMALL fill every, BIG fill every, SWING, GHOST */
    },
    {   /* the percussion channel: its own style, kit and level (no parts on / off) */
        {24, 3, 11, 12},         /* SEL:  PSTYLE, FEEL, VARIATION, SWING */
        {29, 31, 255, 255},      /* ENV:  PKIT, PLEVEL */
        {255, 255, 255, 255},
        {25, 26, 17, 16},        /* LFO:  PCMPLX, PINTENS, PUSH, HUMAN */
        {14, 15, 18, 255},       /* EDIT: GHOST, HAT, GRIT */
        {255, 255, 255, 255},
        {12, 14, 15, 255},       /* ARP:  SWING, GHOST, HAT */
    },
};
/* a section button tapped (0 SEL, 1 ENV, 2 LFO, 3 EDIT): its first page; tapped again, its next (the pages round) */
static void drummer_group_tap(uint32_t grp, int again)
{
    static const uint8_t GA[4] = {0, 1, 3, 4}, GN[4] = {1, 2, 1, 2};
    uint32_t b = dm_bank;
    grp &= 3u;
    if (again && b >= GA[grp] && b < (uint32_t)GA[grp] + GN[grp])
        dm_bank = (uint8_t)(GA[grp] + (b - GA[grp] + 1u) % GN[grp]);
    else
        dm_bank = GA[grp];
}
/* a knob turned: take the values into the drummer, and play them from the next bar */
static void drummer_knobs(void)
{
    dmc.style = (uint8_t)dm_ui[0];
    dmc.complexity = (uint8_t)dm_ui[1];
    dmc.intensity = (uint8_t)dm_ui[2];
    dmc.feel = (uint8_t)dm_ui[3];
    dmc.parts = (uint8_t)((dm_ui[4] ? DM_P_KICK : 0) | (dm_ui[5] ? DM_P_SNARE : 0) | (dm_ui[6] ? DM_P_HATS : 0) |
                          (dm_ui[7] ? DM_P_TOMS : 0) | (dm_ui[8] ? DM_P_CYMB : 0) | (dm_ui[9] ? DM_P_PERC : 0));
    dmc.ks = (uint8_t)(dm_ui[10] + 1);
    dmc.variation = (uint8_t)dm_ui[11];
    dmc.swing = DM_SWINGV[dm_ui[12] % 6];
    dm_auto = dm_ui[13] == 0 ? 0u : (uint8_t)(1u << dm_ui[13]);   /* a fill every 2 / 4 / 8 / 16 bars */
    dm_auto_big = dm_ui[19] == 0 ? 0u : (uint8_t)(2u << dm_ui[19]);   /* a big fill every 4 / 8 / 16 / 32 bars (it wins over a small one) */
    dmc.ghost = (uint8_t)dm_ui[14];
    dmc.hat = (uint8_t)dm_ui[15];
    dmc.human = (uint8_t)dm_ui[16];
    dmc.push = (int8_t)dm_ui[17];
    drum_grit = (uint8_t)dm_ui[18];
    dm_pstyle = (uint8_t)dm_ui[24];
    dm_pcx = (uint8_t)dm_ui[25];
    dm_pin = (uint8_t)dm_ui[26];
    {   /* BARFBEAT: a new style, or a part (kick, snare, hats, toms, cymbals, percussion) switched, wins over the recorded effects */
        static int16_t seen[8] = {-1};
        int16_t now[8] = {dm_ui[0], dm_ui[4], dm_ui[5], dm_ui[6], dm_ui[7], dm_ui[8], dm_ui[9], dm_ui[24]};
        uint32_t i, ch = 0;
        for (i = 0; i < 8u; i++)
            if (seen[i] != now[i]) {
                if (seen[0] != -1)
                    ch = 1;
                seen[i] = now[i];
            }
        if (ch) {
            fxr_clear(TSEL == &trk[DRUM2] ? 1u : 0u);       /* (this channel's) */
            flt_clear_t((uint32_t)(TSEL - trk));
        }
    }
    drummer_changed();
}
/* ARP tapped on the drum track (ui_input.c): the next bank; 1 when it was the last (leave) */
static int drummer_bank_next(void)
{
    if (++dm_bank >= DM_NBANK) {
        dm_bank = 0;
        return 1;
    }
    return 0;
}
static void drummer_bank_set(uint32_t b) { dm_bank = (uint8_t)(b % DM_NBANK); }
/* SELECT turned on the drum home screen: the previous / next bank, round and round */
static void drummer_bank_turn(int32_t s)
{
    dm_bank = (uint8_t)((dm_bank + (s > 0 ? 1u : DM_NBANK - 1u)) % DM_NBANK);
}
#endif   /* DRUMMER_NO_UI */
#endif   /* DRUMMER_GLUE_C */
