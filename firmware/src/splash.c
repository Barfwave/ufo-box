/* SPDX-License-Identifier: GPL-3.0-only */
/* SLOOP boot splash: the logo (tools/gen_logo.py -> sloop_logo.h: 16 colours, RLE runs of
 * (run - 1) << 4 | colour), drawn into the canvas in bands of at most 120 rows. */
#ifndef UI_SMALL                 /* (2.7) compiled for size: not the audio path (gfx.c UI_SMALL); the host tests: nothing */
#define UI_SMALL
#endif
#ifndef FELUCCA_LOGO_TEXT       /* (2.7) 1: the boot logo as text, "S" and "LOOP" in the four track colours (4.6 KB of flash
                                 * less: tools/build.py builds so by itself when the flash is full) */
#define FELUCCA_LOGO_TEXT 0
#endif
#if FELUCCA_LOGO_TEXT
UI_SMALL static void sloop_logo_draw(uint32_t y0)
{
    static const char L[5] = {'S', 'L', 'O', 'O', 'P'};
    uint32_t i, w = text_w(&FONT_L, "SLOOP"), k = w * 3u <= 232u ? 3u : 2u, h = 32u, off, y, x;
    int32_t px = 0;
    char c[2] = {0, 0};
    cv_begin(240, h * k, C_BLACK);
    for (i = 0; i < 5u; i++) {                          /* small, at the top left: S white, L O O P the tracks' colours */
        c[0] = L[i];
        px = cv_text(px, 0, &FONT_L, c, i ? TE_COL_DEF[i - 1u] : C_WHITE);
    }
    off = (240u - w * k) / 2u;
    for (y = h * k; y-- > 0;)                           /* then k times as big, in place (from the end: nothing read is
                                                         * overwritten before) */
        for (x = w * k; x-- > 0;)
            cv_px[y * 240u + off + x] = cv_px[(y / k) * 240u + x / k];
    for (y = 0; y < h * k; y++)                         /* (the small one's left-over columns) */
        for (x = 0; x < off; x++)
            cv_px[y * 240u + x] = swap16(C_BLACK);
    cv_blit(0, y0 + 60u);
}
#else
#include "sloop_logo.h"
UI_SMALL static void sloop_logo_draw(uint32_t y0)
{
    uint32_t r0;
    for (r0 = 0; r0 < SLOOP_SPLASH_H; r0 += 120u) {
        uint32_t rows = SLOOP_SPLASH_H - r0 > 120u ? 120u : SLOOP_SPLASH_H - r0;
        uint32_t lo = r0 * SLOOP_SPLASH_W, hi = (r0 + rows) * SLOOP_SPLASH_W, pos = 0, i;
        cv_begin(SLOOP_SPLASH_W, rows, C_BLACK);
        for (i = 0; i < sizeof SLOOP_SPLASH_RLE && pos < hi; i++) {
            uint32_t run = (SLOOP_SPLASH_RLE[i] >> 4) + 1u, c = SLOOP_SPLASH_RLE[i] & 15u, p;
            if (c && pos + run > lo)
                for (p = pos < lo ? lo : pos; p < pos + run && p < hi; p++)
                    cv_px[p - lo] = swap16(SLOOP_SPLASH_PAL[c]);
            pos += run;
        }
        cv_blit((240u - SLOOP_SPLASH_W) / 2u, y0 + r0);
    }
}
#endif

