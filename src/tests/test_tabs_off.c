/* Unlock hidden settings=0 hides the LEONIDA tabs, the only menu: the takeover from VI-Patch leaves that line out (take_over.h), and
   the message that counts the patches says how to get the tabs back (tabs_off.h, patch_game in vipatch.c). */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
#include "this_build.h"
#include "leonida.h"
static char logged[2048];
void lg(const char *f, ...) { size_t n = strlen(logged); va_list a; va_start(a, f); vsnprintf(logged + n, sizeof logged - n, f, a); va_end(a); }
int dropped_key(const char *k) { return !strcasecmp(k, "Mandy replaces Lucia"); }
static int g_on[N_GROUPS], g_cfg[N_GROUPS];
static int cfg_index(const char *name) { for (int i = 0; i < N_GROUPS; i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
#include "take_over.h"
#include "tabs_off.h"
#pragma GCC diagnostic pop

static char text[1 << 20];
static const char *whole(const char *path) {
    FILE *f = fopen(path, "rb"); assert(f);
    size_t n = fread(text, 1, sizeof text - 1, f); fclose(f); assert(n < sizeof text - 1); text[n] = 0;
    return text;
}
/* what vipatch.txt becomes, behind our own first lines */
static const char *taken(const char *vipatch) {
    char dir[] = "/tmp/leonida-XXXXXX", from[64], to[64], dropped[256];
    assert(mkdtemp(dir));
    snprintf(from, sizeof from, "%s/vipatch.txt", dir); snprintf(to, sizeof to, "%s/settings.txt", dir);
    FILE *f = fopen(from, "wb"); assert(f); fputs(vipatch, f); assert(!fclose(f));
    logged[0] = 0;
    assert(!copy_settings(from, to, dropped, sizeof dropped) && !dropped[0]);
    whole(to);
    assert(!unlink(from) && !unlink(to) && !rmdir(dir));   /* and no .tmp left */
    assert(!strncmp(text, CFG_HEAD, sizeof CFG_HEAD - 1));
    return text + sizeof CFG_HEAD - 1;
}
int main(void) {
    int tab = cfg_index("Unlock hidden settings");
    assert(tab >= 0 && GROUPS[tab].def == 1 && supported_setting(&GROUPS[tab]));   /* left out = on */

    assert(!strcmp(taken("# VI-Patch\n60 FPS=1\nUnlock hidden settings=0\nNo Vignette=0\n"), "60 FPS=1\nNo Vignette=0\n"));
    assert(strstr(logged, "Unlock hidden settings=0 left out") && !strstr(logged, "Close game fix"));
    assert(!strcmp(taken("60 FPS=1\r\n unlock hidden SETTINGS = 0\r\nClose game fix=0\r\n"), "60 FPS=1\r\n"));
    assert(!strcmp(taken("Unlock hidden settings=1\n60 FPS=0\n"), "Unlock hidden settings=1\n60 FPS=0\n") && !logged[0]);
    assert(!strcmp(taken("60 FPS=0\n# Unlock hidden settings=0\n"), "60 FPS=0\n# Unlock hidden settings=0\n") && !logged[0]);

    assert(strstr(tabs_off(), "Unlock hidden settings=1 in /data/leonida-ee/settings.txt brings them back from the next start"));   /* 0 in the file, not in the game */
    g_on[tab] = 1; assert(!*tabs_off());                    /* Custom radio, a safe start or this game's start put them on */
    g_cfg[tab] = 1; assert(!*tabs_off());                   /* on */
    g_on[tab] = 0; assert(!*tabs_off());                    /* switched on since: from the next start, which has its own message */

    static const char *const COUNTS[] = { "notify(\"%d patches in place, ", "notify(\"%d patches already in place ", "notify(\"%d patches applied" };
    whole("vipatch.c");                                     /* tests/run.sh starts the tests in src/ */
    for (size_t i = 0; i < sizeof COUNTS / sizeof *COUNTS; i++) {
        const char *p = strstr(text, COUNTS[i]), *e = p ? strchr(p, ';') : NULL, *s = p ? strstr(p, "%s\", ") : NULL, *t = p ? strstr(p, ", tabs_off());") : NULL;
        assert(e && s && s < e && t && t < e);
    }
    puts("LEONIDA tabs off: not taken over from VI-Patch, and the start says how to get them back");
    return 0;
}
