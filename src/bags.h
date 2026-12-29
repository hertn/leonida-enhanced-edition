/* Clothes at Motorcycle Bags row: the bags of a motorcycle turn to the page with the clothes, as a car's trunk does. Included by vipatch.c.
   The menu at a storage is made by one of the game's scripts, `gamemodes`. It always makes both pages, weapons and clothes, and then asks "kind of
   storage <= 1", 1 = trunk, 2 = a motorcycle's bags: only then the button turns the page. Here the 1 becomes a 2: push_1 -> push_2, two bytes of the
   script as it lies in memory. Nothing on the disk or in a save changes, and the page asks nothing of the vehicle: the outfits belong to the character.
   The script can be loaded anew at any time, so it is looked up again every two seconds of play, the way the game does it: its name in the table of
   loaded scripts. The bytes before and after the place must be the game's, else nothing is written. The game's threads stand still for the write, so
   the script is neither running that place nor on its way out. The way to a loaded script is learned from anywhere-loadout by bemfavivaEC807E52. */
#ifndef LEONIDA_BAGS_H
#define LEONIDA_BAGS_H

#define BAG_KEY     "Clothes at motorcycle bags"
#define BAG_PROGRAM 0x17CA1D94u        /* gamemodes */
#define BAG_EVERY   2                  /* seconds of play between two looks */
#define BAG_AGAIN   4                  /* put back by somebody else within this many seconds ... */
#define BAG_FIGHTS  3                  /* ... so often in a row: left alone, every write stops the game for a moment. A save loaded again and again takes longer */
#define BAG_BEFORE  21                 /* bytes of BAG_CODE before the place */
static const uint8_t BAG_CODE[55] = {  /* the same in both versions, once in the script */
    0xE8, 0x0B, 0xD0, 0x03, 0x8B, 0x1D, 0x7A, 0x08, 0x75, 0x45, 0xD5, 0xF1, 0x43, 0xB6, 0x59, 0xC6, 0xAA, 0x94, 0xA0, 0x87, 0x51,
    0x1A, 0x90,                        /* push_1 */
    0x76, 0xE1, 0x08, 0x94, 0xA7, 0xB6, 0x1A, 0x90, 0x69, 0x19, 0xAA, 0xDD, 0x0B, 0x7B, 0xE1, 0x1B, 0xA0, 0x87, 0xBC, 0xDC, 0x32, 0x1B, 0x6A, 0x2F,
    0x38, 0xF1, 0xF6, 0xC2, 0x09, 0x9B, 0x4A, 0xA4,
};
static const uint8_t BAG_OURS[2] = { 0x57, 0x14 };   /* push_2 */
enum { BAG_IS_GAMES, BAG_IS_OURS, BAG_NOT_LOADED, BAG_ODD };   /* what is at the place; the last two: nothing can be written */

static struct { uint64_t at; int ours, fights, told; long wrote, looked; const char *why; } g_bag;   /* at: where we wrote last; told: 1 + what the last look found */

/* The place in the script, through the table as the game's own lookup goes (the function is the same in both versions). */
static int bag_find(uint64_t *at) {
    struct { uint64_t slots; uint32_t size, slot_n; uint8_t a[0x30]; uint64_t nodes; uint8_t b[8]; uint64_t heads; uint32_t head_n; } t;
    struct { uint32_t name, handle, next; } e;
    struct { uint64_t code, data; uint32_t length; } p;
    uint64_t table, program = 0;
    uint32_t i = 0, name = 0;
    _Static_assert(offsetof(__typeof__(t), nodes) == 0x40 && offsetof(__typeof__(t), heads) == 0x50 && offsetof(__typeof__(t), head_n) == 0x58, "the game's table of scripts");
    g_bag.why = "the script is not loaded";
    if (gym_ptr(g_base + BAG_SCRIPTS, &table)) return BAG_NOT_LOADED;
    if (phys_rw(table - 0x70, &t, sizeof t, 0) || !t.heads || !t.head_n) return BAG_NOT_LOADED;
    g_bag.why = "the table of scripts is not as we know it";
    if (t.head_n > 0x10000 || t.size < 8 || t.size > 256 || t.slot_n > 0x3FFFFF || phys_rw(t.heads + 4ull * (BAG_PROGRAM % t.head_n), &i, 4, 0)) return BAG_ODD;
    for (int hops = 0; ; hops++, i = e.next) {
        if (i == 0xFFFFFFFF) { g_bag.why = "the script is not loaded"; return BAG_NOT_LOADED; }
        if (hops >= 64 || (hops % 8 == 7 && own_gone(g_pid)) || phys_rw(t.nodes + 12ull * i, &e, sizeof e, 0)) return BAG_ODD;
        if (e.name == BAG_PROGRAM) break;
    }
    i = e.handle & 0x3FFFFF;
    if (e.handle != 0xFFFFFFFF && i >= t.slot_n) return BAG_ODD;
    if (e.handle != 0xFFFFFFFF && phys_rw(t.slots + (uint64_t)i * t.size, &program, 8, 0)) return BAG_ODD;
    if (!program) { g_bag.why = "the script is not loaded"; return BAG_NOT_LOADED; }
    g_bag.why = "the script is not the one we know";
    if (program < 0x10000 || program >> 47 || phys_rw(program + 0x10, &name, 4, 0) || name != BAG_PROGRAM || phys_rw(program + 0xE8, &p, sizeof p, 0)) return BAG_ODD;
    if (p.length != BAG_LENGTH || p.code < 0x10000 || p.code >> 47) return BAG_ODD;
    *at = p.code + BAG_AT;
    return BAG_IS_GAMES;
}
static int bag_look(uint64_t *at) {
    uint8_t b[sizeof BAG_CODE];
    int s = bag_find(at);
    if (s != BAG_IS_GAMES) return s;
    g_bag.why = "other bytes are at the place in the script, from another mod";
    if (phys_rw(*at - BAG_BEFORE, b, sizeof b, 0)) { g_bag.why = "the script cannot be read"; return BAG_ODD; }
    s = !memcmp(b + BAG_BEFORE, BAG_OURS, 2) ? BAG_IS_OURS : BAG_IS_GAMES;
    if (s == BAG_IS_OURS) memcpy(b + BAG_BEFORE, BAG_CODE + BAG_BEFORE, 2);
    if (memcmp(b, BAG_CODE, sizeof b)) return BAG_ODD;
    g_bag.why = NULL;
    return s;
}
/* The bytes the row wants. Looked at first with the game running: most of the time there is nothing to do. Ours go back only over ours, and with the
   row off only when this Leonida put them in or found them with the row on: else they are another mod's or a Leonida's before this one. */
