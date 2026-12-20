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
    static int32_t buf[FS * 8];
    FILE *jf = fopen("/tmp/vid/jobs.txt", "r");
    char line[8192], kit[32];
    uint32_t jn = 0;
    host_tracks_init();
    memset(&drums, 0, sizeof drums);
    drums.set = -2;
    song.g[G_DRLVL] = 100;
    while (fgets(line, sizeof line, jf)) {
        double t0, dur, sd; uint32_t cols, sw, k, i, n = 0, total, st;
        static const uint8_t VEL[4] = {100, 45, 70, 120};
        char *p, *sp; int kitn = -1; static uint32_t ev_t[64]; static char *ev_s[64];
        int32_t out[CTL * 2];
        if (line[0] != 'J') continue;
        sscanf(line, "J %31s %lf %lf %lf %u %u", kit, &t0, &dur, &sd, &cols, &sw);
        for (k = 0; k < DRUM_KITS; k++) if (!strcmp(DRUM_KIT_NAMES[k], kit)) kitn = (int)k;
        if (kitn < 0) { printf("no kit %s\n", kit); return 1; }
        if (!fgets(line, sizeof line, jf)) break;
        sp = line;
        for (i = 0; i < cols; i++) {
            char *e = strchr(sp, ';'); *e = 0; ev_s[i] = sp; sp = e + 1;
            ev_t[i] = (uint32_t)((i * sd + ((sw > 50 && (i & 1)) ? (sw - 50) / 100.0 * sd : 0)) * FS);
        }
        total = (uint32_t)(dur * FS) + FS * 5 / 4;
        memset(drums.v, 0, sizeof drums.v); drums.tail[0] = drums.tail[1] = 0;
        TDRUM->p[P_E0] = (int16_t)kitn; TDRUM->p[P_MUTE] = 0;
        for (i = 0; i < total; i += CTL) {
            for (k = 0; k < cols; k++) if (ev_t[k] >= i && ev_t[k] < i + CTL) {
                char *q = ev_s[k]; strtoul(q, &q, 10);
                while (*q == ',') { uint32_t ln = strtoul(q + 1, &q, 10); uint32_t lv = strtoul(q + 1, &q, 10);
                    trk_note_on(TDRUM, LANE_NOTE[ln & 15u], VEL[lv & 3u]); }
            }
            mix_block(out, CTL);
            for (st = 0; st < CTL && n < FS * 8u; st++) buf[n++] = (out[2 * st] + out[2 * st + 1]) / 2;
        }
        { char path[200]; static int jx; snprintf(path, sizeof path, "/tmp/vid/seg/%02d.raw", jx++);
          FILE *o = fopen(path, "wb"); fwrite(&t0, 8, 1, o); fwrite(&n, 4, 1, o); fwrite(buf, 4, n, o); fclose(o); }
    }
    return 0;
}
