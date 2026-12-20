/* SPDX-License-Identifier: GPL-3.0-only */
/* SLOOP 2.4: the full-screen visualiser. On HOME (the TRACKS screen), HOME tapped opens it; HOME again or
 * any page closes it; SELECT steps through the twelve styles (the name shows a second); a layer held shows
 * its screen as ever, then the visualiser comes back. The keys, PLAY and REC work as always.
 *   1 OSCILLOSCOPE  2 SPECTRUM  3 SPECTROGRAM  4 LISSAJOUS  5 VU METERS  6 CIRCLE
 *   7 TAPE  8 LCD  9 BOUNCE  10 ORBIT  11 WIRES  12 DANCERS  13 ABDUCTION (a saucer and its beam, pumping)
 * It reads what the audio already leaves for the UI: the scope buffers (audio.c, the mix at 22 kHz, left and
 * right, as if MASTER were all the way up: the picture does not follow the volume knob, even at 0), the tracks' peaks (fx.c / drums.c, as the TRACKS meters read them), the notes that started
 * (voice.c vis_hit) and the transport clock. Everything is drawn in the main loop, every other frame, in two
 * bands of 120 rows (the canvas holds 124): no cost to the audio. */
#define VIS_N 12u
/* the styles in the order SELECT shows them (the game first); vis_style is the position, VST the style */
static const uint8_t VIS_ORD[VIS_N] = {12, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
#define VST VIS_ORD[vis_style % VIS_N]
static const char *const VIS_NAME[VIS_N] = {"UFO GAME", "OSCILLOSCOPE", "SPECTRUM", "SPECTROGRAM", "LISSAJOUS", "VU METERS",
                                            "CIRCLE", "TAPE", "LCD", "BOUNCE", "ORBIT", "WIRES"};
/* vis_on, vis_shown_last, vis_name_t: ui_draw.c; vis_style: panel.c (kept with the settings) */
#define VIS_FFT 512u
#define VIS_SG_W 48u                                /* spectrogram: 48 columns of 5 px, 72 rows of 3 px */
#define VIS_SG_H 72u
static int16_t vis_re[VIS_FFT] __attribute__((section(".pool"))), vis_im[VIS_FFT] __attribute__((section(".pool")));
#include "scratch.h"                                /* sloop-lab: this frame's scope snapshot, in the shared scratch */
#define vis_l (main_scratch.vis[0])
#define vis_r (main_scratch.vis[1])
_Static_assert(sizeof main_scratch.vis[0] == VIS_FFT * sizeof(int16_t), "the scratch holds the snapshot");
static uint8_t vis_sg[VIS_SG_H][VIS_SG_W] __attribute__((section(".pool")));
static uint8_t vis_lj[3][256][2];                   /* Lissajous: the last three frames' points */
static struct {
    int32_t scale, ljscale, peak;                   /* auto-scales (smoothed peaks), this frame's peak */
    int16_t bar[32], cap[32], capv[32];             /* spectrum: bars, caps and their fall speed (0..1000) */
    int16_t vu[5], pk[5], pkt[5];                   /* VU: tracks + master, peak holds */
    int16_t lvl[5];                                 /* the tracks' levels (0..1000) this frame, the master */
    int16_t bh[4], bv[4];                           /* BOUNCE: height and speed (1/256 units) */
    uint8_t flash[4], kick;                         /* frames since a note started (0 = none) / a kick, fading */
    int16_t wamp[4];                                /* WIRES: each string's swing (0..1000) */
    uint8_t wn[4];                                  /* its wave count (from the note) */
    uint32_t free_q8, last_ms, wph;                 /* beats (1/256) when stopped; the wires' phase */
    uint8_t lj_n;
} vs;
/* the spectrum's 32 bands: bins of the 512-point FFT at 22 050 Hz (43 Hz each), 40 Hz .. 10 kHz */
static const uint8_t VIS_EDGE[33] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 21, 25, 29, 35,
                                     41, 49, 58, 69, 82, 98, 116, 138, 164, 195, 232};

static int vis_shown(void) { return vis_on && !ui.home && !ui.menu && cur_page()->scope == SC_TRK; }
static void vis_open(void)
{
    vis_on = 1;
    vis_name_t = 30;
    ui.force = 1;
}
static int32_t isin(uint32_t a) { return SINE[a & 1023u]; }          /* a: 1024 a turn; Q15 */
static int32_t icos(uint32_t a) { return SINE[(a + 256u) & 1023u]; }
static uint16_t mix565(uint16_t a, uint16_t b, int32_t k)              /* a -> b, k 0..256 */
{
    int32_t r = (a >> 11) + ((((b >> 11) - (a >> 11)) * k) >> 8);
    int32_t g = ((a >> 5) & 63) + (((((b >> 5) & 63) - ((a >> 5) & 63)) * k) >> 8);
    int32_t bl = (a & 31) + ((((b & 31) - (a & 31)) * k) >> 8);
    return (uint16_t)(r << 11 | g << 5 | bl);
}
/* |x| (Q15) -> 0..1000 over 48 dB (8 log2: 6 dB a step of 8) */
static int32_t vis_lvl(int32_t a)
{
    int32_t lg = 0, v;
    if (a < 0)
        a = -a;
    if (a < 16)
        return 0;
    while ((a >> lg) > 1)
        lg++;
    v = lg * 8 + (((a << 3) >> lg) & 7);           /* 120 = 0 dB */
    return clamp((v - 56) * 1000 / 64, 0, 1000);
}

/* ---- drawing helpers (canvas coordinates; cv_oy picks the band) ---- */
static void vis_ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)
{
    int32_t y;
    if (rx < 1 || ry < 1)
        return;
    for (y = -ry; y <= ry; y++) {
        int32_t w = 0;
        while (w <= rx && (w * w) * (ry * ry) + (y * y) * (rx * rx) <= (rx * rx) * (ry * ry))
            w++;
        if (w)
            cv_rect(cx - w + 1, cy + y, 2 * w - 1, 1, c);
    }
}
static void vis_circle(int32_t cx, int32_t cy, int32_t r, uint16_t c)  /* an outline */
{
    int32_t x = r, y = 0, e = 1 - r;
    while (x >= y) {
        cv_pset(cx + x, cy + y, c), cv_pset(cx - x, cy + y, c), cv_pset(cx + x, cy - y, c), cv_pset(cx - x, cy - y, c);
        cv_pset(cx + y, cy + x, c), cv_pset(cx - y, cy + x, c), cv_pset(cx + y, cy - x, c), cv_pset(cx - y, cy - x, c);
        y++;
        if (e < 0)
            e += 2 * y + 1;
        else
            e += 2 * (y - --x) + 1;
    }
}
static void vis_thick(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)   /* 2 px */
{
    cv_line(x0, y0, x1, y1, c);
    cv_line(x0, y0 + 1, x1, y1 + 1, c);
}
/* a polygon, points in 1/16 px (n <= 8), filled by scan lines (even-odd) inside the band */
static void vis_poly(const int32_t *px, const int32_t *py, uint32_t n, uint16_t c)
{
    int32_t y0 = 0x7FFFFFFF, y1 = -0x7FFFFFFF, y;
    uint32_t i;
    for (i = 0; i < n; i++) {
        if (py[i] < y0) y0 = py[i];
        if (py[i] > y1) y1 = py[i];
    }
    y0 = y0 >> 4;
    y1 = (y1 + 15) >> 4;
    if (y0 < -cv_oy) y0 = -cv_oy;
    if (y1 > (int32_t)cv_h - cv_oy) y1 = (int32_t)cv_h - cv_oy;
    for (y = y0; y < y1; y++) {
        int32_t xs[8], m = 0, sy = y * 16 + 8, a, b;
        for (i = 0; i < n && m < 8; i++) {
            uint32_t j = (i + 1u) % n;
            if ((py[i] <= sy && py[j] > sy) || (py[j] <= sy && py[i] > sy))
                xs[m++] = px[i] + (sy - py[i]) * (px[j] - px[i]) / (py[j] - py[i]);
        }
        for (a = 1; a < m; a++)                     /* (a few points: insertion sort) */
            for (b = a; b > 0 && xs[b - 1] > xs[b]; b--) {
                int32_t t = xs[b]; xs[b] = xs[b - 1]; xs[b - 1] = t;
            }
        for (a = 0; a + 1 < m; a += 2)
            cv_rect((xs[a] + 8) >> 4, y, ((xs[a + 1] + 8) >> 4) - ((xs[a] + 8) >> 4), 1, c);
    }
}
/* a seven-segment digit, the unlit segments faintly there (an LCD) */
static void vis_seg(int32_t x, int32_t y, int32_t w, int32_t h, int32_t t, int ch, uint16_t c)
{
    static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};   /* gfedcba */
    uint32_t m = ch >= 0 && ch <= 9 ? SEG[ch] : 0u;
    int32_t hh = h / 2;
    uint16_t off = te_gray(RGB(18, 18, 21));
    cv_rect(x + t, y, w - 2 * t, t, m & 0x01 ? c : off);
    cv_rect(x + w - t, y + t, t, hh - t, m & 0x02 ? c : off);
    cv_rect(x + w - t, y + hh, t, hh - t, m & 0x04 ? c : off);
    cv_rect(x + t, y + h - t, w - 2 * t, t, m & 0x08 ? c : off);
    cv_rect(x, y + hh, t, hh - t, m & 0x10 ? c : off);
    cv_rect(x, y + t, t, hh - t, m & 0x20 ? c : off);
    cv_rect(x + t, y + hh - t / 2, w - 2 * t, t, m & 0x40 ? c : off);
}