static int bag_put(int on) {
    const uint8_t *want = on ? BAG_OURS : BAG_CODE + BAG_BEFORE;
    uint8_t is[2] = { 0, 0 };
    uint64_t at = 0;
    int r = -1, s = bag_look(&at);
    if (s <= BAG_IS_OURS && (s == BAG_IS_OURS) == on) g_bag.ours = on;
    if (g_only_tab || s > BAG_IS_OURS || (s == BAG_IS_OURS) == on || (!on && !g_bag.ours) || g_bag.fights >= BAG_FIGHTS || game_stop()) return s;
    s = bag_look(&at);                                       /* once more: between the two looks it may have been loaded anew */
    if (s > BAG_IS_OURS || (s == BAG_IS_OURS) == on) { game_cont(); return s; }
    if (!own_gone(g_pid)) r = phys_rw(at, (void *)(uintptr_t)want, 2, 1) || phys_rw(at, is, 2, 0) || memcmp(is, want, 2);
    if (r && !own_gone(g_pid)) phys_rw(at, (void *)(uintptr_t)(on ? BAG_CODE + BAG_BEFORE : BAG_OURS), 2, 1);   /* half of it may be in: what was there before goes back */
    game_cont();
    if (g_own_gone) return s;
    if (r) { g_bag.fights = BAG_FIGHTS; lg("Motorcycle bags: the script could not be written, left alone"); return s; }
    g_bag.fights = on && at == g_bag.at && g_play_s - g_bag.wrote < BAG_AGAIN ? g_bag.fights + 1 : 0;
    g_bag.at = at; g_bag.wrote = g_play_s; g_bag.ours = on;
    lg("Motorcycle bags: %s, script code at %llx%s", on ? "the clothes can be opened there" : "the game's own again, weapons only", (unsigned long long)at,
       g_bag.fights >= BAG_FIGHTS ? ". Something puts the game's bytes back again and again: not written any more" : "");
    return on ? BAG_IS_OURS : BAG_IS_GAMES;
}
static int bgr_get(void) { int i = cfg_index(BAG_KEY); return i < 0 ? -1 : g_on[i]; }
static int bgr_set(int v) {
    int i = cfg_index(BAG_KEY);
    if (i < 0) return -1;
    g_on[i] = v;
    g_bag.fights = g_bag.told = 0;
    bag_put(v);
    if (g_only_tab) lg("Motorcycle bags row: a safe start changes no scripts, it counts from the next start on");
    return 0;
}
static void bag_new_game(void) { memset(&g_bag, 0, sizeof g_bag); }
static void bag_tick(void) {
    const int on = bgr_get() == 1;
    uint64_t ped = 0;
    if (g_play_s == g_bag.looked || g_play_s % BAG_EVERY || (!on && !g_bag.ours && g_bag.told)) return;   /* it stands still while a save loads */
    g_bag.looked = g_play_s;
    if (phys_rw(g_base + PLAYER_PED, &ped, 8, 0) || !ped) return;                                         /* a load began in this very second */
    const int s = bag_put(on);
    if (g_own_gone) return;
    if (g_bag.told != 1 + s) {
        if (on && s > BAG_IS_OURS) lg("Motorcycle bags: %s, nothing is written", g_bag.why);
        if (!on && s == BAG_IS_OURS) lg("Motorcycle bags: the row is off, but the clothes can be opened there: the work of a Leonida before this one or of another mod, left alone");
    }
    g_bag.told = 1 + s;
    if (!on) return;
    if (g_only_tab) check_value(BAG_KEY, CHECK_WAITS, "a safe start changes no scripts");
    else if (s == BAG_IS_OURS) check_value(BAG_KEY, CHECK_OK, "the clothes open at the bags");
    else check_value(BAG_KEY, s == BAG_NOT_LOADED ? CHECK_WAITS : CHECK_WRONG, "%s", s == BAG_IS_GAMES ? "the game's bytes are in and could not be changed" : g_bag.why);
}
#endif
