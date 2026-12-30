/* needs: HAS_RADIO */
/* What can be the first to see that the game closed (own_gone) is followed by a look at g_own_gone, before anything else writes through the page tables of a
   game that is gone. These places are in files no other host test compiles, so their text is read here (from src/, where run.sh is). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
static char text[1 << 20];
static const char *skip(const char *p) {                         /* spaces and comments */
    for (;;) { p += strspn(p, " \n"); if (strncmp(p, "/*", 2)) return p; p = strstr(p, "*/"); assert(p); p += 2; }
}
static void check(const char *file, const char *call, const char *then) {
    FILE *f = fopen(file, "rb"); assert(f); size_t n = fread(text, 1, sizeof text - 1, f); fclose(f); assert(n && n < sizeof text - 1); text[n] = 0;
    const char *p = strstr(text, call); assert(p && !strstr(p + 1, call));
    p = skip(p + strlen(call));
    if (strncmp(p, then, strlen(then))) { fprintf(stderr, "%s: after %s stands %.60s\n", file, call, p); assert(!"the game can be gone here"); }
}
int main(void) {
    check("vipatch.c", "if (!g_ca.drive) face_tick();", "if (g_own_gone) break;");
    check("vipatch.c", "failed = r->set((int)v);", "if (g_own_gone) return;");
    check("vipatch.c", "\n    orow_tick();", "if (g_own_gone) return;");
    check("vipatch.c", "{ rows_tick();", "if (g_own_gone) return;");
    check("vipatch.c", "cd_tick();", "if (g_own_gone) return;");
    check("vipatch.c", "\n        fov_tick();", "if (g_own_gone) break;");
    check("vipatch.c", "face_early();", "if (g_own_gone) { alive = 0; break; }");
    check("vipatch.c", "radio_label_live()) ri_label();", "if (g_own_gone) { alive = 0; break; }");
    check("camera_distance.h", "\n    cd_out();", "if (g_own_gone) return;");
    check("radio_runtime.h", "    if (g_tab_ready) ri_label();", "if (g_own_gone) return 0;");
    check("radio_runtime.h", "    ri_picture();", "if (g_own_gone) return 0;");
    check("radio_label.h", "held_text_move(RI_HASH, str, buf);", "if (g_own_gone) return;");
    puts("after what can see the game close: ok");
    return 0;
}
