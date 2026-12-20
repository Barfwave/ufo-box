#define DRUMMER_NO_UI 1
/* the drummer written into the drum track */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef struct { uint8_t on[2], lvl[4], rat[4]; } dstep_t;
typedef struct { int16_t p[64]; dstep_t dstep[64]; int8_t micro[64]; uint8_t seq_active; } track_t;
enum { P_SLEN, P_SDIV, P_SSWING };
#define NSTEP 64
static track_t T, T2; static struct { int playing; } song; static volatile uint8_t dm_bar_flag, dm_beat_flag; static uint32_t clk_beat;
#define TDRUM (&T)
#define DM_PERC (&T2)
static void fm1_irq_off(void) {} static void fm1_irq_on(void) {}
static void dstep_set(dstep_t *s, uint32_t l, uint32_t lvl, uint32_t rat)
{ uint32_t sh=(l&3u)*2u,b=(l>>2)&3u; s->on[(l>>3)&1u]|=(uint8_t)(1u<<(l&7u)); s->lvl[b]=(uint8_t)((s->lvl[b]&~(3u<<sh))|(lvl&3u)<<sh); }
#include "../firmware/src/drummer_glue.c"
int main(void)
{
    int ok = 1, i, n = 0;
    drummer_changed();                      /* stopped: written at once */
    ok &= T.seq_active == 1 && T.p[P_SLEN] == 32 && T.p[P_SDIV] == 2;
    for (i = 0; i < 64; i++) n += T.dstep[i].on[0] || T.dstep[i].on[1];
    ok &= n > 8;
    ok &= (T.dstep[0].on[0] & 1) == 1;      /* kick on the one */
    song.playing = 1; dmc.feel = DM_FEEL_32; drummer_changed();
    ok &= T.p[P_SDIV] == 2;                 /* waits for the bar */
    drummer_tick(1);                        /* odd bar: not a phrase start (two bar groove) */
    ok &= T.p[P_SDIV] == 2;
    drummer_tick(2);                        /* phrase start */
    ok &= T.p[P_SDIV] == 5 && T.p[P_SLEN] == 48;
    {   uint16_t before[2];
        dm_fill_req = DM_FILL_BIG; drummer_tick(3);
        before[0] = T.dstep[47].on[0]; before[1] = T.dstep[47].on[1];
        drummer_tick(4);                    /* skipped: the fill's last beat is not overwritten */
        ok &= T.dstep[47].on[0] == before[0] && T.dstep[47].on[1] == before[1];
        ok &= dm_pending == 1;
        drummer_tick(5);                    /* odd: wait */
        ok &= dm_pending == 1;
        drummer_tick(6);                    /* phrase start: the plain pattern is back */
        ok &= dm_pending == 0 && T.p[P_SLEN] == 48;
    }
    {   /* the percussion lanes (clap 3, shaker 13, conga 14, cowbell 15) live on the percussion track only */
        uint32_t m = 0, mp = 0, k;
        drummer_write(&dmc);
        for (k = 0; k < 64; k++) { m |= T.dstep[k].on[0] | (uint32_t)T.dstep[k].on[1] << 8; mp |= T2.dstep[k].on[0] | (uint32_t)T2.dstep[k].on[1] << 8; }
        ok &= !(m & 0xE008u) && !(mp & ~0xE008u);        /* none of 3, 13..15 on the main track; only those on the percussion */
        ok &= T2.p[P_SLEN] == T.p[P_SLEN] && T2.p[P_SDIV] == T.p[P_SDIV] && T2.seq_active == 1;
    }
    printf("drummer glue: %s\n", ok ? "PASS" : "FAIL");
    return !ok;
}
