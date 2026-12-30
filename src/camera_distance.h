/* Camera Distance and Vehicle Camera Distance rows: the payload's side of asm/camera_distance.asm. The number of a row is the percentage of
   the game's own distance; settings.txt has it too, 0 there = the game's own (cfg_value). With both on the game's own its code is not in
   the game. Included by vipatch.c. */
#ifndef LEONIDA_CAMERA_DISTANCE_H
#define LEONIDA_CAMERA_DISTANCE_H

#define CD_BOX 0xE81BE80u
struct cd_way { float want, used; uint32_t frames; float nearest, farthest, at; };
struct cd_box { struct cd_way way[2]; float now, step; uint32_t aimed, other; };         /* asm/camera_distance.asm; on foot, in a vehicle */
_Static_assert(sizeof(struct cd_way) == 0x18 && sizeof(struct cd_box) == 0x40 && offsetof(struct cd_box, now) == 0x30, "layout of asm/camera_distance.asm");
static const struct { uint32_t title, val; const char *key, *name, *cfg, *where; } CD_ROWS[2] = {
    { OWNTOG_TITLE_71, OWNTOG_VAL_71, "vip_camera_distance", "Camera Distance", CD_FOOT, "on foot" },
    { OWNTOG_TITLE_72, OWNTOG_VAL_72, "vip_vehicle_camera_distance", "Vehicle Camera Distance", CD_RIDE, "in a vehicle" },
};
static int g_cd_row[2] = { -1, -1 };       /* what the row showed at the last look, -1 = not seen yet */
static int g_cd_in;                        /* in this game: 0 = not looked at yet, 1 = done, -1 = its place holds other code */
static int g_cd_code;                      /* our code may be in the game: cd_out has to look */