/* ---- the frame's data ---- */
/* beats since PLAY in 1/256 (stopped: a free count at the tempo, for what moves anyway) */
static uint32_t vis_beat_q8(void)
{
    if (song.playing)
        return clk_beat * 256u + clk_pos / (BEAT_U / 256u);
    return vs.free_q8;
}
static void vis_fft(void)
{
    uint32_t i, j = 0, bit, len;
    for (i = 0; i < VIS_FFT; i++) {                 /* Hann window */
        int32_t w = (32768 - icos(i * 2u)) >> 1;
        vis_re[i] = (int16_t)((vis_l[i] * w) >> 15);
        vis_im[i] = 0;
    }
    for (i = 1; i < VIS_FFT; i++) {                 /* bit reversal */
        for (bit = VIS_FFT >> 1; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            int16_t t = vis_re[i]; vis_re[i] = vis_re[j]; vis_re[j] = t;
        }
    }
    for (len = 2; len <= VIS_FFT; len <<= 1) {      /* radix 2, halved each stage (no overflow) */
        uint32_t half = len >> 1, k;
        for (i = 0; i < VIS_FFT; i += len)
            for (k = 0; k < half; k++) {
                uint32_t a = i + k, b = a + half, ix = k * (1024u / len);
                int32_t wr = icos(ix), wi = -isin(ix);
                int32_t tr = (vis_re[b] * wr - vis_im[b] * wi) >> 15, ti = (vis_re[b] * wi + vis_im[b] * wr) >> 15;
                int32_t ar = vis_re[a], ai = vis_im[a];
                vis_re[b] = (int16_t)((ar - tr) >> 1);
                vis_im[b] = (int16_t)((ai - ti) >> 1);
                vis_re[a] = (int16_t)((ar + tr) >> 1);
                vis_im[a] = (int16_t)((ai + ti) >> 1);
            }
    }
}
/* the 32 bands of the last FFT, 0..1000 (60 dB under a full-scale sine) */
static void vis_bands(int16_t *out)
{
    uint32_t k, i;
    for (k = 0; k < 32u; k++) {
        int32_t m = 0, lg = 0, v;
        for (i = VIS_EDGE[k]; i < VIS_EDGE[k + 1] && i < VIS_FFT / 2u; i++) {
            int32_t a = vis_re[i] < 0 ? -vis_re[i] : vis_re[i], b = vis_im[i] < 0 ? -vis_im[i] : vis_im[i];
            int32_t mag = a > b ? a + b / 2 : b + a / 2;
            if (mag > m)
                m = mag;
        }
        if (m < 2) {
            out[k] = 0;
            continue;
        }
        while ((m >> lg) > 1)
            lg++;
        v = lg * 8 + (((m << 3) >> lg) & 7);        /* a full-scale sine: ~104 */
        out[k] = (int16_t)clamp((v - 24) * 1000 / 80, 0, 1000);
    }
}

