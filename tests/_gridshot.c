#define UI_PAGES_HARNESS_ONLY 1
#include "ui_pages_test.c"
static void shotf(const char *p)
{
    FILE *f = fopen(p, "wb");
    for (unsigned i = 0; i < 240 * 240; i++) {
        uint16_t q = swap16(screen[i]);
        uint8_t rgb[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)(((q >> 5) & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
int main(void)
{
    uint32_t i;
    panel = PANEL_DEFAULT; layers_init(); settings.palette = 4; palette_set(4);
    host_tracks_init();
    for (i = 0; i < NPART; i++) { set_engine_of(&trk[i], TRK_DEF[i][0]); apply_preset_to(&trk[i], TRK_DEF[i][1]); trk[i].engine = trk[i].eng_req; }
    go_home(); song.sel = TRK_DRUM; frames(2);
    studio_open(SC_DRUM); drum_page = 0; drum_lane = 2; drum_cursor = 4; frames(2);
    for (i = 0; i < 16; i++) {
        if (i % 8 == 0 || i == 11) dstep_set(&TDRUM->dstep[i], 0, LV_HARD, 0);
        if (i % 8 == 4) dstep_set(&TDRUM->dstep[i], 2, LV_HARD, 0);
        if (i == 7 || i == 13) dstep_set(&TDRUM->dstep[i], 2, LV_GHOST, 0);
        if (i % 2 == 0) dstep_set(&TDRUM->dstep[i], 4, i % 4 ? LV_SOFT : LV_NORM, 0);
        if (i == 6) dstep_set(&TDRUM->dstep[i], 5, LV_NORM, 0);
        if (i == 14) dstep_set(&TDRUM->dstep[i], 9, LV_NORM, 0);
        if (i == 15) dstep_set(&TDRUM->dstep[i], 10, LV_NORM, 0);
        if (i == 0) dstep_set(&TDRUM->dstep[i], 11, LV_HARD, 0);
        if (i % 4 == 2) dstep_set(&TDRUM->dstep[i], 13, LV_SOFT, 0);
        if (i == 3 || i == 9) dstep_set(&TDRUM->dstep[i], 14, LV_NORM, 0);
        if (i == 12) dstep_set(&TDRUM->dstep[i], 15, LV_NORM, 0);
    }
    song.playing = 1; TDRUM->seq_idx = 4; ui.force = 1; frames(3);
    shotf("/tmp/grid1.rgb");
    return 0;
}
