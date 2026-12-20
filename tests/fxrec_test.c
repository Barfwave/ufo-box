/* FX recording bookkeeping: takes, replay by position, newest wins, undo / redo at the bar, caps */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../firmware/src/fxrec.c"
static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)
static void at(uint32_t p, int32_t *a, int32_t *b) { fxr_at(0, p, a, b); }
int main(void)
{
    int32_t a, b;
    uint32_t i;
    fxr_clear(0);
    fxr_begin(0); fxr_rec(0, 4, 8, -1); fxr_rec(0, 8, 8, 11); fxr_end(0, 12);      /* take 1: LOW from 4, + CRUSH from 8, out at 12 */
    at(0, &a, &b); CHECK(a < 0 && b < 0, "before the take: nothing");
    at(5, &a, &b); CHECK(a == 8 && b < 0, "in the take: the first effect");
    at(9, &a, &b); CHECK(a == 8 && b == 11, "in the take: both");
    at(13, &a, &b); CHECK(a < 0 && b < 0, "after: nothing");
    fxr_begin(0); fxr_rec(0, 6, 0, -1); fxr_end(0, 10);                          /* take 2: LOOP 4 from 6 to 10 */
    at(7, &a, &b); CHECK(a == 0 && b < 0, "the newest take wins on the first effect");
    at(9, &a, &b); CHECK(a == 0 && b == 11, "the older take still gives the second effect");
    fxr_undo(0);
    at(7, &a, &b); CHECK(a == 0, "undo waits for the bar line");
    fxr_bar(0);
    at(7, &a, &b); CHECK(a == 8, "undo at the bar: the older take shows again");
    fxr_redo(0); fxr_bar(0);
    at(7, &a, &b); CHECK(a == 0, "redo at the bar: the take is back");
    fxr_undo(0); fxr_undo(0); fxr_bar(0);
    at(9, &a, &b); CHECK(a < 0 && b < 0, "two presses before the bar: two takes undone");
    fxr_redo(0); fxr_bar(0);
    at(9, &a, &b); CHECK(a == 8 && b == 11, "redo one: the older take back");
    fxr_begin(0); fxr_rec(0, 2, 20, -1); fxr_end(0, 3);                          /* a new take after an undo: the undone one is gone */
    fxr_redo(0); fxr_bar(0);
    at(7, &a, &b); CHECK(a == 8, "after a new take the undone one cannot come back");
    for (i = 0; i < 20u; i++) { fxr_begin(0); fxr_rec(0, i % 16u, 1, -1); fxr_end(0, i % 16u + 1u); }
    CHECK(fxr_takes(&fxr_s[0]) <= FXR_TAKES && fxr_s[0].n <= FXR_N, "history is capped");
    fxr_clear(0);
    at(5, &a, &b); CHECK(a < 0 && b < 0 && fxr_s[0].n == 0, "clear: empty");
    fxr_begin(1); fxr_rec(1, 3, 5, -1); fxr_end(1, 9);                    /* the percussion channel has its own */
    at(4, &a, &b); CHECK(a < 0, "the beat channel does not hear the percussion take");
    { int32_t pa, pb; fxr_at(1, 4, &pa, &pb); CHECK(pa == 5, "the percussion channel replays its own take"); }
    fxr_clear(1); { int32_t pa, pb; fxr_at(1, 4, &pa, &pb); CHECK(pa < 0, "clearing one channel"); }
    printf("fxrec: %s\n", fails ? "FAIL" : "PASS");
    return fails;
}
