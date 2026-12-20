#define UI_PAGES_HARNESS_ONLY 1
#include "ui_pages_test.c"
int main(void)
{
    static int dbg; uint32_t f, deaths = 0, was = 0, seed, worst = 0xffffffffu, maxs = 0;
    for (seed = 1; seed <= 20; seed++) {
        uint32_t d0 = deaths, lastdie = 0, life = 0;
        vg_rng = seed * 7919u; vg_reset(); vg_man = 255u;
        for (f = 0; f < 60000; f++) {
            vk_lit[2] = (f % 24 == 0) ? 255 : 0; vk_lit[0] = (f % 48 == 0) ? 255 : 0;
            song.playing = (seed & 1);
            { static vg_ob_t ob0[3]; static vg_en_t en0[2]; static vg_bl_t bl0[6]; static int32_t y0, ty0; uint32_t sp0 = vg_score;
              memcpy(ob0, vg_ob, sizeof ob0); memcpy(en0, vg_en, sizeof en0); memcpy(bl0, vg_bl, sizeof bl0); y0 = vg_y; ty0 = vg_ty;
              vis_game_step();
              if (vg_dead == 1 && dbg++ < 8) { int k; printf("DIE y=%d ty=%d score %u\n", y0, ty0, sp0); for (k=0;k<3;k++) if (ob0[k].on) printf("  ob t%d x%d y%d w%d h%d\n", ob0[k].t, ob0[k].x, ob0[k].y, ob0[k].w, ob0[k].h); for (k=0;k<2;k++) if (en0[k].on) printf("  en x%d y%d by%d\n", en0[k].x, en0[k].y, en0[k].by); for (k=0;k<6;k++) if (bl0[k].on) printf("  bl x%d y%d vy%d\n", bl0[k].x, bl0[k].y, bl0[k].vy); } }
            if (vg_dead && !was) { deaths++; life = f - lastdie; lastdie = f; if (life < worst) worst = life; }
            was = vg_dead;
            if (vg_score > maxs) maxs = vg_score;
        }
        printf("seed %u: deaths %u\n", seed, deaths - d0);
    }
    printf("total deaths %u over 20 x 60000 frames; shortest life %u frames; best score %u\n", deaths, worst, maxs);
    return 0;
}
