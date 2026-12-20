#include <stdio.h>
#include <string.h>
#include <stdint.h>
#define NTRK 4
#define P_TFLT 0
typedef struct { int16_t p[4]; } track_t;
static track_t trk[NTRK];
static uint32_t fm1_ms;
static uint16_t fxr_len16 = 16;
#include "../firmware/src/fltrec.c"
static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); fails++; } } while (0)
int main(void)
{
    uint32_t i;
    flt_clear();
    fm1_ms = 1000; flt_touch(3, -40, 2);          /* a swell from -40 at 16th 2 to +20 at 16th 8 */
    fm1_ms = 1100; flt_touch(3, 20, 8);
    CHECK(flt_a[3][2] == -40 && flt_a[3][8] == 20, "ends");
    CHECK(flt_a[3][5] > -40 && flt_a[3][5] < 20, "ramp between");
    fm1_ms = 5000;
    for (i = 0; i < 16; i++) { trk[3].p[P_TFLT] = 99; flt_service(i); if (i == 5) CHECK(trk[3].p[P_TFLT] == flt_a[3][5], "replays"); if (i == 0) CHECK(trk[3].p[P_TFLT] == 99, "empty slot leaves it"); }
    fm1_ms = 9000; flt_touch(3, 7, 4);            /* a second pass: undo brings the first back */
    flt_swap();
    CHECK(flt_a[3][8] == 20 && flt_a[3][4] != 7, "undo");
    flt_swap();
    CHECK(flt_a[3][4] == 7, "redo");
    fm1_ms = 9100; trk[3].p[P_TFLT] = 55; flt_service(4);
    CHECK(trk[3].p[P_TFLT] == 55, "a live move wins");
    flt_clear(); CHECK(flt_a[3][8] == FLT_NONE, "clear");
    printf(fails ? "fltrec: FAILED\n" : "fltrec: all pass\n");
    return fails;
}
