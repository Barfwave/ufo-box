/* not a test: a two-bar beat on each kit as a WAV (argv[1] = output folder) */
#define FELUCCA_ARRANGER 1
#define main hostsim_main
#include "hostsim.c"
#undef main
#define PROJ_HOST 1
static uint32_t trk_def_engine(uint32_t i) { return i < NPART ? i : 0; }
#include "../firmware/src/project.c"
static struct { uint8_t force; } ui;
static uint8_t sync_reload;
#include "../firmware/src/arranger_scene.c"
static void wr(const char *path, const int32_t *x, uint32_t n)
{
    FILE *f = fopen(path, "wb");
    uint32_t i, data = n * 2u, rate = FS, v;
    int32_t pk = 1;
    int16_t s;
    for (i = 0; i < n; i++) { int32_t a = x[i] < 0 ? -x[i] : x[i]; if (a > pk) pk = a; }
    fwrite("RIFF", 1, 4, f); v = 36 + data; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    v = 16; fwrite(&v, 4, 1, f); s = 1; fwrite(&s, 2, 1, f); fwrite(&s, 2, 1, f);
    fwrite(&rate, 4, 1, f); v = rate * 2; fwrite(&v, 4, 1, f); s = 2; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    for (i = 0; i < n; i++) { s = (int16_t)((int64_t)x[i] * 29000 / pk); fwrite(&s, 2, 1, f); }
    fclose(f);
}
int main(int argc, char **argv)
{
    static const uint8_t FAV[16] = {0, 4, 5, 6, 10, 12, 13, 15, 17, 22, 29, 33, 0, 1, 2, 3};
    static int32_t buf[FS * 8];
    uint32_t q, st, i;
    const uint32_t step = FS * 15u / 100u;      /* a 16th at 100 BPM (0.15 s) */
    host_tracks_init();
    memset(&drums, 0, sizeof drums);
    drums.set = -2;
    song.g[G_DRLVL] = 100;
    for (q = 0; q < 16; q++) {
        uint32_t kit = q < 12 ? FAV[q] : DRUM_AUX + (q - 12), total = step * 32u + FS, n = 0;
        char p[300];
        int32_t out[CTL * 2];
        memset(drums.v, 0, sizeof drums.v);
        drums.tail[0] = drums.tail[1] = 0;
        TDRUM->p[P_E0] = (int16_t)kit; trk[DRUM2].p[P_E0] = (int16_t)kit;
        TDRUM->p[P_MUTE] = 0; trk[DRUM2].p[P_MUTE] = 0;
        trk[DRUM2].p[P_LEVEL] = 100;
        for (i = 0; i < total; i += CTL) {
            uint32_t s2 = i / step, on = (i % step) < CTL;
            track_t *t = q < 12 ? TDRUM : &trk[DRUM2];
            if (on) {
                st = s2 % 32u;
                if (q < 12) {
                    if (st == 0 || st == 7 || st == 10 || st == 16 || st == 23 || st == 26) trk_note_on(t, 36, 115);
                    if (st == 8 || st == 24) trk_note_on(t, 38, 115);
                    if (st == 24) trk_note_on(t, 39, 90);
                    if (st < 28 && st % 2 == 0 && st != 14) trk_note_on(t, 42, st % 4 ? 70 : 95);
                    if (st == 14) trk_note_on(t, 46, 95);
                    if (st == 28) trk_note_on(t, 48, 105);
                    if (st == 29) trk_note_on(t, 48, 100);
                    if (st == 30) trk_note_on(t, 43, 105);
                    if (st == 31) trk_note_on(t, 43, 110);
                    if (st == 0) trk_note_on(t, 49, 100);
                } else {
                    static const uint8_t LN[16] = {36, 35, 38, 39, 42, 46, 44, 37, 40, 43, 48, 49, 51, 70, 63, 56};
                    if (st % 2 == 0) trk_note_on(t, LN[(st / 2u * 3u) % 6u + (st % 8 == 0 ? 0 : 4)], 100 - (st % 4) * 10);
                    if (st % 8 == 6) trk_note_on(t, LN[8 + (st / 8u) % 8u], 105);
                    if (st == 12 || st == 28) trk_note_on(t, LN[11 + (st / 16u) % 5u], 110);
                }
            }
            mix_block(out, CTL);
            for (st = 0; st < CTL && n < FS * 8u; st++) buf[n++] = (out[2 * st] + out[2 * st + 1]) / 2;
        }
        snprintf(p, sizeof p, "%s/%02u-%s.wav", argc > 1 ? argv[1] : ".", q + 1, DRUM_KIT_NAMES[kit]);
        wr(p, buf, n);
        printf("%s\n", p);
    }
    return 0;
}