/* the boot screen: the BARFWARE picture (barf_splash.h, as on the Pocket AMP) with n letters of its name */
/* the night sky behind the boot screen: stars on the black pixels of the canvas just drawn (cv_px is 240 wide, y0 = its top row) */
UI_SMALL static void bb_stars(int32_t y0, int32_t rows)
{
    static const int8_t CX[4] = {-1, 1, 0, 0}, CY[4] = {0, 0, -1, 1};
    uint32_t k, j;
    for (k = 0; k < 90u; k++) {
        uint32_t h = (k + 1u) * 2654435761u, h2 = (k + 7u) * 2246822519u;
        int32_t sx = (int32_t)((h >> 8) % 236u) + 2, sy = (int32_t)((h2 >> 9) % 238u) + 1;
        if (sy < y0 - 1 || sy > y0 + rows)
            continue;
        if (sy >= y0 && sy < y0 + rows && cv_px[(uint32_t)(sy - y0) * 240u + (uint32_t)sx] == swap16(C_BLACK))
            cv_px[(uint32_t)(sy - y0) * 240u + (uint32_t)sx] = swap16(k % 6u == 0u ? RGB(190, 255, 190) : k % 3u ? RGB(60, 130, 70) : RGB(110, 200, 120));
        if (k % 6u == 0u)
            for (j = 0; j < 4u; j++) {
                int32_t yy = sy + CY[j] - y0;
                if (yy >= 0 && yy < rows && cv_px[(uint32_t)yy * 240u + (uint32_t)(sx + CX[j])] == swap16(C_BLACK))
                    cv_px[(uint32_t)yy * 240u + (uint32_t)(sx + CX[j])] = swap16(RGB(90, 180, 100));
            }
    }
}
UI_SMALL static void barf_splash_draw(uint32_t n)
{   /* the home screen's saucer, big, over the stars */
    uint32_t pass;
    (void)n;
    for (pass = 0; pass < 2u; pass++) {
        cv_begin(240, 120, C_BLACK);
        vis_ufo_m(120, 100 - (int32_t)pass * 120, RGB(255, 120, 40), 6);
        bb_stars((int32_t)pass * 120, 120);
        cv_blit(0, pass * 120u);
    }
}
#if 0                                              /* the line-art BeatBarf screen (patch 41), kept for later */
#include "bb_logo.h"
/* BeatBarf boot screen: ALIEN ABDUCTION. The BarfWave face floats in the night sky and the name is beamed in
 * under it, a letter at a time (bob: the face hovers up and down by a few pixels). */
