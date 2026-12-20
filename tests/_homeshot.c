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
    uint32_t i, k;
    panel = PANEL_DEFAULT; layers_init(); settings.palette = 4; palette_set(4);
    host_tracks_init();
    for (i = 0; i < NPART; i++) { set_engine_of(&trk[i], TRK_DEF[i][0]); apply_preset_to(&trk[i], TRK_DEF[i][1]); trk[i].engine = trk[i].eng_req; }
    go_home(); frames(2);
    for (k = 0; k < 3; k++) {
        for (i = 0; i < SCOPE_N; i++) scope_buf[i] = (int16_t)(9000 * sin(i * 0.17) * (0.7 + 0.3 * sin(i * 0.05)) + 3000 * sin(i * 0.9));
        scope_w = 0; song.playing = 1; trk[TRK_DRUM].seq_idx = 4 + k; fm1_ms += 120; ui.force = 1; frame(); for (i = 0; i < SCOPE_N; i++) scope_buf[i] = (int16_t)(9000 * sin(i * 0.17) * (0.7 + 0.3 * sin(i * 0.05)) + 3000 * sin(i * 0.9)); ui.force = 1; studio_tracks_draw(); { char n[40]; sprintf(n, "/tmp/home%u.rgb", k); shotf(n); }
    }
    return 0;
}
