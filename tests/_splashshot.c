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
    uint32_t k;
    panel = PANEL_DEFAULT; layers_init();
    for (k = 0; k < 56; k++) {
        uint32_t n = k < 8 ? k : 7, ph = k < 8 ? 0 : k - 8;
        lcd_fill(0, 0, 240, 240, C_BLACK); barf_splash_draw(0); bb_name_draw(n, ph);
        if (k >= 7) { cv_begin(240, 12, C_BLACK); cv_text((240 - text_w(&FONT_S, "DRUM MACHINE")) / 2, 0, &FONT_S, "DRUM MACHINE", RGB(50, 130, 65)); bb_stars(216, 12); cv_blit(0, 216u); }
        char nm[40]; sprintf(nm, "/tmp/sf%02u.rgb", k); shotf(nm);
    }
    return 0;
}
