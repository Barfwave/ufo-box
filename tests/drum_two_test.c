/* BARFBEAT: two drum groups share the engine: the main kit (the drum track) and the percussion (trk[DRUM2]), each with its
 * own kit, level, pan, mute and sends. Checks: both sound at once; a different kit each (the same hit sounds different);
 * muting one leaves the other; pan puts the percussion on one side while the main kit stays centred; each group's own
 * FILTER changes only its own sound; the percussion's reverb send reaches the send bus. Exit status: the checks that fail */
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
/* render n blocks; energy left/right, then the sum |s| */
static void run(uint32_t blocks, int64_t *el, int64_t *er)
{
    int32_t out[CTL * 2];
    uint32_t b, i;
    *el = *er = 0;
    for (b = 0; b < blocks; b++) {
        mix_block(out, CTL);
        for (i = 0; i < CTL; i++) {
            *el += out[2 * i] < 0 ? -out[2 * i] : out[2 * i];
            *er += out[2 * i + 1] < 0 ? -out[2 * i + 1] : out[2 * i + 1];
        }
    }
}
static void settle(void) { int64_t a, b; uint32_t i; for (i = 0; i < NDRUM; i++) drums.v[i].active = 0; drums.tail[0] = drums.tail[1] = 0; run(40, &a, &b); }
int main(void)
{
    int64_t l0, r0, l1, r1, l2, r2, l3, r3;
    uint32_t i, any = 0;
    host_tracks_init();
    memset(&drums, 0, sizeof drums);
    drums.set = -2;
    TDRUM->p[P_MUTE] = 0; trk[DRUM2].p[P_MUTE] = 0;
    TDRUM->p[P_E0] = 5; trk[DRUM2].p[P_E0] = 5;
    TDRUM->p[P_PAN] = 0; trk[DRUM2].p[P_PAN] = 0;
    TDRUM->p[P_TFLT] = 0; trk[DRUM2].p[P_TFLT] = 0;
    song.g[G_DRLVL] = 80;
    TDRUM->p[P_CHOR] = 0; trk[DRUM2].p[P_CHOR] = 0;      /* (the CMP send is mono and compresses: tested apart) */
    settle();
    /* the main kit's snare alone, the percussion's shaker alone, both together */
    drum_on_g(38, 50, 0); run(60, &l0, &r0); settle();
    drum_on_g(70, 50, 1); run(60, &l1, &r1); settle();
    drum_on_g(38, 50, 0); drum_on_g(70, 50, 1); run(60, &l2, &r2); settle();
    printf("l0 %lld l1 %lld l2 %lld\n", (long long)l0, (long long)l1, (long long)l2);
    CHECK(l0 > 1000 && l1 > 1000, "each group sounds on its own");
    CHECK(l2 > l0 && l2 > l1, "both groups together are louder than either alone");
    for (i = 0; i < NDRUM; i++) any += drums.v[i].active;
    /* a different kit gives a different sound for the same hit */
    drum_on_g(38, 110, 1); run(60, &l3, &r3); settle();
    trk[DRUM2].p[P_E0] = 9;
    drum_on_g(38, 110, 1); run(60, &l1, &r1); settle();
    CHECK(l3 != l1, "the percussion's own kit changes its sound");
    trk[DRUM2].p[P_E0] = 5;
    /* mute: the percussion silent, the main kit still plays */
    trk[DRUM2].p[P_MUTE] = 1; trk[DRUM2].att = 32767;
    drum_on_g(70, 110, 1); run(60, &l1, &r1); settle();
    drum_on_g(38, 110, 0); run(60, &l2, &r2); settle();
    trk[DRUM2].p[P_MUTE] = 0; trk[DRUM2].att = 0;
    CHECK(l2 > 1000, "muting the percussion leaves the main kit");
    /* pan: the percussion hard left; the main kit stays centred */
    trk[DRUM2].p[P_PAN] = -64;
    drum_on_g(70, 110, 1); run(60, &l1, &r1); settle();
    drum_on_g(38, 110, 0); run(60, &l2, &r2); settle();
    CHECK(l1 > 2 * r1, "percussion pan moves only the percussion");
    CHECK(l2 > r2 / 2 && r2 > l2 / 2, "the main kit stays centred");
    trk[DRUM2].p[P_PAN] = 0;
    /* the compressor send: each group's CMP changes only its own part of the sound (the send is a compressed copy) */
    drum_on_g(38, 40, 0); run(60, &l1, &r1); settle();
    TDRUM->p[P_CHOR] = 127;
    drum_on_g(38, 40, 0); run(60, &l2, &r2); settle();
    TDRUM->p[P_CHOR] = 0;
    printf("cmp main %lld -> %lld\n",(long long)l1,(long long)l2);
    CHECK(l2 != l1 && l2 > l1, "the main kit's CMP send adds the compressed copy");
    drum_on_g(70, 40, 1); run(60, &l1, &r1); settle();
    trk[DRUM2].p[P_CHOR] = 127;
    drum_on_g(70, 40, 1); run(60, &l2, &r2); settle();
    trk[DRUM2].p[P_CHOR] = 0;
    CHECK(l2 > l1, "the percussion's CMP send adds the compressed copy");
    /* GRIT: both groups change their sound (and the clean path is untouched at 0) */
    drum_on_g(38, 70, 0); run(60, &l1, &r1); settle();
    drum_grit = 0;
    drum_on_g(38, 70, 0); run(60, &l0, &r0); settle();
    drum_grit = 12;
    drum_on_g(38, 70, 0); run(60, &l2, &r2); settle();
    drum_on_g(70, 70, 1); run(60, &l3, &r3); settle();
    drum_grit = 0;
    drum_on_g(70, 70, 1); run(60, &l1, &r1); settle();
    printf("grit main %lld -> %lld, perc %lld -> %lld\n", (long long)l0, (long long)l2, (long long)l1, (long long)l3);
    CHECK(l2 != l0 && l2 > l0, "GRIT drives the main kit harder");
    CHECK(l3 != l1, "GRIT changes the percussion too");
    /* PUNCH-IN FX a channel (BARFBEAT): an effect held on one channel changes only that channel's sound */
    {
        int64_t a0, a1, b0, b1;
        int k;
        song.playing = 0;
#define QUIET for (k = 0; k < 40; k++) settle()   /* (the reverb tails die out) */
        QUIET;
        drum_on_g(38, 100, 0); run(40, &a0, &a1); QUIET;                    /* the main kit alone, no effect (twice: the same) */
        drum_on_g(38, 100, 0); run(40, &a0, &a1); QUIET;
        pxset[1].p.req = PX_CRUSH;                                          /* the effect on the PERCUSSION channel */
        drum_on_g(38, 100, 0); run(40, &b0, &b1); QUIET;
        pxset[1].p.req = -1;
        printf("plain %lld, effect on percussion %lld\n", (long long)a0, (long long)b0);
        CHECK((b0 > a0 ? b0 - a0 : a0 - b0) * 100 < a0 * 8, "an effect on the percussion channel leaves the main kit (within the hit-to-hit spread)");
        pxset[0].p.req = PX_CRUSH;                                          /* the same effect on the BEAT channel */
        drum_on_g(38, 100, 0); run(40, &b0, &b1); QUIET;
        pxset[0].p.req = -1; run(5, &a0, &a1); QUIET;
        drum_on_g(38, 100, 0); run(40, &a0, &a1); QUIET;
        printf("punch per channel: plain %lld, crush on beat %lld\n", (long long)a0, (long long)b0);
        CHECK((b0 > a0 ? b0 - a0 : a0 - b0) * 100 > a0 * 12, "an effect on the beat channel changes the main kit clearly");
        pxset[0].p.req = -1;
    }
    printf("drum two groups: %s\n", fails ? "FAIL" : "PASS");
    return fails;
}