UI_SMALL static void bb_splash_draw(uint32_t n, int32_t bob)
{
    static const uint16_t LC[8] = {RGB(70, 140, 255), RGB(70, 215, 100), RGB(250, 215, 50), RGB(175, 100, 245),
                                   RGB(70, 140, 255), RGB(70, 215, 100), RGB(250, 215, 50), RGB(175, 100, 245)};
    uint32_t pass, k, i, w, kk, off, y, x;
    char c[2] = {0, 0};
    int32_t px = 0, ly = 22 + bob, lx = (240 - BBL_W) / 2;
    for (pass = 0; pass < 2u; pass++) {
        int32_t oy = (int32_t)pass * 120;
        uint32_t pos, ri, lo = 0, hi = 0;
        cv_begin(240, 120, C_BLACK);
        for (k = 0; k < 70u; k++) {                      /* the stars, the same every frame */
            uint32_t h = (k + 1u) * 2654435761u;
            int32_t sx0 = (int32_t)((h >> 8) % 236u) + 1, sy0 = (int32_t)((h >> 20) % 168u) + 1;
            if (sy0 >= oy && sy0 < oy + 120) {
                if (k % 6u == 0u) {
                    cv_rect(sx0 - 1, sy0 - oy, 3, 1, C_WHITE);
                    cv_rect(sx0, sy0 - 1 - oy, 1, 3, C_WHITE);
                } else
                    cv_rect(sx0, sy0 - oy, 1 + (int32_t)((h >> 3) & 1u), 1, (h >> 28) & 1u ? C_GRAY : C_DIM);
            }
        }
        lo = pass * 120u; hi = lo + 120u;                /* the face: rows ly .. ly + BBL_H of its RLE, the part in this band */
        pos = 0;
        for (ri = 0; ri < sizeof BBL_RLE; ri++) {
            uint32_t run = (BBL_RLE[ri] >> 4) + 1u, col = BBL_RLE[ri] & 15u, p;
            if (col)
                for (p = pos; p < pos + run; p++) {
                    int32_t fy = ly + (int32_t)(p / BBL_W), fx = lx + (int32_t)(p % BBL_W);
                    if (fy >= (int32_t)lo && fy < (int32_t)hi)
                        cv_px[(uint32_t)(fy - (int32_t)lo) * 240u + (uint32_t)fx] = swap16(BBL_PAL[col]);
                }
            pos += run;
        }
        cv_blit(0, pass * 120u);
    }
    w = text_w(&FONT_S, "BEATBARF");                     /* the name, big, a letter at a time, in the four knob colours */
    kk = w * 3u <= 236u ? 3u : (w * 2u <= 236u ? 2u : 1u);
    cv_begin(240, 12u * kk, C_BLACK);
    for (i = 0; i < n && i < 8u; i++) {
        c[0] = "BEATBARF"[i];
        px = cv_text(px, 0, &FONT_S, c, LC[i]);
    }
    off = (240u - w * kk) / 2u;
    for (y = 12u * kk; y-- > 0;)
        for (x = w * kk; x-- > 0;)
            cv_px[y * 240u + off + x] = cv_px[(y / kk) * 240u + x / kk];
    for (y = 0; y < 12u * kk; y++)
        for (x = 0; x < off; x++)
            cv_px[y * 240u + x] = swap16(C_BLACK);
    cv_blit(0, 166u);
    cv_begin(240, 16, C_BLACK);                         /* the brand over the logo, and what it is under the name */
    cv_text((240 - text_w(&FONT_S, "BARFWARE")) / 2, 1, &FONT_S, "BARFWARE", RGB(110, 235, 115));
    cv_blit(0, 6u);
    cv_begin(240, 16, C_BLACK);
    if (n >= 8u)
        cv_text((240 - text_w(&FONT_S, "DRUM MACHINE")) / 2, 0, &FONT_S, "DRUM MACHINE", C_GRAY);
    cv_blit(0, 208u);
}
#endif
UI_SMALL static void bb_name_draw(uint32_t n, uint32_t ph)
{   /* ph: the animation frame; each letter hovers up and down a little, a step behind its neighbour */
    static const char NM[7] = {'U', 'F', 'O', ' ', 'B', 'O', 'X'};
    uint32_t i, kc = 0, w = text_w(&FONT_S, "UFO BOX"), kk = w * 3u <= 236u ? 3u : 2u, off, y, x;
    char c[2] = {0, 0};
    int32_t px = 0;
    cv_begin(240, 14u * kk, C_BLACK);                   /* the name, big, a letter at a time (a row of room above and below) */
    for (i = 0; i < n && i < 7u; i++) {
        int32_t sv = SINE[(ph * 56u + i * 150u) & 1023u], dy = sv > 14000 ? 1 : sv < -14000 ? -1 : 0;
        c[0] = NM[i];
        px = cv_text(px, 1 + dy, &FONT_S, c, TE_COL[kc & 3u]);   /* the knobs' blue, green, yellow, orange */
        if (NM[i] != ' ')
            kc++;
    }
    off = (240u - w * kk) / 2u;
    for (y = 14u * kk; y-- > 0;)
        for (x = w * kk; x-- > 0;)
            cv_px[y * 240u + off + x] = cv_px[(y / kk) * 240u + x / kk];
    for (y = 0; y < 14u * kk; y++)
        for (x = 0; x < off; x++)
            cv_px[y * 240u + x] = swap16(C_BLACK);
    bb_stars((int32_t)(172u - kk), (int32_t)(14u * kk));
    cv_blit(0, 172u - kk);
}
UI_SMALL static void sloop_splash(void)
{
    uint32_t n;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    barf_splash_draw(0);                                /* the face */
    for (n = 0; n <= 7u; n++) {                         /* U-F-O-B-O-X */
        bb_name_draw(n, 0);
        fm1_delay_ms(n ? 110 : 250);
    }
    for (n = 0; n < 48u; n++) {                         /* then the letters hover and wobble a little */
        bb_name_draw(7, n);
        fm1_delay_ms(30);
    }
    cv_begin(240, 12, C_BLACK);                         /* and what it is */
    cv_text((240 - text_w(&FONT_S, "DRUM MACHINE")) / 2, 0, &FONT_S, "DRUM MACHINE", RGB(50, 130, 65));
    bb_stars(216, 12);
    cv_blit(0, 216u);
}
