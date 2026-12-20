/* BARFBEAT: the percussion track (part slot 2) plays its own step pattern through the sequencer, into its own drum group:
 * only group 1 voices sound, its lane lights, the main drum track stays silent, and it loops. Exit status: checks failed */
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
static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)
int main(void)
{
    int32_t out[CTL * 2];
    uint32_t b, i, c, j, g0 = 0, g1 = 0, maxidx = 0, hits13 = 0;
    host_tracks_init();
    song.g[G_BPM] = 120; song.g[G_CLOCK] = 0; song.sel = 2; song.playing = 0;
    for (c = 0; c < NTRK; c++) { steps_clear(&trk[c]); for (j = 0; j < NSTEP; j++) memset(&trk[c].dstep[j], 0, sizeof(dstep_t)); }
    TDRUM->p[P_MUTE] = 0; trk[DRUM2].p[P_MUTE] = 0;
    trk[DRUM2].p[P_SLEN] = 16; trk[DRUM2].p[P_SDIV] = 2;
    for (j = 0; j < 16; j += 4) dstep_set(&trk[DRUM2].dstep[j], 13, LV_NORM, 0);   /* a shaker on every beat */
    dstep_set(&trk[DRUM2].dstep[4], 14, LV_NORM, 0);                                /* a conga on beat 2 */
    trk[DRUM2].seq_active = 1;
    CHECK(is_drum(&trk[DRUM2]) && is_drum(TDRUM) && !is_drum(&trk[1]), "both tracks are drum tracks");
    transport_req = 1; mix_block(out, CTL);
    CHECK(song.playing, "play starts");
    for (b = 0; b < FS * 4u / CTL; b++) {
        mix_block(out, CTL);
        for (i = 0; i < NDRUM; i++)
            if (drums.v[i].active) { if (drums.grp[i]) g1++; else g0++; }
        if (trk[DRUM2].seq_idx > maxidx) maxidx = trk[DRUM2].seq_idx;
        hits13 |= (drums.vhits >> 13) & 1u;
    }
    CHECK(g1 > 0, "the percussion track's notes sound in group 1");
    CHECK(g0 == 0, "nothing sounds in the main kit's group");
    CHECK(hits13, "the shaker lane lights");
    CHECK(maxidx >= 12, "the pattern runs round its 16 steps");
    transport_req = 2; mix_block(out, CTL);
    CHECK(!song.playing, "stop");
    printf("drum percussion sequencer: %s\n", fails ? "FAIL" : "PASS");
    return fails;
}