static void vis_update(void)
{
    uint32_t i, w, hit, now = fm1_ms;
    int32_t pk[4] = {0, 0, 0, 0}, mpk = 0;
    /* the scope: the last 512 frames (left, right) */
    w = scope_w;
    for (i = 0; i < VIS_FFT; i++) {
        vis_l[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        vis_r[i] = scope_bufr[(w + i) & (SCOPE_N - 1u)];
        if (vis_l[i] > mpk) mpk = vis_l[i];
        if (-vis_l[i] > mpk) mpk = -vis_l[i];
    }
    /* the tracks' peaks since the last look (as the TRACKS meters take them) and the notes that started */
    fm1_irq_off();
    pk[0] = drums.peak[0];                          /* BARFBEAT: two channels, 0 BEAT and 1 PERCUSSION */
    drums.peak[0] = 0;
    pk[1] = drums.peak[1];
    drums.peak[1] = 0;
    hit = vis_hit;
    vis_hit = 0;
    if (vis_kick_hit) {
        vis_kick_hit = 0;
        vs.kick = 255;
    }
    fm1_irq_on();
    for (i = 0; i < 4u; i++) {
        uint32_t ti = i ? DRUM2 : TRK_DRUM;
        int32_t v = i < 2u && trk_level(ti) && !trk[ti].p[P_MUTE] ? vis_lvl(pk[i]) : 0;   /* (as the TRACKS meters) */
        vs.lvl[i] = (int16_t)v;
        if (i < 2u && (hit >> (ti & 3u)) & 1u) {
            vs.flash[i] = 8;
            vs.wn[i] = (uint8_t)(2u + vis_note[ti & 3u] % 12u / 2u);
            if (vs.wamp[i] < 1000) vs.wamp[i] = 1000;
            if (vs.bh[i] < 8 * 256)                 /* BOUNCE: a kick, unless already high up */
                vs.bv[i] = (int16_t)(3 * 256 + 51 * (int32_t)i);
        } else if (vs.flash[i]) {
            vs.flash[i]--;
        }
        vs.wamp[i] = (int16_t)(vs.wamp[i] > v ? vs.wamp[i] - (vs.wamp[i] - v) / 6 - 4 : v);
        if (vs.wamp[i] < 0) vs.wamp[i] = 0;
        /* BOUNCE physics: gravity, a bounce off the floor */
        vs.bv[i] = (int16_t)(vs.bv[i] - 56);
        vs.bh[i] = (int16_t)clamp(vs.bh[i] + vs.bv[i], 0, 34 * 256);
        if (!vs.bh[i] && vs.bv[i] < 0)
            vs.bv[i] = (int16_t)(vs.bv[i] < -256 ? -vs.bv[i] * 35 / 100 : 0);
    }
    vs.lvl[4] = (int16_t)vis_lvl(mpk);
    vs.kick = (uint8_t)(vs.kick > 20 ? vs.kick - 20 : 0);
    /* the free beat count (stopped) */
    {
        uint32_t dt = now - vs.last_ms;
        vs.last_ms = now;
        if (dt > 200u) dt = 200u;
        vs.free_q8 += dt * (uint32_t)song.g[G_BPM] * 256u / 60000u;
    }
    vs.wph += 37u;
    vs.peak = mpk;
    {                                               /* the wave's scale follows the peak */
        int32_t target = mpk < 1600 ? 1600 : mpk;
        vs.scale += (target - vs.scale) / 5;
    }
    switch (VST) {
    case 1: case 2: {
        int16_t b[32];
        vis_fft();
        vis_bands(b);
        if (VST == 1) {
            for (i = 0; i < 32u; i++) {
                int32_t bar = vs.bar[i] - vs.bar[i] * 18 / 100;
                vs.bar[i] = (int16_t)(b[i] > bar ? b[i] : bar);
                if (vs.bar[i] >= vs.cap[i]) {
                    vs.cap[i] = vs.bar[i];
                    vs.capv[i] = 0;
                } else {
                    vs.capv[i] = (int16_t)(vs.capv[i] + 4);
                    vs.cap[i] = (int16_t)(vs.cap[i] > vs.capv[i] ? vs.cap[i] - vs.capv[i] : 0);
                }
            }
        } else {                                    /* spectrogram: the new row on top */
            for (i = VIS_SG_H - 1u; i; i--)            /* (no memmove here: row by row, from the bottom) */
                memcpy(vis_sg[i], vis_sg[i - 1u], VIS_SG_W);
            for (i = 0; i < VIS_SG_W; i++) {
                uint32_t p = i * 31u * 16u / (VIS_SG_W - 1u), k = p >> 4, f = p & 15u;
                int32_t v = k < 31u ? (b[k] * (int32_t)(16u - f) + b[k + 1u] * (int32_t)f) / 16 : b[31];
                vis_sg[0][i] = (uint8_t)(v * 255 / 1000);
            }
        }
        break;
    }
    case 3: {                                       /* Lissajous: L-R across, L+R up; three frames kept */
        int32_t m = 1;
        uint8_t (*p)[2];
        for (i = 0; i < VIS_FFT; i += 2u) {
            int32_t s = vis_l[i] + vis_r[i];
            if (s < 0) s = -s;
            if (s > m) m = s;
        }
        if (m < 3000) m = 3000;
        vs.ljscale += (m - vs.ljscale) / 5;
        if (vs.ljscale < 1) vs.ljscale = 1;
        vs.lj_n = (uint8_t)((vs.lj_n + 1u) % 3u);
        p = vis_lj[vs.lj_n];
        for (i = 0; i < 256u; i++) {
            int32_t l = vis_l[i * 2u], r = vis_r[i * 2u];
            p[i][0] = (uint8_t)clamp(120 + (l - r) * 170 / vs.ljscale, 0, 239);
            p[i][1] = (uint8_t)clamp(120 - (l + r) * 95 / vs.ljscale, 0, 239);
        }
        break;
    }
    case 4:                                         /* VU: fall 3 % a frame, peaks held a second */
        for (i = 0; i < 5u; i++) {
            int32_t v = vs.lvl[i];
            vs.vu[i] = (int16_t)(v > vs.vu[i] - 30 ? v : vs.vu[i] - 30);
            if (v >= vs.pk[i]) {
                vs.pk[i] = (int16_t)v;
                vs.pkt[i] = 0;
            } else if (++vs.pkt[i] > 30) {
                vs.pk[i] = (int16_t)(vs.pk[i] > 20 ? vs.pk[i] - 20 : 0);
            }
        }
        break;
    case 11:                                        /* SLOOP: the sail's bands and the dial fall slowly */
        for (i = 0; i < 5u; i++)
            vs.vu[i] = (int16_t)(vs.lvl[i] > vs.vu[i] - 30 ? vs.lvl[i] : vs.vu[i] - 30);
        break;
    default:
        break;
    }
}

/* ---- the styles (each draws the whole screen; called once per band) ---- */
static void vis_scope(void)
{
    uint32_t i0 = 0, i;
    int32_t py = 0;
    for (i = 1; i + 240u < VIS_FFT; i++)            /* a rising zero crossing: the wave stands still */
        if (vis_l[i - 1u] < 0 && vis_l[i] >= 0) {
            i0 = i;
            break;
        }
    cv_rect(0, 120, 240, 1, C_LINE);
    for (i = 0; i < 240u; i += 40u)
        cv_rect((int32_t)i, 116, 1, 9, C_LINE);
    for (i = 0; i < 240u; i++) {
        int32_t y = 120 - vis_l[i0 + i] * 100 / (vs.scale ? vs.scale : 1);
        y = clamp(y, 2, 237);
        if (i) {
            cv_line((int32_t)i - 1, py - 1, (int32_t)i, y - 1, TE_DIM[0]);
            cv_line((int32_t)i - 1, py + 2, (int32_t)i, y + 2, TE_DIM[0]);
            vis_thick((int32_t)i - 1, py, (int32_t)i, y, TE_COL[0]);
        }
        py = y;
    }
}
static void vis_spectrum(void)
{
    uint32_t k;
    for (k = 0; k < 32u; k++) {
        int32_t x0 = 4 + (int32_t)k * 7, h = vs.bar[k] * 210 / 1000, y, cy = 232 - vs.cap[k] * 210 / 1000;
        for (y = 232; y > 232 - h; y -= 4)          /* LED segments */
            cv_rect(x0, y - 2, 5, 3, TE_COL[k / 8u]);
        cv_rect(x0, cy - 1, 5, 2, C_WHITE);
    }
}
static uint16_t vis_heat(uint32_t v)               /* 0..255: black, blue, green, yellow, white */
{
    static const uint16_t ST[5] = {RGB(0, 0, 0), RGB(40, 124, 255), RGB(30, 204, 112), RGB(255, 198, 24), RGB(255, 255, 255)};
    static const uint8_t AT[5] = {0, 77, 140, 204, 255};
    uint32_t k;
    v = (v + ((v * v) >> 8)) >> 1;                  /* (quiet parts a little darker: about v^1.4) */
    for (k = 1; k < 5u && v > AT[k]; k++)
        ;
    if (k >= 5u)
        return ST[4];
    return mix565(ST[k - 1u], ST[k], (int32_t)((v - AT[k - 1u]) * 256u / (AT[k] - AT[k - 1u])));
}
static void vis_spectrogram(void)
{
    uint32_t r, c;
    for (r = 0; r < VIS_SG_H; r++) {
        int32_t y = 24 + (int32_t)r * 3;
        if (y + 3 <= -cv_oy || y >= (int32_t)cv_h - cv_oy)
            continue;
        for (c = 0; c < VIS_SG_W; c++)
            if (vis_sg[r][c] > 8u)
                cv_rect((int32_t)c * 5, y, 5, 3, vis_heat(vis_sg[r][c]));
    }
    cv_text(2, 2, &FONT_S, "40", C_DIM);
    cv_text(30, 2, &FONT_S, "200", C_DIM);
    cv_text(132, 2, &FONT_S, "1k", C_DIM);
    cv_text(196, 2, &FONT_S, "4k", C_DIM);
}
static void vis_lissajous(void)
{
    uint32_t f, i;
    static const uint16_t COLS[3] = {RGB(10, 66, 38), RGB(20, 136, 76), RGB(30, 204, 112)};
    cv_rect(120, 30, 1, 180, C_LINE);
    cv_rect(30, 120, 180, 1, C_LINE);
    for (f = 0; f < 3u; f++) {                      /* the oldest first, dimmest */
        const uint8_t (*p)[2] = vis_lj[(vs.lj_n + 1u + f) % 3u];
        for (i = 0; i < 256u; i++)
            cv_pset(p[i][0], p[i][1], COLS[f]);
    }
    cv_text(116, 4, &FONT_S, "M", C_DIM);
    cv_text(6, 112, &FONT_S, "L", C_DIM);
    cv_text(226, 112, &FONT_S, "R", C_DIM);
}
#define VCH_COL(i) ((i) ? TE_COL[0] : TE_COL[3])          /* BARFBEAT's two channels: BEAT orange, PERCUSSION blue */
static void vis_meters(void)
{
    uint32_t i, k;
    static const char *const NM[3] = {"BEAT", "PERC", "MAIN"};
    for (i = 0; i < 3u; i++) {
        uint32_t m = i < 2u ? i : 4u;
        int32_t x0 = 24 + (int32_t)i * 70, on = vs.vu[m] * 24 / 1000, pk = vs.pk[m] * 24 / 1000;
        uint16_t c = i < 2u ? VCH_COL(i) : C_WHITE;
        for (k = 0; k < 24u; k++) {
            int32_t y = 206 - (int32_t)k * 8;
            uint16_t col = (int32_t)k < on ? (k < 18u ? c : k < 22u ? TE_COL[2] : RGB(255, 44, 52)) : TE_G1;
            if ((int32_t)k == pk && pk > 0)
                col = C_WHITE;
            cv_rect(x0, y - 5, 54, 6, col);
        }
        cv_text(x0 + 27 - text_w(&FONT_S, NM[i]) / 2, 216, &FONT_S, NM[i], c);
    }
}
#include "barf_splash.h"
/* the BARFWARE face (rows 44..168, columns 52..196 of the picture, without the name) centred on cx, cy, scaled to sx / sy
 * percent, its four greys tinted (hue 0 orange, 1 blue) and flashing white with k (0..255) */
/* the classic alien head (a wide dome tapering to a small chin) with big slanted almond eyes and a tiny mouth.
 * (cx, cy) the middle, rx half the width, ry half the height; skin, lite the highlight; eye the eye colour; open the mouth */
static void vis_head(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t skin, uint16_t lite, uint16_t eye, int32_t open)
{
    int32_t y;
    for (y = -ry; y <= ry; y++) {
        int32_t t = y * 100 / ry, w = 0, hw;                   /* -100 top .. +100 chin */
        if (t < 10) {                                           /* the dome: an ellipse */
            int32_t u = (t - 10) * 100 / 110;                   /* -100 .. 0 */
            while (w <= rx && (w * w) * 10000 + (u * u) * (rx * rx) <= 10000 * (rx * rx))
                w++;
            hw = w;
        } else {                                                /* the jaw: narrows to the chin */
            int32_t f = 100 - (t - 10) * 100 / 90;              /* 100 .. 0 */
            { int32_t q = 0; while ((q + 1) * (q + 1) <= f * 100) q++; hw = rx * (q * 65 + f * 35) / 10000; }
        }
        if (hw > 0)
            cv_rect(cx - hw + 1, cy + y, 2 * hw - 1, 1, skin);
    }
    {   /* each eye: a big almond, tilted down towards the nose */
        int32_t eh = ry * 17 / 100 + 1, el = rx * 32 / 100 + 1, ex = rx * 45 / 100, ey = ry * 8 / 100;
        for (y = -eh; y <= eh; y++) {
            int32_t w = 0, sh = y * el * 7 / (eh * 10);
            while (w <= el && (w * w) * (eh * eh) + (y * y) * (el * el) <= (el * el) * (eh * eh))
                w++;
            if (w > 0) {
                cv_rect(cx - ex - w + 1 + sh, cy + ey + y, 2 * w - 1, 1, eye);
                cv_rect(cx + ex - w + 1 - sh, cy + ey + y, 2 * w - 1, 1, eye);
            }
        }
    }
        if (open > 0)
        vis_ellipse(cx, cy + ry * 62 / 100, rx * 10 / 100 + 1, ry * 5 / 100 + 1, lite);   /* a hit: a little mouth */
}
/* the home screen's saucer (ui_studio.c), the same pixels, drawn m times as big: dome, hull in colour uc, the little green
 * pilot, black outline. It stands in for every alien head. */
static void vis_ufo_m(int32_t ux, int32_t uy, uint16_t uc, int32_t m)
{
    static const int8_t HW[6] = {9, 14, 17, 17, 14, 9}, DW[6] = {3, 5, 6, 7, 7, 8};
    int32_t k;
#define UR(x, y, w, h, c) cv_rect(ux + (x) * m, uy + (y) * m, (w) * m, (h) * m, c)
    for (k = 0; k < 6; k++) {
        UR(-DW[k] - 1, -9 + k, DW[k] * 2 + 3, 1, C_BLACK);
        UR(-HW[k] - 1, -3 + k, HW[k] * 2 + 3, 1, C_BLACK);
    }
    UR(-4, -10, 9, 1, C_BLACK);
    UR(-8, 3, 17, 1, C_BLACK);
    for (k = 0; k < 6; k++) {
        UR(-DW[k], -9 + k, DW[k] * 2 + 1, 1, RGB(150, 225, 255));
        UR(-HW[k], -3 + k, HW[k] * 2 + 1, 1, k < 2 ? C_WHITE : uc);
    }
    UR(-3, -8, 7, 5, RGB(96, 214, 42));
    UR(-2, -7, 2, 2, C_BLACK);
    UR(1, -7, 2, 2, C_BLACK);
    for (k = -12; k <= 12; k += 6)
        UR(k - 1, 0, 3, 1, C_BLACK);
    for (k = -9; k <= 9; k += 6)
        UR(k, 0, 1, 1, C_WHITE);
#undef UR
}
static void vis_face_xy(int32_t cx, int32_t cy, int32_t sx, int32_t sy, uint32_t k, uint32_t hue)
{   /* the visualisers' old alien head is the home UFO now: sx picks its size, k flashes its hull white on a hit */
    int32_t m = sx < 30 ? 1 : sx < 52 ? 2 : sx < 75 ? 3 : 4;
    (void)sy;
    vis_ufo_m(cx, cy, mix565(VCH_COL(hue), C_WHITE, (int32_t)k / 2), m);
}
static void vis_face(int32_t sc, uint32_t k)
{
    vis_face_xy(120, 120, sc, sc, k, 0);
}
static void vis_ring(void)
{
    int32_t k = vs.kick, r0 = 52 + k * 18 / 255, sc = vs.peak > vs.scale ? vs.peak : vs.scale;
    int32_t px = 0, py = 0, i;
    vis_face(58 + k * 10 / 255, (uint32_t)k);
    for (i = 0; i <= 180; i++) {                    /* the wave round the ring, 2 degrees a point */
        uint32_t a = (uint32_t)(i % 180) * 1024u / 180u, j = 20u + (uint32_t)(i % 180) * 2u;
        int32_t s = (vis_l[j - 2u] + vis_l[j - 1u] + vis_l[j] + vis_l[j + 1u] + vis_l[j + 2u]) / 5;
        int32_t rr = r0 + s * 20 / (sc > 1600 ? sc : 1600), x = 120 + ((icos(a) * rr) >> 15), y = 120 + ((isin(a) * rr) >> 15);
        if (i) {
            cv_line(px, py - 1, x, y - 1, RGB(120, 40, 10));
            cv_line(px, py + 2, x, y + 2, RGB(120, 40, 10));
            vis_thick(px, py, x, y, TE_COL[3]);
        }
        px = x, py = y;
    }
}
static void vis_tape(void)
{
    uint32_t bq = vis_beat_q8(), s;
    int32_t prog = (int32_t)((song.playing ? clk_beat * 256u + clk_pos / (BEAT_U / 256u) : 0u) % (118u * 256u)) * 1000 /
                   (118 * 256);                     /* the tape runs one reel to the other in a minute or so */
    char b[12];
    for (s = 0; s < 2u; s++) {
        int32_t cx = s ? 176 : 64, fill = s ? prog : 1000 - prog, rr = 26 + fill * 22 / 1000, k;
        vis_ellipse(cx, 110, rr, rr, te_gray(RGB(40, 40, 46)));
        vis_circle(cx, 110, 22, C_WHITE);
        vis_circle(cx, 110, 21, C_WHITE);
        for (k = 0; k < 3; k++) {                   /* three spokes, a quarter turn a beat (playing) */
            uint32_t a = (song.playing ? bq : 0u) + (uint32_t)k * 341u;
            vis_thick(cx, 110, cx + ((icos(a) * 20) >> 15), 110 + ((isin(a) * 20) >> 15), C_WHITE);
        }
        vis_ellipse(cx, 110, 5, 5, TE_COL[3]);
    }
    cv_line(60, 158, 120, 196, C_DIM);
    cv_line(120, 196, 180, 158, C_DIM);
    cv_rect(104, 190, 33, 17, TE_COL[3]);           /* the head, the level passing it */
    for (s = 0; s < 9u; s++) {
        int32_t d = (int32_t)s - 4, h = vs.lvl[4] * 30 * (5 - (d < 0 ? -d : d)) / 5000;
        cv_rect(84 + (int32_t)s * 8, 186 - h, 5, h, s == 4u ? TE_COL[3] : C_HI);
    }
    s = song.playing ? clk_beat : 0u;
    b[0] = (char)('0' + (s / 4u + 1u) / 100u % 10u);
    b[1] = (char)('0' + (s / 4u + 1u) / 10u % 10u);
    b[2] = (char)('0' + (s / 4u + 1u) % 10u);
    b[3] = '.';
    b[4] = (char)('1' + s % 4u);
    b[5] = 0;
    cv_text(8, 24, &FONT_S, b, C_WHITE);
    fmt_int(b, song.g[G_BPM]);
    cv_text(232 - text_w(&FONT_S, b), 24, &FONT_S, b, TE_COL[3]);
    cv_text(8, 220, &FONT_S, "tape", C_DIM);
}
static void vis_lcd(void)
{
    uint32_t bpm = (uint32_t)song.g[G_BPM], beat = song.playing ? clk_beat : 0u, bar = beat / 4u + 1u, k, i;
    vis_seg(18, 30, 44, 76, 7, bpm >= 100u ? (int)(bpm / 100u) : -1, C_WHITE);
    vis_seg(74, 30, 44, 76, 7, (int)(bpm / 10u % 10u), C_WHITE);
    vis_seg(130, 30, 44, 76, 7, (int)(bpm % 10u), C_WHITE);
    cv_text(190, 90, &FONT_S, "bpm", C_DIM);
    vis_seg(18, 124, 26, 46, 5, bar >= 10u ? (int)(bar / 10u % 10u) : -1, TE_COL[3]);
    vis_seg(52, 124, 26, 46, 5, (int)(bar % 10u), TE_COL[3]);
    cv_rect(88, 164, 5, 6, TE_COL[3]);
    vis_seg(100, 124, 26, 46, 5, (int)(beat % 4u + 1u), TE_COL[3]);
    for (k = 0; k < 4u; k++)
        vis_ellipse(154 + (int32_t)k * 22, 144, 8, 8, song.playing && beat % 4u == k ? TE_COL[3] : te_gray(RGB(40, 40, 46)));
    for (i = 0; i < 2u; i++)
        for (k = 0; k < 14u; k++)
            cv_rect(18 + (int32_t)k * 15, 190 + (int32_t)i * 20, 13, 14,
                    (int32_t)k < vs.lvl[i] * 14 / 1000 + (vs.lvl[i] > 0) ? VCH_COL(i) : te_gray(RGB(30, 30, 34)));
}
static void vis_bounce(void)
{
    uint32_t i;
    static const char *const NM[2] = {"BEAT", "PERC"};
    for (i = 0; i < 2u; i++) {                      /* the face bounces: BEAT orange, PERCUSSION blue */
        int32_t x = 72 + (int32_t)i * 96, h = vs.bh[i], y = 186 - h * 40 / 2560, sh = 30 - h / 256;
        int32_t sq = h < 512 && vs.bv[i] < 0 ? 12 : 0;   /* squashed as it lands */
        vis_ellipse(x, 214, sh < 6 ? 6 : sh, 4, te_gray(RGB(30, 30, 34)));
        vis_face_xy(x, y + sq / 2, 40 + sq, 40 - sq, vs.flash[i] ? 200u : 0u, i);
        cv_text(x - text_w(&FONT_S, NM[i]) / 2, 222, &FONT_S, NM[i], VCH_COL(i));
    }
    cv_rect(8, 218, 224, 2, C_LINE);
}
static void vis_saucer(int32_t cx, int32_t cy, int32_t w, uint16_t c);
static uint32_t vk_t;
static void vis_orbit(void)
{
    static const uint8_t RAD[2] = {72, 104}, PER[2] = {2, 4};
    uint32_t bq = vis_beat_q8(), i, k;
    int32_t fs = 92 + vs.lvl[4] * 10 / 1000;
    vis_face_xy(120, 120, fs, fs, (uint32_t)vs.kick, 0);       /* the face in the middle, out to the first orbit */
    for (i = 0; i < 2u; i++) {
        uint32_t a = (bq * 4u / PER[i]) - 256u;     /* a turn = 1024: per beats, from the top */
        int32_t pr = 5 + vs.lvl[i] * 9 / 1000;
        vis_circle(120, 120, RAD[i], te_gray(RGB(36, 36, 42)));
        for (k = 1; k < 7u; k++) {                  /* its trail */
            uint32_t ak = a - k * 13u;
            vis_ellipse(120 + ((icos(ak) * RAD[i]) >> 15), 120 + ((isin(ak) * RAD[i]) >> 15), 2, 2,
                        mix565(VCH_COL(i), 0, (int32_t)(60u + k * 196u / 7u)));
        }
        vis_saucer(120 + ((icos(a) * RAD[i]) >> 15), 120 + ((isin(a) * RAD[i]) >> 15), pr + 5, VCH_COL(i));
    }
}
static void vis_wires(void)
{
    uint32_t i, x;
    for (i = 0; i < 2u; i++) {
        int32_t y0 = 78 + (int32_t)i * 96, amp = vs.wamp[i] * 34 / 1000, py = y0;
        const char *lab = i ? "PERC" : "BEAT";
        for (x = 0; x < 240u; x += 2u) {           /* a standing wave: the string's shape x its swing */
            uint32_t a = x * 512u / 240u, cyc = i == 0u ? 8u : vs.wn[i] ? vs.wn[i] : 2u;   /* sin(pi x / L) */
            int32_t env = isin(a), wv = isin(x * cyc * 1024u / 240u + vs.wph * (3u + i));
            int32_t y = y0 - (((env * wv) >> 15) * amp >> 15);
            if (x)
                vis_thick((int32_t)x - 2, py, (int32_t)x, y, VCH_COL(i));
            py = y;
        }
        vis_ellipse(4, y0, 4, 4, C_WHITE);
        vis_ellipse(236, y0, 4, 4, C_WHITE);
        cv_text(10, y0 - 30, &FONT_S, lab, VCH_COL(i));
    }
}
/* ALIEN ABDUCTION theme. A flying saucer: a glass dome, a hull in colour c with black lights, a black outline; w = half the hull */
static void vis_saucer(int32_t cx, int32_t cy, int32_t w, uint16_t c)
{
    int32_t i;
    vis_ellipse(cx, cy - w / 3, w * 45 / 100 + 1, w * 38 / 100 + 1, C_BLACK);
    vis_ellipse(cx, cy - w / 3, w * 45 / 100, w * 38 / 100, RGB(150, 225, 255));
    vis_ellipse(cx, cy - w * 28 / 100, w / 7 + 1, w / 7 + 1, RGB(104, 188, 56));
    vis_ellipse(cx, cy, w + 2, w / 3 + 2, C_BLACK);
    vis_ellipse(cx, cy, w, w / 3, c);
    for (i = -2; i <= 2; i++)
        cv_rect(cx + i * w * 36 / 100 - 1, cy - 1, 3, 3, i & 1 ? C_BLACK : C_WHITE);
}
/* behind every style: the night sky, stars twinkling, and a small saucer drifting by */
static void vis_space_bg(void)
{
    uint32_t k;
    int32_t ux = (int32_t)((vk_t / 2u) % 300u) - 30, uy = 36 + (isin(vk_t * 14u) >> 12);
    for (k = 0; k < 70u; k++) {
        uint32_t h = (k + 1u) * 2654435761u, b = ((h >> 29) + (vk_t >> 3) + k) & 3u;
        int32_t sx = (int32_t)((h >> 8) % 238u) + 1, sy = (int32_t)((h >> 18) % 236u) + 2;
        cv_rect(sx, sy, 1 + (int32_t)((h >> 5) & 1u), 1, b == 0u ? RGB(120, 150, 125) : b == 1u ? RGB(70, 95, 80) : RGB(36, 52, 42));
    }
    vis_saucer(ux, uy, 11, RGB(40, 90, 50));
}
/* DRUM KIT (BARFBEAT): the kit drawn as a pixel drum kit, each piece lighting up when it is hit; the cymbals and the
 * hi-hat shake and settle. vz_lit: a light per drum lane, 255 at a hit, fading */
static uint8_t vk_lit[16];
static uint32_t dn_step, dn_hot;
static void vis_kit_update(void)
{
    uint32_t l, h = drums.vhits;
    drums.vhits = 0;
    vk_t++;
    for (l = 0; l < 16u; l++) {
        if (h & (1u << l))
            vk_lit[l] = 255;
        else
            vk_lit[l] = (uint8_t)(vk_lit[l] - (vk_lit[l] >> 2) - (vk_lit[l] ? 1 : 0));
    }
    {   /* DANCERS: a new move on every fresh kick or snare; idling, a slow step of their own */
        uint32_t fresh = vk_lit[0] > 240u || vk_lit[2] > 240u;
        if ((fresh && !dn_hot) || (!song.playing && (vk_t & 31u) == 0u))
            dn_step++;
        dn_hot = fresh;
    }
}
/* RAT FINK style: thick black outlines, flat bright colours, a hit squashes and bounces the drum, throws an impact
 * burst, and the kick is a bug eye whose pupil blows wide */
/* the kit takes the screen's tone (the palette setting): every grey is that colour at that brightness; the alien stays green */
#define VK_TONE RGB(60, 90, 235)       /* the free blue kit */
#define VK_HI mix565(VK_TONE, C_WHITE, 70)
#define vk_tn(v) mix565(RGB(0, 0, 0), VK_TONE, (v))
#define VK_SKIN RGB(96, 214, 42)
#define VK_INK RGB(6, 6, 8)          /* (the outlines: near black) */
static void vk_ink(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)   /* a flat shape with a black outline */
{
    vis_ellipse(cx, cy, rx + 2, ry + 2, VK_INK);
    vis_ellipse(cx, cy, rx, ry, c);
}
static void vk_burst(int32_t cx, int32_t cy, int32_t r, uint32_t lit)              /* the POW: jagged rays while the hit is fresh */
{
    int32_t i, n = 10;
    if (lit < 120u)
        return;
    for (i = 0; i < n; i++) {
        int32_t a = i * 1024 / n + (int32_t)(vk_t & 3u) * 9;
        int32_t rr = r + (i & 1 ? 4 : 12) * (int32_t)lit / 255;
        int32_t x0 = cx + (icos((uint32_t)a) * r) / 32768, y0 = cy + (isin((uint32_t)a) * r) / 32768;
        int32_t x1 = cx + (icos((uint32_t)a) * rr) / 32768, y1 = cy + (isin((uint32_t)a) * rr) / 32768;
        cv_line(x0, y0, x1, y1, VK_INK);
        cv_line(x0 + 1, y0, x1 + 1, y1, VK_HI);
    }
}
/* a cymbal: a bold yellow disc, a darker inner ring, an orange bell, a swing that wobbles with the hit */
static void vk_cymbal(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint32_t lit)
{
    int32_t w = (isin(vk_t * 260u) * (int32_t)lit / 255) >> 13;            /* tilt wobble */
    vk_ink(cx, cy, rx, ry + (w < 0 ? -w : w) / 2, mix565(vk_tn(180), vk_tn(255), lit));
    vis_ellipse(cx, cy, rx * 3 / 4, ry * 3 / 4, mix565(vk_tn(124), vk_tn(222), lit));
    vk_ink(cx, cy, rx / 4 + 1, ry / 3 + 1, vk_tn(230));
    cv_rect(cx - rx / 2, cy - ry / 2, rx / 2, 2, RGB(255, 250, 210));      /* the glint */
    if (((vk_t >> 3) + (uint32_t)cx) % 9u < 2u || lit > 100u) {            /* a twinkle */
        int32_t sx = cx - rx * 2 / 3, sy = cy - ry - 2;
        cv_rect(sx - 3, sy, 7, 1, VK_HI);
        cv_rect(sx, sy - 3, 1, 7, VK_HI);
    }
}
/* a drum: a bright shell in three flat bands, chrome hoop, a cream head that bulges on a hit, squash and rebound */
static void vk_drum(int32_t cx, int32_t cy, int32_t rx, int32_t ry, int32_t h, uint32_t lit, uint16_t shell)
{
    int32_t dy = (int32_t)lit * 5 / 255, st = (int32_t)lit * 3 / 255;     /* sinks and swells on the hit */
    int32_t y = cy + dy, rr = rx + st, hh = h - dy;
    vis_ellipse(cx, y + hh, rr + 2, ry + 2, VK_INK);
    cv_rect(cx - rr - 2, y, 2 * rr + 5, hh + 1, VK_INK);
    vis_ellipse(cx, y + hh, rr, ry, mix565(shell, C_BLACK, 140));
    cv_rect(cx - rr, y, 2 * rr + 1, hh + 1, mix565(shell, C_BLACK, 140));
    cv_rect(cx - rr, y, rr + rr / 3, hh + 1, shell);                       /* the lit band */
    cv_rect(cx - rr + 3, y + 1, 3, hh - 1, mix565(shell, VK_HI, 150));  /* its shine */
    vis_ellipse(cx, y + hh, rr, ry, shell);
    cv_rect(cx - rr, y, rr + rr / 3, hh, shell);
    cv_rect(cx - rr + 3, y + 1, 3, hh - 1, mix565(shell, VK_HI, 150));
    vk_ink(cx, y, rr, ry + 1, vk_tn(206));                         /* the chrome hoop */
    vis_ellipse(cx, y, rr - 3, ry - 1 > 1 ? ry - 1 : 1, mix565(vk_tn(235), vk_tn(255), lit));   /* the head */
    cv_rect(cx - rr / 2, y - ry / 2, rr / 2, 1, VK_HI);
    vk_burst(cx, y - ry, rr, lit);
}
static void vk_stand(int32_t x, int32_t y0, int32_t y1, int32_t leg)               /* a pole on a tripod, inked */
{
    uint16_t pole = vk_tn(194);
    cv_rect(x - 1, y0, 4, y1 - y0, VK_INK);
    cv_rect(x, y0, 2, y1 - y0, pole);
    cv_line(x + 1, y1, x + 1 - leg, y1 + 6, VK_INK);
    cv_line(x + 1, y1, x + 1 + leg, y1 + 6, VK_INK);
    cv_line(x + 2, y1, x + 2 + leg, y1 + 6, VK_INK);
}
static void vk_thick(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c, int32_t w)
{
    int32_t i;
    for (i = 0; i < w; i++) {
        cv_line(x0 + i, y0, x1 + i, y1, c);
        cv_line(x0, y0 + i, x1, y1 + i, c);
    }
}
/* the alien drummer: the body and head sit behind the toms (drawn first), the arms and sticks in front */
/* the beat: phase 0..1023 within a beat and the beat count; the transport's when playing, else the tempo's own clock,
 * so the drummer keeps time whether or not anything is struck */
static void vk_beat(uint32_t *ph, uint32_t *n)
{
    if (song.playing) {
        *ph = clk_pos * 1024u / BEAT_U;
        *n = clk_beat;
    } else {
        uint32_t bpm = (uint32_t)song.g[G_BPM] ? (uint32_t)song.g[G_BPM] : 120u;
        uint32_t t = fm1_ms * bpm / 60u;                                             /* in 1/1000 beats */
        *ph = (t % 1000u) * 1024u / 1000u;
        *n = t / 1000u;
    }
}
static void vk_alien_body(uint32_t kk)
{
    uint32_t ph, bn;
    int32_t bob;
    vk_beat(&ph, &bn);
    bob = (isin(vk_t * 60u) >> 13) + (int32_t)kk * 3 / 255 + (int32_t)(1023u - ph) * 3 / 1023;                  /* he nods with the beat */
    int32_t hy = 52 + bob, i;
    uint16_t skin = VK_SKIN, shirt = vk_tn(66);
    (void)skin; (void)shirt; (void)i;
    vis_ufo_m(118, hy + 30, mix565(VK_TONE, C_WHITE, (int32_t)kk), 3);                /* the UFO hovers over the kit, nodding with the beat */
}
static void vk_alien_arms(void)
{
    /* each hand goes to the hottest drum of its side: left: snare, high tom, crash; right: low tom, ride, hat */
    static const int16_t L_T[3][3] = {{46, 140, 2}, {92, 84, 10}, {58, 50, 11}};
    static const int16_t R_T[3][3] = {{146, 84, 9}, {186, 56, 12}, {24, 112, 4}};
    int32_t side, i;
    for (side = -1; side <= 1; side += 2) {
        const int16_t(*T)[3] = side < 0 ? L_T : R_T;
        int32_t sx = 118 + side * 17, sy = 80, best = 0, lit = 0, gx, gy, hx, hy, ex, ey, rx, ry, tx, ty;
        uint32_t ph, bn, e8, tl;
        for (i = 0; i < 3; i++) {
            int32_t l = vk_lit[T[i][2]];
            if (T[i][2] == 2 && vk_lit[3] > (uint32_t)l)
                l = vk_lit[3];
            if (l > lit) {
                lit = l;
                best = i;
            }
        }
        vk_beat(&ph, &bn);                                                           /* he keeps time: left on the beat, right on the off beat */
        e8 = (ph * 2u) & 1023u;
        tl = ((((ph * 2u) >> 10) & 1u) == (side < 0 ? 0u : 1u)) ? 255u - e8 * 255u / 1023u : 0u;
        if ((int32_t)tl > lit) {
            lit = (int32_t)tl;
            best = (int32_t)((bn >> 1) & 1u) ^ (side < 0 ? 0 : 1);
            if (best > 1)
                best = 1;
        }
        rx = sx + side * 30;                                                         /* resting: sticks held up and out */
        ry = sy - 34 + (isin(vk_t * 80u + (uint32_t)(side + 1) * 300u) >> 13);
        tx = T[best][0] + side * 6;                                                  /* a hit: the grip comes down */
        ty = T[best][1] - 18;
        gx = rx + (tx - rx) * lit / 255;
        gy = ry + (ty - ry) * lit / 255;
        ex = (sx + gx) / 2 + side * 8;
        ey = (sy + gy) / 2 + 10;
        vk_thick(sx, sy, ex, ey, VK_INK, 5);                                         /* the arm: a purple sleeve, green forearm */
        vk_thick(sx + 1, sy + 1, ex, ey, vk_tn(95), 3);
        vk_thick(ex, ey, gx, gy, VK_INK, 5);
        vk_thick(ex + 1, ey + 1, gx, gy, VK_SKIN, 3);
        hx = gx - side * 6;                                                          /* the stick, tip down */
        hy = gy + 18;
        vk_thick(gx, gy, hx, hy, VK_INK, 3);
        cv_line(gx, gy, hx, hy, vk_tn(237));
        vis_ellipse(gx, gy, 4, 4, VK_INK);
        vis_ellipse(gx, gy, 3, 3, VK_SKIN);                                /* the fist */
    }
}
static void vis_kit(void)
{
    /* lanes: 0 kick, 2 snare, 4 hat, 5 open hat, 9 low tom, 10 high tom, 11 crash, 12 ride */
    int32_t sh_hat = (isin(vk_t * 120u) * (int32_t)vk_lit[4] / 255) >> 13;
    int32_t sh_cr = (isin(vk_t * 70u) * (int32_t)vk_lit[11] / 255) >> 13;
    int32_t sh_rd = (isin(vk_t * 85u) * (int32_t)vk_lit[12] / 255) >> 13;
    int32_t sh_oh = (isin(vk_t * 100u) * (int32_t)vk_lit[5] / 255) >> 13;
    uint32_t sn = vk_lit[2] > vk_lit[3] ? vk_lit[2] : vk_lit[3];
    uint32_t kk = vk_lit[0] > vk_lit[1] ? vk_lit[0] : vk_lit[1];
    uint32_t ft = vk_lit[9] > vk_lit[10] ? vk_lit[9] : vk_lit[10];
    uint16_t green = vk_tn(62), orange = vk_tn(100), red = vk_tn(62);   /* black and grey lacquer */
    int32_t y, bump = (int32_t)kk * 4 / 255;
    cv_rect(0, 0, 240, 240, RGB(0, 0, 0));
    for (y = 0; y < 6; y++)                                                         /* the stage lights breathing with the beat */
        cv_rect(10 + y * 40, 40, 3, 170, mix565(RGB(0, 0, 0), vk_tn(203), 10 + (int32_t)kk / 8));
    cv_rect(0, 214, 240, 26, vk_tn(19));                                      /* the floor */
    vis_ellipse(118, 233, 108, 7, vk_tn(42));                                /* the floor shadow */
    vk_stand(57, 56, 150, 14);                                                      /* crash */
    vk_stand(185, 62, 150, 14);                                                     /* ride */
    vk_stand(23, 118, 200, 12);                                                     /* hi-hat */
    vk_stand(46, 160, 206, 12);                                                     /* snare */
    vk_cymbal(58 + sh_cr, 52 + (sh_cr >> 1), 36, 9, vk_lit[11]);                     /* crash, upper left */
    vk_cymbal(186 + sh_rd, 58 + (sh_rd >> 1), 38, 9, vk_lit[12]);                    /* ride, upper right */
    vk_cymbal(24 + sh_hat, 118 + (sh_hat >> 1), 22, 5, vk_lit[4]);                   /* hi-hat bottom */
    if (vk_lit[5])
        vk_cymbal(24 + sh_oh, 106 + (sh_oh >> 1), 22, 5, vk_lit[5]);                 /* open: the top flies up */
    else
        vk_cymbal(24 + sh_hat, 112 + (sh_hat >> 1), 22, 5, vk_lit[4]);
    vk_alien_body(kk);
    for (y = 0; y < 3; y++) {                                                       /* the floor tom's legs */
        cv_rect(180 + y * 18, 164, 4, 40, VK_INK);
        cv_rect(181 + y * 18, 164, 2, 40, vk_tn(194));
    }
    vk_drum(198, 130, 27, 10, 34, ft, green);                                       /* floor tom */
    vk_drum(46, 140, 28, 9, 18, sn, red);                                           /* snare */
    cv_line(24, 158, 68, 158, vk_tn(255));                                  /* the snare wires */
    /* the kick: big and square in front, a black shell, a thick chrome hoop, the Barfware face on a black head */
    vis_ellipse(118, 176, 60 + bump, 58 + bump, VK_INK);
    vis_ellipse(118, 176, 57 + bump, 55 + bump, vk_tn(62));
    vis_ellipse(92, 146, 22, 12, vk_tn(127));                                /* the shine on the shell */
    vis_ellipse(118, 176, 49, 49, VK_INK);
    vis_ellipse(118, 176, 47, 47, vk_tn(214));                              /* the chrome hoop */
    vis_ellipse(118, 176, 43, 43, mix565(vk_tn(20), RGB(70, 70, 86), kk));    /* the black head */
    {   /* the emblem on the kick head: a saucer, lit by the beat */
        uint16_t hc = mix565(vk_tn(150), VK_HI, kk);
        vis_saucer(118, 184, 34, hc);
        cv_rect(104, 196, 28, 3, mix565(vk_tn(60), VK_HI, kk / 2u));              /* the beam's mouth */
        cv_rect(98, 201, 40, 2, mix565(vk_tn(40), VK_HI, kk / 3u));
    }
    vk_drum(92, 90, 26, 10, 24, vk_lit[10], green);                                 /* high rack tom, on top of the kick */
    vk_drum(146, 90, 28, 10, 24, vk_lit[9], orange);                                /* low rack tom */
    vk_burst(118, 176, 52, kk);
    (void)vk_alien_arms;
    vis_ellipse(176, 226, 7, 6, mix565(vk_tn(83), VK_HI, vk_lit[7]));
    vis_ellipse(192, 226, 7, 6, mix565(vk_tn(113), VK_HI, vk_lit[13]));
    vis_ellipse(208, 226, 7, 6, mix565(vk_tn(143), VK_HI, vk_lit[14]));
    vis_ellipse(224, 226, 7, 6, mix565(vk_tn(173), VK_HI, vk_lit[15]));
}

/* GAME (BEATBARF): a side-scrolling UFO. KNOB 1 steers it up and down (the knob's position is the height it flies to); it
 * flies over houses and trees past towers, hanging pillars and mines, rival UFOs come in and shoot at it, it fires by itself.
 * Hit something and it explodes, then it starts over. The trail behind it is the waveform. The step runs once per drawn
 * frame (before the two bands); the drawing only reads. */
#define VG_GY 208
typedef struct { int16_t x, y, w, h; uint8_t t, on, c; } vg_ob_t;
typedef struct { int16_t x, y, by, cd; uint8_t on; } vg_en_t;
typedef struct { int16_t x, y, vx, vy; uint8_t on; } vg_bl_t;
typedef struct { int16_t x, y, vx, vy; uint8_t life; } vg_pt_t;
static vg_ob_t vg_ob[3];
static vg_en_t vg_en[2];
static vg_bl_t vg_bl[6], vg_sh[4];
static vg_pt_t vg_pt[32];
static int32_t vg_pulse, vg_in, vg_y = 110, vg_ty = 110, vg_gap, vg_egap = 300, vg_fire;
static uint32_t vg_sc, vg_t, vg_score, vg_best, vg_dead, vg_rng = 12345u;
static uint32_t vg_man = 255u;                                      /* frames since the knob was last turned: the autopilot flies when it is over VG_IDLE */
#define VG_IDLE 90u
static uint32_t vg_rnd(void)
{
    vg_rng = vg_rng * 1664525u + 1013904223u;
    return vg_rng >> 16;
}
static void vg_boom(int32_t x, int32_t y, uint32_t n)
{
    uint32_t i, j = 0;
    for (i = 0; i < 32u && j < n; i++)
        if (!vg_pt[i].life) {
            vg_pt[i].x = (int16_t)x;
            vg_pt[i].y = (int16_t)y;
            vg_pt[i].vx = (int16_t)((int32_t)(vg_rnd() % 13u) - 6);
            vg_pt[i].vy = (int16_t)((int32_t)(vg_rnd() % 13u) - 6);
            vg_pt[i].life = (uint8_t)(14u + vg_rnd() % 16u);
            j++;
        }
}
static void vg_reset(void)
{
    memset(vg_ob, 0, sizeof vg_ob);
    memset(vg_en, 0, sizeof vg_en);
    memset(vg_bl, 0, sizeof vg_bl);
    memset(vg_sh, 0, sizeof vg_sh);
    memset(vg_pt, 0, sizeof vg_pt);
    vg_y = vg_ty = 110;
    vg_gap = 120;
    vg_egap = 360;
    vg_score = 0;
    vg_dead = 0;
    vg_man = 255u;                      /* after a crash the autopilot flies again, until the knob is turned */
}
static void vg_die(void)
{
    vg_dead = 1;
    if (vg_score > vg_best)
        vg_best = vg_score;
    vg_boom(52, vg_y, 32u);
}
/* the autopilot: it flies itself (and shoots) until KNOB 1 is turned; a crash that is not followed by turning the knob gives
 * the flying back to it. Every frame it looks VG_H frames ahead: where each tower, pillar, mine, rival and shot will be
 * (they all move in straight lines, the rivals on their sine), which heights the UFO may not be at in each of those frames,
 * and flies the UFO's own easing (vg_ty -> vg_y) over plans of two legs (a height for the first VG_T1 frames, another for the
 * rest). The first leg of the plan that stays clear longest (and moves least) is the new target. */
#define VG_H 36
#define VG_T1 12
#define VG_NF 12
static int16_t vg_flo[VG_H + 1][VG_NF], vg_fhi[VG_H + 1][VG_NF];
static uint8_t vg_fn[VG_H + 1];
static void vg_forbid(int32_t k, int32_t lo, int32_t hi)
{
    if (vg_fn[k] < VG_NF) {
        vg_flo[k][vg_fn[k]] = (int16_t)(lo - 3);
        vg_fhi[k][vg_fn[k]++] = (int16_t)(hi + 3);
    }
}
static int32_t vg_ease(int32_t y, int32_t ty)
{
    int32_t i = (ty - y) / 3;
    return y + (i < -9 ? -9 : i > 9 ? 9 : i);
}
static int32_t vg_clear(int32_t y, int32_t k)                       /* 1 when height y is free in frame k */
{
    int32_t i;
    for (i = 0; i < vg_fn[k]; i++)
        if (y > vg_flo[k][i] && y < vg_fhi[k][i])
            return 0;
    return 1;
}
static void vg_auto(int32_t spd)
{
    int32_t k, i, c1, c2, hx = -1, hy = 0, bestv = 0x7fffffff, best = vg_y;
    memset(vg_fn, 0, sizeof vg_fn);
    for (i = 0; i < 3; i++)
        if (vg_ob[i].on)
            for (k = 1; k <= VG_H; k++) {
                int32_t x = vg_ob[i].x - spd * k;
                if (x + vg_ob[i].w < 0)
                    break;
                if (x - 12 < 52 && x + vg_ob[i].w + 12 > 52)
                    vg_forbid(k, vg_ob[i].y - 6, vg_ob[i].y + vg_ob[i].h + 8);
            }
    for (i = 0; i < 2; i++)
        if (vg_en[i].on) {
            int32_t x = vg_en[i].x;
            if (x > 90 && x < 250 && (hx < 0 || x < hx)) {              /* the nearest rival still far off: fly level with it, the lasers do the rest */
                hx = x;
                hy = vg_en[i].y;
            }
            for (k = 1; k <= VG_H; k++) {
                int32_t ey = vg_en[i].by + (isin((vg_t + (uint32_t)k + (uint32_t)i * 90u) * 9u) >> 11);
                x -= x > 170 ? 3 : 1;
                if (x < -20)
                    break;
                if (x - 10 < 64 && x + 10 > 40)
                    vg_forbid(k, ey - 17, ey + 17);
            }
        }
    for (i = 0; i < 6; i++)
        if (vg_bl[i].on)
            for (k = 1; k <= VG_H; k++) {
                int32_t x = vg_bl[i].x + vg_bl[i].vx * k, y = vg_bl[i].y + vg_bl[i].vy * k;
                if (x < -6 || y < 0 || y > VG_GY)
                    break;
                if (x > 40 && x < 66)
                    vg_forbid(k, y - 8, y + 9);
            }
    for (c1 = 28; c1 <= 196; c1 += 12) {
        int32_t y1 = vg_y, t1c = VG_H + 1, f;
        for (k = 1; k <= VG_T1; k++) {
            y1 = vg_ease(y1, c1);
            if (!vg_clear(y1, k)) {
                t1c = k;
                break;
            }
        }
        for (c2 = 28; c2 <= 196; c2 += 12) {
            int32_t y = y1, tc = t1c, cost;
            if (tc > VG_H)
                for (k = VG_T1 + 1; k <= VG_H; k++) {
                    y = vg_ease(y, c2);
                    if (!vg_clear(y, k)) {
                        tc = k;
                        break;
                    }
                }
            cost = (c1 > vg_y ? c1 - vg_y : vg_y - c1) + (c1 > 110 ? c1 - 110 : 110 - c1) / 4 + (c2 > 110 ? c2 - 110 : 110 - c2) / 8;
            if (hx >= 0)
                cost += 2 * (c1 > hy ? c1 - hy : hy - c1);
            f = (VG_H + 1 - tc) * 4000 + cost;                       /* a plan that crashes is worse the sooner it does */
            if (f < bestv) {
                bestv = f;
                best = c1;
            }
        }
    }
    vg_ty = best;
}
static void vis_game_step(void)
{
    int32_t i, j, spd = 3 + (int32_t)(vg_score / 500u > 3u ? 3u : vg_score / 500u);
    vg_t++;
    for (i = 0; i < 32; i++)                                        /* the sparks always move */
        if (vg_pt[i].life) {
            vg_pt[i].x = (int16_t)(vg_pt[i].x + vg_pt[i].vx);
            vg_pt[i].y = (int16_t)(vg_pt[i].y + vg_pt[i].vy);
            vg_pt[i].vy++;
            vg_pt[i].life--;
        }
    if (vg_dead) {
        if (++vg_dead > 80u)
            vg_reset();
        vg_in = 0;
        return;
    }
    if (vg_man < 255u)
        vg_man++;
    if (vg_man > VG_IDLE)
        vg_auto(spd);
    else
        vg_ty += vg_in * 8;
    vg_in = 0;
    vg_ty = vg_ty < 28 ? 28 : vg_ty > 196 ? 196 : vg_ty;
    i = (vg_ty - vg_y) / 3;
    vg_y += i < -9 ? -9 : i > 9 ? 9 : i;
    vg_sc += (uint32_t)spd;
    vg_score++;
    if ((vg_gap -= spd) <= 0) {                                     /* a tower, a hanging pillar or a mine */
        for (i = 0; i < 3 && vg_ob[i].on; i++) {}
        if (i < 3) {
            uint32_t t = vg_rnd() % 3u;
            vg_ob[i].on = 1;
            vg_ob[i].t = (uint8_t)t;
            vg_ob[i].c = (uint8_t)(vg_rnd() & 3u);
            vg_ob[i].x = 250;
            vg_ob[i].w = t == 2u ? 18 : 16;
            vg_ob[i].h = (int16_t)(t == 2u ? 18 : 40 + (int32_t)(vg_rnd() % 50u));
            vg_ob[i].y = (int16_t)(t == 0u ? VG_GY - vg_ob[i].h : t == 1u ? 22 : 50 + (int32_t)(vg_rnd() % 120u));
        }
        j = (int32_t)(vg_score / 20u > 40u ? 40u : vg_score / 20u);
        vg_gap = 80 + (int32_t)(vg_rnd() % 70u) - j;
    }
    for (i = 0; i < 3; i++)
        if (vg_ob[i].on) {
            vg_ob[i].x = (int16_t)(vg_ob[i].x - spd);
            if (vg_ob[i].x + vg_ob[i].w < 0)
                vg_ob[i].on = 0;
            else if (vg_ob[i].x - 12 < 52 && vg_ob[i].x + vg_ob[i].w + 12 > 52 &&
                     vg_y + 6 > vg_ob[i].y && vg_y - 8 < vg_ob[i].y + vg_ob[i].h)
                vg_die();
        }
    if (vg_score > 120u && (vg_egap -= spd) <= 0) {                 /* a rival UFO flies in */
        for (i = 0; i < 2 && vg_en[i].on; i++) {}
        if (i < 2) {
            vg_en[i].on = 1;
            vg_en[i].x = 255;
            vg_en[i].by = (int16_t)(40 + (int32_t)(vg_rnd() % 130u));
            vg_en[i].cd = 30;
        }
        vg_egap = 260 + (int32_t)(vg_rnd() % 200u) - (int32_t)(vg_score / 30u > 120u ? 120u : vg_score / 30u);
    }
    for (i = 0; i < 2; i++)
        if (vg_en[i].on) {
            vg_en_t *e = &vg_en[i];
            if (e->x > 170)
                e->x = (int16_t)(e->x - 3);
            else
                e->x = (int16_t)(e->x - 1);
            e->y = (int16_t)(e->by + (isin((vg_t + (uint32_t)i * 90u) * 9u) >> 11));
            if (e->x < -20)
                e->on = 0;
            if (e->x < 235 && --e->cd <= 0) {                       /* it shoots, aimed at where we are */
                for (j = 0; j < 6 && vg_bl[j].on; j++) {}
                if (j < 6) {
                    int32_t dd = (e->x - 52) / 5 + 1, dy;
                    if (dd < 1)
                        dd = 1;                             /* (a rival past the UFO: no divide by zero) */
                    dy = (vg_y - e->y) / dd;
                    vg_bl[j].on = 1;
                    vg_bl[j].x = (int16_t)(e->x - 10);
                    vg_bl[j].y = e->y;
                    vg_bl[j].vx = -5;
                    vg_bl[j].vy = (int16_t)(dy < -3 ? -3 : dy > 3 ? 3 : dy);
                }
                e->cd = (int16_t)(45 + (int32_t)(vg_rnd() % 35u));
            }
            if (e->on && e->x - 10 < 64 && e->x + 10 > 40 && e->y - 9 < vg_y + 8 && e->y + 9 > vg_y - 8)
                vg_die();
        }
    for (i = 0; i < 6; i++)
        if (vg_bl[i].on) {
            vg_bl[i].x = (int16_t)(vg_bl[i].x + vg_bl[i].vx);
            vg_bl[i].y = (int16_t)(vg_bl[i].y + vg_bl[i].vy);
            if (vg_bl[i].x < -6 || vg_bl[i].y < 0 || vg_bl[i].y > VG_GY)
                vg_bl[i].on = 0;
            else if (vg_bl[i].x > 40 && vg_bl[i].x < 66 && vg_bl[i].y > vg_y - 9 && vg_bl[i].y < vg_y + 8)
                vg_die();
        }
    if (vk_lit[0] == 255u || vk_lit[1] == 255u)                     /* a kick: a pulse off the back of the UFO */
        vg_pulse = 10;
    else if (vg_pulse)
        vg_pulse--;
    vg_fire++;
    if (!vg_dead && ((vk_lit[2] == 255u || vk_lit[3] == 255u || vk_lit[8] == 255u) ? vg_fire >= 2 : (!song.playing || vg_man > VG_IDLE) && vg_fire >= 10)) {
        vg_fire = 0;                                                /* a snare or clap fires a laser (stopped: it fires by itself) */
        for (i = 0; i < 4 && vg_sh[i].on; i++) {}
        if (i < 4) {
            vg_sh[i].on = 1;
            vg_sh[i].x = 68;
            vg_sh[i].y = (int16_t)vg_y;
        }
    }
    for (i = 0; i < 4; i++)
        if (vg_sh[i].on) {
            vg_sh[i].x = (int16_t)(vg_sh[i].x + 9);
            if (vg_sh[i].x > 244)
                vg_sh[i].on = 0;
            for (j = 0; j < 2 && vg_sh[i].on; j++)
                if (vg_en[j].on && vg_sh[i].x > vg_en[j].x - 12 && vg_sh[i].x < vg_en[j].x + 10 &&
                    vg_sh[i].y > vg_en[j].y - 10 && vg_sh[i].y < vg_en[j].y + 10) {
                    vg_en[j].on = 0;
                    vg_sh[i].on = 0;
                    vg_boom(vg_en[j].x, vg_en[j].y, 20u);
                    vg_score += 50u;
                }
            for (j = 0; j < 3 && vg_sh[i].on; j++)
                if (vg_ob[j].on && vg_sh[i].x > vg_ob[j].x && vg_sh[i].x < vg_ob[j].x + vg_ob[j].w &&
                    vg_sh[i].y > vg_ob[j].y && vg_sh[i].y < vg_ob[j].y + vg_ob[j].h) {
                    vg_sh[i].on = 0;
                    if (vg_ob[j].t == 2u) {                         /* a mine blows up */
                        vg_ob[j].on = 0;
                        vg_boom(vg_ob[j].x + 9, vg_ob[j].y + 9, 12u);
                        vg_score += 10u;
                    }
                }
        }
}
static const uint16_t VG_COL[4] = {RGB(60, 110, 255), RGB(40, 210, 110), RGB(255, 200, 40), RGB(170, 90, 230)};   /* blue, green, yellow, purple */
static uint16_t vg_dim(uint16_t c, int32_t k)                       /* the colour at k/256 */
{
    return mix565(C_BLACK, c, k);
}
#define vg_ufo(x, y, c) vis_ufo_m((x), (y), (c), 1)
static void vg_house(int32_t x, int32_t g, uint16_t c)              /* square: a box, a flat roof, two dark windows */
{
    cv_rect(x, g - 16, 22, 16, c);
    cv_rect(x - 2, g - 20, 26, 4, vg_dim(c, 150));
    cv_rect(x + 4, g - 10, 4, 4, C_BLACK);
    cv_rect(x + 14, g - 10, 4, 4, C_BLACK);
}
static void vg_tree(int32_t x, int32_t g, uint16_t c)               /* square: a trunk and two blocks */
{
    cv_rect(x + 5, g - 8, 3, 8, vg_dim(c, 150));
    cv_rect(x, g - 20, 14, 12, c);
    cv_rect(x + 3, g - 26, 8, 6, c);
}
static void vis_game(void)
{
    int32_t i, j, kk = vs.kick > 255 ? 255 : vs.kick;
    uint32_t c0 = vg_sc / 48u, f0 = (vg_sc >> 1) / 32u;
    for (i = 0; i < 46; i++) {                                      /* stars, two depths */
        uint32_t h = ((uint32_t)i + 1u) * 2654435761u;
        int32_t sx = (int32_t)(((h >> 8) % 240u + 240u * 8u - (vg_sc >> ((h >> 3) & 1u ? 2 : 3))) % 240u), sy = 4 + (int32_t)((h >> 18) % 196u);
        cv_rect(sx, sy, 1 + (int32_t)(h & 1u), 1, (h >> 3) & 1u ? RGB(150, 150, 160) : RGB(70, 70, 80));
    }
    cv_rect(0, VG_GY + 2, 240, 30, RGB(10, 10, 14));
    for (i = 0; i < 9; i++) {                                       /* the far city: tall, dim, slow, windows lit */
        uint32_t h = (f0 + (uint32_t)i) * 2246822519u;
        int32_t w = 14 + (int32_t)((h >> 4) % 3u) * 4, hh = 34 + (int32_t)((h >> 10) % 50u), x = i * 32 - (int32_t)((vg_sc >> 1) % 32u);
        uint16_t c = VG_COL[(h >> 20) & 3u];
        cv_rect(x, VG_GY - hh, w, hh, vg_dim(c, 90));
        for (j = VG_GY - hh + 4; j < VG_GY - 6; j += 8) {
            int32_t wx;
            for (wx = x + 3; wx < x + w - 3; wx += 6)
                if ((h >> ((uint32_t)(j + wx) & 15u)) & 1u)
                    cv_rect(wx, j, 2, 3, vg_dim(c, 210));
        }
    }
    for (i = 0; i < 6; i++) {                                       /* houses and trees go by, bright */
        uint32_t h = (c0 + (uint32_t)i) * 2654435761u, kd = (h >> 24) & 3u;
        int32_t x = i * 48 - (int32_t)(vg_sc % 48u) + (int32_t)((h >> 8) % 10u);
        uint16_t c = VG_COL[(h >> 16) & 3u];
        if (kd == 0u || kd == 3u)
            vg_house(x, VG_GY, c);
        else if (kd == 1u)
            vg_tree(x, VG_GY, c);
        else {
            vg_tree(x, VG_GY, c);
            vg_tree(x + 20, VG_GY, VG_COL[(h >> 18) & 3u]);
        }
    }
    cv_rect(0, VG_GY, 240, 2, mix565(RGB(255, 200, 40), C_WHITE, kk));          /* the ground line, pulsing on the kick */
    for (i = 0; i < 3; i++)
        if (vg_ob[i].on) {
            int32_t x = vg_ob[i].x, y = vg_ob[i].y, w = vg_ob[i].w, hh = vg_ob[i].h;
            uint16_t c = VG_COL[vg_ob[i].c & 3u];
            if (vg_ob[i].t == 2u) {                                 /* a mine: a plus of blocks, a red centre */
                cv_rect(x, y + 6, 18, 6, RGB(255, 200, 40));
                cv_rect(x + 6, y, 6, 18, RGB(255, 200, 40));
                cv_rect(x + 4, y + 4, 10, 10, RGB(255, 200, 40));
                cv_rect(x + 7, y + 7, 4, 4, (vg_t >> 2) & 1u ? RGB(255, 50, 40) : RGB(120, 20, 20));
            } else {                                                /* a tower, or a pillar hanging down */
                cv_rect(x, y, w, hh, c);
                cv_rect(x + w - 5, y, 5, hh, vg_dim(c, 140));
                for (j = 10; j < hh; j += 12)
                    cv_rect(x, y + j, w, 2, C_BLACK);
                cv_rect(x + w / 2 - 2, vg_ob[i].t == 0u ? y - 4 : y + hh, 4, 4, (vg_t >> 3) & 1u ? RGB(255, 60, 50) : RGB(110, 24, 24));
            }
        }
    for (i = 0; i < 2; i++)
        if (vg_en[i].on)
            vg_ufo(vg_en[i].x, vg_en[i].y, VG_COL[3]);
    for (i = 0; i < 6; i++)
        if (vg_bl[i].on) {
            cv_rect(vg_bl[i].x - 3, vg_bl[i].y - 2, 7, 5, RGB(255, 130, 30));
            cv_rect(vg_bl[i].x - 1, vg_bl[i].y - 1, 3, 3, C_WHITE);
        }
    for (i = 0; i < 4; i++)
        if (vg_sh[i].on)
            cv_rect(vg_sh[i].x, vg_sh[i].y - 1, 9, 3, RGB(120, 255, 255));
    if (!vg_dead && vg_pulse)                                       /* the kick: square waves pushed back off the UFO's tail */
        for (i = 0; i < 2; i++) {
            int32_t dd = (10 - vg_pulse) * 3 + i * 9, b = vg_pulse * 25 - i * 70;
            if (b > 0)
                cv_rect(34 - dd, vg_y - 5 - dd / 2, 3, 14 + dd, mix565(C_BLACK, VG_COL[0], b > 256 ? 256 : b));
        }
    if (!vg_dead) {
        for (i = 0; i < 38; i++) {                                  /* the trail, as on the home screen: flat first, then the wave */
            int32_t a = i < 13 ? 0 : i > 25 ? 12 : i - 13;
            int32_t y0 = vis_l[VIS_FFT - 1u - (uint32_t)i * 5u] * 13 * a / 12 / (vs.scale < 1 ? 1 : vs.scale);
            y0 = y0 < -13 ? -13 : y0 > 13 ? 13 : y0;
            cv_rect(38 - i, vg_y + 3 + (y0 < 0 ? y0 : 0), 1, (y0 < 0 ? -y0 : y0) + 1, mix565(C_BLACK, VG_COL[1], 255 - i * 255 / 46));
        }
        vg_ufo(52, vg_y, VG_COL[1]);
    } else if (vg_dead < 4u)
        cv_rect(52 - (30 - (int32_t)vg_dead * 5), vg_y - (30 - (int32_t)vg_dead * 5), (30 - (int32_t)vg_dead * 5) * 2, (30 - (int32_t)vg_dead * 5) * 2, C_WHITE);
    for (i = 0; i < 32; i++)
        if (vg_pt[i].life) {
            uint32_t l = vg_pt[i].life;
            cv_rect(vg_pt[i].x, vg_pt[i].y, l > 8u ? 4 : 2, l > 8u ? 4 : 2, l > 22u ? C_WHITE : l > 14u ? RGB(255, 220, 60) : l > 7u ? RGB(255, 120, 30) : RGB(170, 40, 20));
        }
    {
        char s[24], n[12];
        str_cpy(s, "SCORE ", 8);
        fmt_int(n, (int32_t)vg_score);
        str_cpy(s + 6, n, 12);
        cv_text(6, 218, &FONT_S, s, C_WHITE);
        str_cpy(s, "BEST ", 8);
        fmt_int(n, (int32_t)vg_best);
        str_cpy(s + 5, n, 12);
        cv_text(236 - text_w(&FONT_S, s), 218, &FONT_S, s, C_DIM);
        if (vg_dead > 6u)
            cv_text(120 - text_w(&FONT_L, "CRASH!") / 2, 100, &FONT_L, "CRASH!", RGB(255, 120, 30));
    }
}

/* the visualiser, every other frame: the update, then both bands */
static void vis_draw(void)
{
    uint32_t pass;
    if (!vis_shown_last || ui.force) {
        vis_shown_last = 1;
        lcd_fill(0, 0, 240, 240, C_BLACK);
    } else if (ui.frame & 1u) {
        return;
    }
    vis_update();
    vis_kit_update();
    if (VST == 12u)
        vis_game_step();
    for (pass = 0; pass < 2u; pass++) {
        cv_begin(240, 120, C_BLACK);
        cv_oy = -(int32_t)(pass * 120u);
        if (VST != 12u)
            vis_space_bg();             /* the night sky and a saucer drifting by, behind every style (the kit and the game draw their own) */
        switch (VST) {
        case 0: vis_scope(); break;
        case 1: vis_spectrum(); break;
        case 2: vis_spectrogram(); break;
        case 3: vis_lissajous(); break;
        case 4: vis_meters(); break;
        case 5: vis_ring(); break;
        case 6: vis_tape(); break;
        case 7: vis_lcd(); break;
        case 8: vis_bounce(); break;
        case 9: vis_orbit(); break;
        case 10: vis_wires(); break;
        default: vis_game(); break;
        }
        if (!pass && (vis_name_t || ui.msg_t)) {    /* the style's name a second (or a message) */
            char n[8];
            const char *s = ui.msg_t ? ui.msg : VIS_NAME[vis_style % VIS_N];
            cv_rect(0, 0, 240, 20, C_BLACK);
            cv_text(120 - text_w(&FONT_S, s) / 2, 2, &FONT_S, s, C_WHITE);
            if (!ui.msg_t) {
                fmt_int(n, (int32_t)(vis_style % VIS_N) + 1);
                str_cpy(n + str_len(n), "/12", 4);
                cv_text(4, 2, &FONT_S, n, C_DIM);
            }
        }
        cv_oy = 0;
        cv_blit(0, pass * 120u);
    }
    if (vis_name_t)
        vis_name_t--;
}
/* SELECT on the visualiser: the next / previous style (round) */
static void vis_select(int32_t s)
{
    vis_style = (uint8_t)((vis_style + (s > 0 ? 1u : VIS_N - 1u)) % VIS_N);
    vis_name_t = 30;
    ui.force = 1;
    settings_later = 1;                                 /* (kept with the settings, once stopped) */
}
/* KNOB 1 on the visualiser: it steers the game (the other knobs and styles ignore it) */
static void vis_game_knob(int32_t d)
{
    if (VST == 12u && d) {
        vg_in += d;
        vg_man = 0;                                     /* the player takes over from the autopilot */
    }
}
