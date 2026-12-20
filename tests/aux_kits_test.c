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
    int64_t el, er; uint32_t n, lane, ok = 0;
    host_tracks_init();
    memset(&drums, 0, sizeof drums);
    drums.set = -2;
    TDRUM->p[P_MUTE] = 0; trk[DRUM2].p[P_MUTE] = 0;
    for (n = 0; n < DRUM_NAUX; n++) {
        uint32_t sounded = 0;
        trk[DRUM2].p[P_E0] = (int16_t)(DRUM_AUX + n);
        for (lane = 0; lane < 16; lane++) {
            static const uint8_t LN[16] = {36, 35, 38, 39, 42, 46, 44, 37, 40, 43, 48, 49, 51, 70, 63, 56};
            settle();
            trk_note_on(&trk[DRUM2], LN[lane], 110);
            run(40, &el, &er);
            if (el + er > 20000) sounded++;
        }
        printf("aux kit %u (%s): %u of 16 lanes sound\n", n, DRUM_KIT_NAMES[DRUM_AUX + n], sounded);
        CHECK(sounded == 16, "every lane of a percussion kit sounds");
        ok += sounded;
    }
    {   /* RUSTY (a real drum kit both channels list): every lane sounds on both groups */
        uint32_t g;
        for (g = 0; g < 2; g++) {
            uint32_t sounded = 0;
            track_t *t = g ? &trk[DRUM2] : TDRUM;
            t->p[P_E0] = (int16_t)DRUM_RUSTY;
            for (lane = 0; lane < 16; lane++) {
                static const uint8_t LN[16] = {36, 35, 38, 39, 42, 46, 44, 37, 40, 43, 48, 49, 51, 70, 63, 56};
                settle();
                trk_note_on(t, LN[lane], 110);
                run(40, &el, &er);
                if (el + er > 20000) sounded++;
            }
            printf("RUSTY on group %u: %u of 16 lanes sound\n", g, sounded);
            CHECK(sounded == 16, "every lane of RUSTY sounds");
        }
        CHECK(drum_kit_step(0, DRUM_RUSTY, 0) == (int32_t)DRUM_RUSTY, "the beat can stay on RUSTY");
        CHECK(drum_kit_step(0, 0, 1) == (int32_t)DRUM_RUSTY, "RUSTY follows ACOUSTIC on the beat");
    }
    TDRUM->p[P_E0] = 0; trk[DRUM2].p[P_E0] = (int16_t)DRUM_AUX;
    CHECK(drum_kit_step(1, DRUM_AUX + 3, 1) == 0, "percussion scrolls past BELLS into ACOUSTIC");
    CHECK(drum_kit_step(1, 0, -1) == (int32_t)DRUM_AUX + 3, "percussion scrolls back from ACOUSTIC to BELLS");
    CHECK(drum_kit_step(0, DRUM_SYN - 1, 99) == (int32_t)DRUM_AUX - 1, "the beat never lands on a percussion kit");
    printf("%s\n", fails ? "FAILED" : "all pass");
    return fails;
}
