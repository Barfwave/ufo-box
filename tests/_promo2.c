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


int main(void)
{
    static int32_t buf[FS * 10];
    FILE *jf = fopen("/tmp/vid/jobs_fx.txt", "r");
    char line[8192], kit[32], *sp; static char *ev_s[16]; static uint32_t ev_t[16];
    uint32_t cols = 16, i, k, n = 0, st, total, kitn = 0, b;
    static const uint8_t VEL[4] = {100, 45, 70, 120};
    int32_t out[CTL * 2];
    host_tracks_init();
    memset(&drums, 0, sizeof drums);
    drums.set = -2;
    song.g[G_DRLVL] = 100;
    song.g[G_BPM] = 120;
    fgets(line, sizeof line, jf); sscanf(line, "%31s", kit);
    for (k = 0; k < DRUM_KITS; k++) if (!strcmp(DRUM_KIT_NAMES[k], kit)) kitn = k;
    fgets(line, sizeof line, jf); sp = line;
    for (i = 0; i < cols; i++) { char *e = strchr(sp, ';'); *e = 0; ev_s[i] = sp; sp = e + 1; ev_t[i] = i * (FS / 8u); }
    memset(drums.v, 0, sizeof drums.v); drums.tail[0] = drums.tail[1] = 0;
    TDRUM->p[P_E0] = (int16_t)kitn; TDRUM->p[P_MUTE] = 0;
    memset(&punch2, 0, sizeof punch2); punch2.req = -1; punch2.cur = -1; punch2.fg = 8192;
    punch.req = -1; punch.cur = -1; punch.g = 0; punch.hold = 0;
    song.playing = 1; clk_pos = 0; clk_beat = 0;
    total = FS * 8u + FS;
    for (b = 0; b * CTL < total; b++) {
        uint32_t t = b * CTL, bar = t / (FS * 2u), inbar = t % (FS * 2u), beat = inbar / (FS / 2u);
        uint32_t stp = inbar / (FS / 8u), pos = inbar % (FS / 8u);
        int fxa = -1, fxb = -1;
        if (bar >= 1 && bar < 4) {
            if (bar == 1 && (beat == 2 || beat == 3)) fxa = PX_LPF;
            if (bar == 2) { if (beat == 1) fxa = PX_STUT; if (beat >= 2) { fxa = PX_LPF; fxb = PX_CRUSH; } }
            if (bar == 3) { if (beat == 1) fxa = PX_STUT; if (beat >= 2) { fxa = PX_LPF; fxb = PX_CRUSH; } }
        }
        punch.req = (int8_t)fxa; punch_req2 = fxb;
        if (bar < 4 && pos < CTL) {
            char *q = ev_s[stp % 16u]; strtoul(q, &q, 10);
            while (*q == ',') { uint32_t ln = strtoul(q + 1, &q, 10); uint32_t lv = strtoul(q + 1, &q, 10);
                trk_note_on(TDRUM, LANE_NOTE[ln & 15u], VEL[lv & 3u]); }
        }
        mix_block(out, CTL);
        clk_pos = (clk_pos + CTL * (uint32_t)song.g[G_BPM]) % BEAT_U;
        for (st = 0; st < CTL && n < FS * 10u; st++) buf[n++] = (out[2 * st] + out[2 * st + 1]) / 2;
    }
    { double t0 = 42.0; FILE *o = fopen("/tmp/vid/fx.raw", "wb"); fwrite(&t0, 8, 1, o); fwrite(&n, 4, 1, o); fwrite(buf, 4, n, o); fclose(o); }
    return 0;
}
