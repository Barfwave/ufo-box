#define UI_PAGES_HARNESS_ONLY 1
#include "ui_pages_test.c"
#include <math.h>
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
    uint32_t i, k, f;
    panel = PANEL_DEFAULT; layers_init(); settings.palette = 4; palette_set(4);
    host_tracks_init();
    go_home(); frames(2);
    vis_style = 0; vis_on = 1; vis_shown_last = 1; ui.force = 0;
    vg_score = 300;
    for (f = 0; f < 700; f++) {
        for (i = 0; i < SCOPE_N; i++) scope_buf[i] = (int16_t)(9000 * sin((i + f * 7) * 0.17) * (0.7 + 0.3 * sin(i * 0.05)));
        scope_w = 0; ui.frame = 0; vg_ty = 110 + (int32_t)(70 * sin(f / 45.0));
        if (f >= 118 && f <= 121) drums.vhits |= 1u; if (f == 121) drums.vhits |= 4u;
        vis_draw();
        if (f == 120 || f == 300 || f == 520 || f == 650) { char n[40]; sprintf(n, "/tmp/game%u.rgb", f); shotf(n); fprintf(stderr, "f=%u y=%d sc=%u dead=%u en=%d ob=%d\n", f, vg_y, vg_score, vg_dead, vg_en[0].on+vg_en[1].on, vg_ob[0].on+vg_ob[1].on+vg_ob[2].on); }
    }
    vg_die(); for (k = 0; k < 8; k++) { vis_draw(); } shotf("/tmp/gamedead.rgb");
    return 0;
}
