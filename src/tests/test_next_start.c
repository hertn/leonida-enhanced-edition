/* needs: gV */
/* next_start.h on a simulated game: Leonida loaded again into a game that has been running, with every row changed since. The rows are read out of
   vipatch.c, so a new row that counts from the next start is in here by itself. */
#define _GNU_SOURCE
#include <assert.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
#include "this_build.h"
#define OWN_RVA   0xE800000u
#define OWN_MARK  0xE83F200u
#define OWN_MAGIC 0x4b4f4b434f4c424full
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static uint8_t *image;
static uint64_t g_base = 0x400000;
static pid_t g_pid = 1;
static int g_on[N_GROUPS], g_cfg[N_GROUPS], g_late, g_only_tab, g_again, block, said;
static void lg(const char *f, ...) { (void)f; said++; }
static void notify(const char *f, ...) { (void)f; assert(0); }
static int phys_rw(uint64_t va, void *b, size_t n, int wr);
static int own_gone(pid_t pid) { (void)pid; return 0; }
static int cfg_index(const char *name) { for (int i = 0; i < N_GROUPS; i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
static int hexb(const char *h, uint8_t *o, int max) { int n = 0; unsigned v; while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; } return n; }
#include "tab_base.h"
#include "names_site.h"
static int phys_rw(uint64_t va, void *b, size_t n, int wr) {
    uint32_t rva = (uint32_t)(va - g_base);
    if (wr) { assert(rva == CAP_SITE && n == 8); memcpy(image + rva, b, n); return 0; }   /* it only reads the game, but for the borrowed jump */
    if (rva >= OWN_RVA && !block) return -1;
    memcpy(b, image + rva, n); return 0;
}
static int group_state(uint64_t base, const struct pgroup *g) {
    int orig = 0, done = 0;
    for (int i = 0; i < g->n; i++) {
        static uint8_t o[2048], w[2048], c[2048];
        hexb(g->l[i].orig, o, sizeof o); line_new(base, &g->l[i], w, sizeof w);
        if (phys_rw(base + g->l[i].rva, c, g->l[i].n, 0)) return S_FAIL;
        orig += !memcmp(c, o, g->l[i].n); done += !memcmp(c, w, g->l[i].n);
    }
    return orig == g->n ? S_ORIG : done == g->n ? S_DONE : S_MIXED;
}
#include "live_code.h"
#include "cave_guard.h"
static int in_own(const struct pgroup *g) { for (int i = 0; i < g->n; i++) if (g->l[i].rva >= OWN_RVA) return 1; return 0; }
static struct { const char *name; int cfg; } TOG[16];
static struct { const char *cfg[2]; int (*get)(void); } OROWS[128];
static int NTOG, NOR;
static int live_row(void) { return 0; }
#include "next_start.h"
#pragma GCC diagnostic pop

static void rows_read(void) {
    FILE *f = fopen("vipatch.c", "r"); char b[1024]; int in = 0; assert(f);
    while (fgets(b, sizeof b, f)) {
        if (strstr(b, " TOG[] = {")) in = 1; else if (strstr(b, " OROWS[] = {")) in = 2; else if (!strncmp(b, "};", 2)) in = 0;
        else if (in == 1) {
            char *e = strstr(b, " },"), *q; assert(e); q = memrchr(b, '"', (size_t)(e - b)); *q = 0; TOG[NTOG].cfg = atoi(q + 2); TOG[NTOG++].name = strdup(strrchr(b, '"') + 1);
        } else if (in == 2) {
            char l[2048]; snprintf(l, sizeof l, "%s", b); while (!strstr(l, " },\n") && fgets(b, sizeof b, f)) strncat(l, b, sizeof l - strlen(l) - 1);
            char *o = strstr(strchr(l, '{') + 1, "{ "), *c = strchr(o, '}'); assert(o && c); int k = 0; OROWS[NOR].get = strstr(c, "NULL, NULL },") ? NULL : live_row;
            *c = 0;
            for (char *t = strtok(o + 2, ","); t; t = strtok(NULL, ",")) { char *q = strchr(t, '"'); if (strstr(t, "_FACES(") || strstr(t, "_HAIRS") || strstr(t, "_BEARDS")) continue; assert(k < 2); if (!q) { assert(strstr(t, "SWITCHED")); OROWS[NOR].cfg[k++] = "On / off messages"; continue; } char *z = strchr(q + 1, '"'); *z = 0; OROWS[NOR].cfg[k++] = strdup(q + 1); }
            NOR++;
        }
    }
    fclose(f);
}
static void lines_put(const struct pgroup *g, int on) { for (int i = 0; i < g->n; i++) { static uint8_t b[2048]; if (on) line_new(g_base, &g->l[i], b, sizeof b); else hexb(g->l[i].orig, b, sizeof b); memcpy(image + g->l[i].rva, b, g->l[i].n); } }
static void game(void) {                                       /* running, with FOV in it since its start */
    for (int i = 0; i < N_GROUPS; i++) if (supported_setting(&GROUPS[i])) lines_put(&GROUPS[i], 0);
    memset(g_on, 0, sizeof g_on); memset(image + HZ_GOT, 0, 8); memset(image + OWN_MARK, 0, 8);
    lines_put(&GROUPS[cfg_index("FOV")], 1); g_on[cfg_index("FOV")] = 1; g_late = block = 1; g_only_tab = 0;
}
static void load(void) { said = 0; memcpy(g_cfg, g_on, sizeof g_cfg); next_start(g_base); }

int main(void) {
    if (!(image = calloc(1, 0xE840000))) return 1;
    rows_read(); assert(NTOG == 9 && NOR > 35);
    /* what counts from the next start: a new row here is no mistake, but look at patch_game before you add it */
    static const char *const START[] = { "60 FPS", "40 FPS", "1080p", "720p", "First person", "120 Hz", "Custom radio", "Skip intro logos", "Close game fix",
        "PS5 preset on PS5 Pro with PSSR", "PS5 preset on PS5 Pro with TAA", "PSSR auto exposure", "No criminal profile", "Uncensored", "Unlock hidden settings" };
    int starts = 0, o;
    for (int i = 0; i < N_GROUPS; i++) {
        const struct pgroup *g = &GROUPS[i]; int is = 0;
        for (size_t k = 0; k < sizeof START / sizeof *START; k++) is |= !strcmp(START[k], g->name);
        assert(next_row(g->name, &o) == is); starts += is;
        if (!g->n || !supported_setting(g)) continue;
        int special = g->l == gHZ || g->l == gUC;
        /* switched on since: it waits. 40 FPS by itself is patch_game's, 120 Hz hz_install's, Uncensored uc_install's; a live row goes in as ever */
        game(); g_on[i] = 1; load(); int waits = is && !special && g->l != g40;
        assert(g_again && g_on[i] == !waits && g_waits == waits && said == waits);
        /* switched off since: it is still on in this game */
        if (g->l != gV) { game(); lines_put(g, 1); load(); assert(g_on[i] == (is && !special) && g_waits == (is && !special)); }
        /* as it is in the game */
        game(); lines_put(g, 1); g_on[i] = 1; load(); assert(g_again && g_on[i] && !g_waits && !said);
        /* the first load, a load in the first seconds, a safe start: nothing of it */
        game(); lines_put(&GROUPS[cfg_index("FOV")], 0); g_on[i] = 1; load(); assert(!g_again && g_on[i] && !g_waits);
        game(); g_late = 0; g_on[i] = 1; load(); assert(!g_again && g_on[i]);
        game(); g_only_tab = 1; g_on[i] = 1; load(); assert(!g_again && g_on[i]);
        if (!is || special) continue;
        /* another mod's bytes in its place: patch_game says so, as ever */
        game(); image[g->l[g->n - 1].rva + g->l[g->n - 1].n - 1] ^= 0x55; g_on[i] = 1; load(); assert(g_on[i] && !g_waits);
        /* what goes in the own block goes in while that is not made yet */
        if (in_own(g)) { game(); block = 0; g_on[i] = 1; load(); assert(g_again && g_on[i] && !g_waits); }
        /* the other choice of the row is in the game: that one stays */
        if (o < 0 || !supported_setting(&GROUPS[o])) continue;
        game(); lines_put(&GROUPS[o], 1); g_on[i] = 1; load(); assert(!g_on[i] && g_on[o] && g_waits);
        game(); lines_put(&GROUPS[o], 1); g_on[i] = g_on[o] = 1; load(); assert(g_on[o] && !g_waits);
    }
    assert(starts == 15);
    /* the tab is switched off since, and the radio had borrowed one of its lines when the earlier Leonida ended: the tab is in, so it stays served */
    int tab = cfg_index("Unlock hidden settings");
    game(); lines_put(&GROUPS[tab], 1); memcpy(image + CAP_SITE, CAP_SITE_NEW, 8); load();
    assert(g_on[tab] && g_waits && !memcmp(image + CAP_SITE, CAP_SITE_PAY, 8));
    /* each sign of an earlier Leonida by itself */
    uint64_t v = g_base + HZ_CAVE;
    game(); lines_put(&GROUPS[cfg_index("FOV")], 0); memcpy(image + HZ_GOT, &v, 8); load(); assert(g_again);
    v = OWN_MAGIC; game(); lines_put(&GROUPS[cfg_index("FOV")], 0); memcpy(image + OWN_MARK, &v, 8); load(); assert(g_again);
    puts("next start: every row waits or goes in as it should");
    return 0;
}