static int cd_wanted(int k) { int i = cfg_index(CD_ROWS[k].cfg); return i < 0 || !IS_HERE(gCD) ? 0 : g_on[i]; }   /* percent, 0 = the game's own */
static void cd_new_game(void) { g_cd_row[0] = g_cd_row[1] = -1; g_cd_in = g_cd_code = 0; }
/* The factors, and the code when one of them is not the game's own. The code goes out later (cd_out): first the camera moves back. */
static int cd_apply(const int percent[2]) {
    static const float one[2] = { 1.0f, 1.0f };                        /* now and step */
    int st = live_state(gCD, N_LINES(gCD));
    if (st < 0) return -1;
    g_cd_code = 1;
    for (int k = 0; k < 2; k++) {
        float f = (float)(percent[k] ? percent[k] : 100) / 100.0f, r = 0;
        uint64_t at = g_base + CD_BOX + (uint64_t)k * sizeof(struct cd_way);
        if (phys_rw(at, &f, 4, 1) || phys_rw(at, &r, 4, 0) || r != f) return -1;
    }
    if (st || (!percent[0] && !percent[1])) return 0;
    if (phys_rw(g_base + CD_BOX + offsetof(struct cd_box, now), (void *)one, sizeof one, 1)) return -1;
    return live_write(gCD, N_LINES(gCD), 1);
}
static void cd_out(void) {
    float now = 0;
    if (!g_cd_code || cd_wanted(0) || cd_wanted(1)) return;
    int st = live_state(gCD, N_LINES(gCD));
    if (st != 1) { g_cd_code = st < 0; return; }                       /* out: no more looks */
    if (phys_rw(g_base + CD_BOX + offsetof(struct cd_box, now), &now, 4, 0) || now != 1.0f) return;   /* still on its way, or no such camera now */
    if (!live_write(gCD, N_LINES(gCD), 0)) lg("Camera Distance: the game's own again, our code is out");
}
static void cd_check(void) {
    if (!cd_wanted(0) && !cd_wanted(1)) return;
    struct cd_box b;
    int in = g_cd_in > 0 && live_state(gCD, N_LINES(gCD)) == 1 && !phys_rw(g_base + CD_BOX, &b, sizeof b, 0);
    for (int k = 0; k < 2; k++) {
        const struct cd_way *w = &b.way[k];
        int want = cd_wanted(k);
        if (!want) continue;
        if (!in) { check_value(CD_ROWS[k].cfg, CHECK_WRONG, "%d%% wanted, its code is not in the game", want); continue; }
        int holds = w->want >= 0 && w->want < 10 ? (int)(w->want * 100.0f + 0.5f) : -1;
        check_ran(CD_ROWS[k].cfg, w->frames);
        if (!w->frames) check_value(CD_ROWS[k].cfg, holds == want ? CHECK_WAITS : CHECK_WRONG, "%d%% wanted, the game holds %d%%; not %s yet", want, holds, CD_ROWS[k].where);
        else check_value(CD_ROWS[k].cfg, holds == want, "%d%% wanted, the game holds %d%%; last %s: %.0f%%, the game's own %.2f to %.2f m, the camera at %.2f m; weapon up %u times",
                         want, holds, CD_ROWS[k].where, (double)w->used * 100, (double)w->nearest, (double)w->farthest, (double)w->at, b.aimed);
    }
}
static void cd_rows(void) {
    for (int k = 0; k < 2; k++) {
        const int i = cfg_index(CD_ROWS[k].cfg);
        if (i < 0 || !g_tab_ready || !row_here(CD_ROWS[k].title, joaat_l(CD_ROWS[k].key))) { g_cd_row[k] = -1; continue; }
        uint32_t v = g_on[i] ? (uint32_t)g_on[i] : 100u;
        if (g_cd_row[k] < 0) { if (!phys_rw(g_base + CD_ROWS[k].val, &v, 4, 1)) g_cd_row[k] = (int)v; continue; }
        if (phys_rw(g_base + CD_ROWS[k].val, &v, 4, 0) || (int)v == g_cd_row[k]) continue;
        v = v < CD_MIN ? CD_MIN : v > CD_MAX ? CD_MAX : v;
        int to[2] = { cd_wanted(0), cd_wanted(1) }, own = v == 100;
        to[k] = own ? 0 : (int)v;
        int r = cd_apply(to);
        if (g_own_gone) return;
        if (r) v = g_on[i] ? (uint32_t)g_on[i] : 100u;                 /* not switched: the row goes back */
        phys_rw(g_base + CD_ROWS[k].val, &v, 4, 1);
        g_cd_row[k] = (int)v;
        if (r) {
            lg("%s row: FAILED (bytes not as expected)", CD_ROWS[k].name);
            notify("%s: not switched (see payload.log)", CD_ROWS[k].name);
            continue;
        }
        g_cd_in = 1;
        g_on[i] = g_cfg[i] = to[k];
        int w = cfg_set(CD_ROWS[k].cfg, to[k]);
        check_row(CD_ROWS[k].name, own ? "the game's own" : "changed");
        lg("%s row: %u%%%s", CD_ROWS[k].name, v, w ? " (settings.txt NOT written)" : "");
        if (own) switched("%s 100%% (the game's own)", CD_ROWS[k].name); else switched("%s %u%%", CD_ROWS[k].name, v);
    }
}
/* Once a second, with the own block there. */
static void cd_tick(void) {
    if (!g_cd_in) {
        const int to[2] = { cd_wanted(0), cd_wanted(1) };
        int r = cd_apply(to);
        if (g_own_gone) return;
        g_cd_in = r ? -1 : 1;
        if (to[0] || to[1]) lg("Camera Distance: on foot %d%%, in a vehicle %d%%%s", to[0] ? to[0] : 100, to[1] ? to[1] : 100, r ? ", NOT applied (bytes not as expected)" : "");
        if (r && (to[0] || to[1])) notify("Camera Distance: not switched on (see payload.log)");
    }
    cd_rows();
    if (g_own_gone) return;
    cd_out();
    if (g_own_gone) return;
    cd_check();
}
#endif
