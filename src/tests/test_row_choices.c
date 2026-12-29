/* The values of a row and its settings: each value turns exactly its own setting on and is read back, for rows that begin at 0 and for one that begins
   at 1 with a value in the middle that no setting stands for (Race Difficulty: 2 is the game's own). */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static const char *const NAMES[] = { "a", "b", "c", "d" };
static int g_cfg[4], g_on[4], file[4], writes;
static int cfg_index(const char *name) { for (int i = 0; i < 4; i++) if (!strcmp(NAMES[i], name)) return i; return -1; }
static int cfg_set(const char *name, int v) { file[cfg_index(name)] = v; writes++; return 0; }
#include "row_choices.h"
int main(void) {
    static const struct { struct orow r; int low, high; const char *on[5]; } T[] = {   /* on: the setting of each value */
        { { .cfg = { "a" } }, 0, 1, { "", "a" } }, { { .cfg = { "a", "b" } }, 0, 2, { "", "a", "b" } }, { { .cfg = { "a", "b", "c", "d" } }, 0, 4, { "", "a", "b", "c", "d" } },
        { { .cfg = { "a", "b", "c" }, .none = 2 }, 1, 4, { NULL, "a", "", "b", "c" } }, { { .cfg = { "a", "b" }, .none = 1 }, 1, 3, { NULL, "", "a", "b" } },
        { { .cfg = { "a", "b" }, .none = 3 }, 1, 3, { NULL, "a", "b", "" } },
    };
    for (size_t t = 0; t < sizeof T / sizeof T[0]; t++) {
        const struct orow *r = &T[t].r;
        assert(or_low(r) == T[t].low && or_high(r) == T[t].high);
        memset(g_cfg, 0, sizeof g_cfg);
        assert(or_stored(r) == r->none);                  /* a new settings.txt */
        for (int from = T[t].low; from <= T[t].high; from++) for (int v = T[t].low; v <= T[t].high; v++) {
            assert(!or_store(r, from, 1)); writes = 0; assert(!or_store(r, v, 1) && or_stored(r) == v && writes <= 2 && (writes != 0) == (v != from));
            for (int i = 0; i < 4; i++) { int on = !strcmp(T[t].on[v], NAMES[i]); assert(g_cfg[i] == on && g_on[i] == on && file[i] == on); }
        }
        or_store(r, r->none, 1);
    }
    g_cfg[1] = g_cfg[2] = 1; assert(or_stored(&T[3].r) == 3);   /* two on in a file somebody wrote by hand: the first counts */
    printf("row choices: every value has its setting\n");
    return 0;
}
