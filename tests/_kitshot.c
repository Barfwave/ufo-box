/* not a test: the DRUM KIT visualiser as a 240x240 RGB frame in /tmp/kit_*.rgb */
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
    go_home(); frames(2); vis_open(); frames(4);
    {
        static const int st[5] = {4, 7, 8, 9, 10};
        static const char *nm[5] = {"meters", "lcd", "bounce", "orbit", "wires"};
        for (int q = 0; q < 5; q++) {
            char p[64];
            vis_style = (uint8_t)st[q]; ui.force = 1; frames(8);
            drums.vhits = 1u | 4u; vis_hit = 12; frames(3);
            snprintf(p, sizeof p, "/tmp/v_%s.rgb", nm[q]); shotf(p);
        }
    }
    return 0;
}
