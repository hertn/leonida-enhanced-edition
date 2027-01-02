/* needs: HAS_WORLD */
/* The whole skin of a look (looks_skin.h), in the made-up game of test_faces.c with the strengths' table and our memory beside it. Read back as the game does it: every layer
   piece worn gives its layers and its strengths, from itself or its base, and the strengths count only when there are as many as layers. */
#define WITH_SKIN
#define MEM_PARTS 5
#pragma GCC diagnostic ignored "-Wunused-function"
#define main faces_main
#include "test_faces.c"
#undef main

/* the worn layer pieces of the two, with their strength in the game's files; what Jason's 4763F298 (30) is based on is in the list of faces.h */
static const struct { int who; uint32_t piece, percent; } LAYER_PIECE[] = {
    { 0, 0x4763F298, 30 }, { 0, 0x3E812ED3, 30 }, { 0, 0xFA76DF1A, 25 }, { 0, 0xDDAD5194, 100 }, { 0, 0x9B355F82, 30 }, { 0, 0xAF03009B, 75 }, { 0, 0x97CEA2B6, 30 }, { 0, 0x0A10293E, 30 }, { 0, 0xAF85056D, 75 },
    { 1, 0x9DF06B83, 100 }, { 1, 0xCD68EA21, 20 }, { 1, 0x446B58A5, 100 }, { 1, 0x09EE558B, 20 }, { 1, 0x6B138F66, 50 }, { 1, 0xC59B1098, 20 }, { 1, 0x3556A951, 20 }, { 1, 0x311DCEE0, 40 }, { 1, 0x20B0FCC8, 20 }, { 1, 0x568C336A, 50 }, { 1, 0x57A44E85, 50 },
};
#define LAYER_PIECES (int)(sizeof LAYER_PIECE / sizeof *LAYER_PIECE)
#define WORN_FIRST 58                      /* the record of 4763F298: behind the others */
static uint64_t entry_of(uint64_t table_at, uint32_t key) {
    uint64_t t = get(table_at, 8); for (uint64_t i = 0; t && i < get(table_at + 8, 2); i++) if (get(t + 0x18 * i, 4) == key) return t + 0x18 * i;
    return 0;
}
static void skin_files(void) {         /* after read_files: what the game's files have besides */
    put(record_at(WORN_FIRST), 0x4763F298, 4); put(record_at(WORN_FIRST) + 4, 0x7222BF79, 4); list_add(0x4763F298, WORN_FIRST);
    for (int i = 0; i < LAYER_PIECES; i++) {
        uint64_t r = record_of(LAYER_PIECE[i].piece), t = RECORDS + 0x1FE00 - 0x40 * (uint64_t)(i + 1); assert(r);
        put(r + 0x48, t, 8); put(r + 0x50, 1, 2); put(t, 0xAE947435, 4); put(t + 8, 1, 4); put(t + 0xC, 1, 4); put(t + 0x10, t + 0x20, 8); put(t + 0x20, LAYER_PIECE[i].percent, 4);
        uint64_t e = entry_of(r + 0x30, MARK_KEY); if (e) put(e + 0xC, 1, 4);
    }
    for (int k = 0; k < 2; k++) {              /* as in the game: Jason's tattoo pieces have "pedtype" before the tattoo, with seven names */
        uint64_t r = record_of(k ? 0xB543C553 : 0x32FE9E34), e = entry_of(r + 0x30, TATTOO_KEY), free = get(r + 0x30, 8); assert(e && e != free); put(free, PEDTYPE_KEY, 4); put(free + 8, 7, 4); put(free + 0xC, 7, 4);
    }
    for (int w = 0; w < FACE_PLAYERS; w++) for (int i = 0; i < SKIN_LISTS; i += 2) {
        uint64_t t = record_of(SKIN_PIECE[w][i]) + 0x30, e = entry_of(t, i ? w ? PEDTYPE_KEY : TATTOO_KEY : MARK_KEY); assert(e); put(e + 0xC, 1, 4);
    }
}
static void files(int list) { read_files(list); skin_files(); }
static void skin_game(void) { new_game(); g_mem[4].at = g_base + SKIN_BOX; }
static void skin_playing(void) { skin_game(); files(0); g_play_s = 1; second(20); build(); keep(); g_writes = said = 0; }
static int skin_changed(void) { return memcmp(g_was, g_mem, sizeof g_mem - sizeof *g_mem); }      /* in the game; our own memory may keep what was in it */
/* What the game would draw. Every value of an entry, along the bases; of the strengths the first entry found */
static struct { uint32_t name[128], percent[128]; int n, uneven; uint32_t ink[40]; int inks; } g_drawn;
static void take(uint64_t e, uint32_t *to, int *n, int most) { for (uint32_t k = 0; k < get(e + 0xC, 4); k++) { assert(*n < most && k < 32); to[(*n)++] = (uint32_t)get(get(e + 0x10, 8) + 4 * k, 4); } }
static void draw(int who) {
    int strengths = 0; memset(&g_drawn, 0, sizeof g_drawn);
    for (int i = 0; i < LAYER_PIECES; i++) if (LAYER_PIECE[i].who == who) {
        uint64_t e; int found = 0;
        for (uint64_t r = record_of(LAYER_PIECE[i].piece), base; r; r = base ? record_of((uint32_t)base) : 0) {
            if ((base = get(r + 4, 4)) && !record_of((uint32_t)base)) g_drawn.name[g_drawn.n++] = (uint32_t)base;      /* a base that is not in this small list: in the game each has one layer */
            if ((e = entry_of(r + 0x30, MARK_KEY))) take(e, g_drawn.name, &g_drawn.n, 128);
            if (!found && (e = entry_of(r + 0x48, 0xAE947435))) take(e, g_drawn.percent, &strengths, 128), found = 1;
        }
    }
    g_drawn.uneven = strengths != g_drawn.n;
    for (int k = 0; k < 2; k++) { uint64_t e = entry_of(record_of(who ? k ? 0x07D27AF3 : 0x492EEE75 : k ? 0xB543C553 : 0x32FE9E34) + 0x30, TATTOO_KEY); if (e) { if (k) g_drawn.ink[g_drawn.inks++] = (uint32_t)get(get(e + 0x10, 8), 4); else take(e, g_drawn.ink, &g_drawn.inks, 33); } }
}
static int entry_ours(int who) {
    for (int i = 0; i < SKIN_LISTS; i++) { uint64_t r = record_of(SKIN_PIECE[who][i]), e = i == SKIN_STRENGTHS ? entry_of(r + 0x48, 0xAE947435) : entry_of(r + 0x30, i ? get(r + 0x30, 8) && entry_of(r + 0x30, TATTOO_KEY) ? TATTOO_KEY : PEDTYPE_KEY : MARK_KEY); if (get(e + 0xC, 4) != 1 || (get(e + 0x10, 8) >= g_base + SKIN_BOX && get(e + 0x10, 8) < g_base + SKIN_BOX + 0x400)) return 1; }
    return 0;
}
/* no entry says more than one while it leads to the game's own number, and never more than a list holds */
static int safe(int who) {
    for (int i = 0; i < SKIN_LISTS; i++) { uint64_t r = record_of(SKIN_PIECE[who][i]) + (i == SKIN_STRENGTHS ? 0x48 : 0x30), e = entry_of(r, i == SKIN_STRENGTHS ? STRENGTH_KEY : i ? TATTOO_KEY : MARK_KEY), at = e ? get(e + 0x10, 8) : 0; if (e && get(e + 0xC, 4) > (at == skin_list(who, i) ? SKIN_MOST : 1)) return 0; }
    return 1;
}
/* this person's skin and nothing else of it */
static int has_skin(int who, int set) {
    draw(who);
    const struct skin *k = skin_of(who, set); int layers = 0, inks = 0;
    if (!set) return !entry_ours(who);
    if (!k) return !entry_ours(who);
    if (g_drawn.uneven) return 0;
    for (int i = 0; i < g_drawn.n; i++) if (g_drawn.name[i]) { if (layers >= SKIN_MOST || g_drawn.name[i] != k->layer[layers].name || g_drawn.percent[i] != k->layer[layers].percent) return 0; layers++; }
    for (int i = 0; i < g_drawn.inks; i++) if (g_drawn.ink[i]) { int f = 0; for (int j = 0; j < SKIN_MOST; j++) f += k->tattoo[j].name == g_drawn.ink[i]; if (f != 1) return 0; inks++; }
    return layers == skin_count(k->layer) && inks == skin_count(k->tattoo);
}
int main(void) {
    /* the numbers: every line is somebody's, no name twice, a strength for each, and the first ones are those of the face */
    size_t lines = 0;
    for (P = 0; P < FACE_PLAYERS; P++) for (int w = 1; w < F->sets; w++) {
        const struct skin *k = skin_of(P, w); if (!k) { assert(!strcmp(F->set[w].name, "Kent Paul") || !strcmp(F->set[w].name, "Todd") || !strcmp(F->set[w].name, "Kirk") || !strcmp(F->set[w].name, "Skunk Ape")); continue; }
        lines++; int n = skin_count(k->layer), t = skin_count(k->tattoo); assert(n + t > 0 && n < SKIN_MOST && t < SKIN_MOST);
        for (int i = 0; i < n; i++) { assert(k->layer[i].percent > 0 && k->layer[i].percent <= 100); for (int j = 0; j < i; j++) assert(k->layer[i].name != k->layer[j].name); }
        for (int i = 0; i < t; i++) for (int j = 0; j < i; j++) assert(k->tattoo[i].name != k->tattoo[j].name);
        const int mark = P ? 23 : 33, ink = P ? 18 : 31; assert(F->set[w].v[mark] == k->layer[0].name && F->set[w].v[ink] == k->tattoo[0].name && F->set[w].v[ink + 1] == k->tattoo[1].name);
    }
    assert(lines == sizeof SKINS / sizeof *SKINS);

    for (P = 0; P < FACE_PLAYERS; P++) {
        skin_playing(); draw(P); assert(!g_drawn.uneven && g_drawn.n == (P ? 11 : 9)); g_reads = 0; second(100); assert(!g_reads && !skin_changed());
        for (int w = 1; w < F->sets; w++) {
            /* before the first load, and again when the game reads its files over it */
            skin_game(); ON(w) = 1; files(0); face_early(); build(); assert(g_seen == w && has_skin(P, w) && verdict == CHECK_OK); g_play_s = 1; second(2);
            files(0); second(1); build(); assert(g_seen == w && has_skin(P, w)); g_writes = said = 0; second(300); assert(!g_writes && !said && !notes && has_skin(!P, 0));
            /* from everybody to everybody, and off is byte for byte the game's */
            for (int o = 0; o < F->sets; o++) { skin_playing(); assert(!row(w) && has_skin(P, w) && has_skin(!P, 0) && !row(o) && has_skin(P, o)); build(); assert(g_seen == o && !row(0) && !skin_changed() && has_skin(P, 0)); }
            /* Leonida is started again with the look in the game: on, off, and with somebody else */
            for (int o = 0; o < F->sets; o += F->sets - 1) { skin_playing(); assert(!row(w)); face_new_game(); ON(w) = 0; if (o) ON(o) = 1; second(4); assert(has_skin(P, o)); if (!o) assert(!skin_changed()); }
            /* without our memory the face goes in and the skin is said to be missing; it comes later */
            if (skin_of(P, w)) { skin_playing(); g_own = 0; g_own_pending = 1; row(w); ON(w) = 1; assert(!entry_ours(P)); g_own = 1; g_own_pending = 0; second(3); assert(has_skin(P, w)); }
            /* every write refused, or half of it: never an entry that says more than stands behind it, and it is put right */
            skin_playing(); g_writes = 0; assert(!face_put(F, w, 1) == 0); int face = g_writes; g_writes = 0; assert(skin_put(P, w) >= 0); const int most = g_writes; (void)face;
            for (int how = 0; how < 3; how++) for (int n = 1; n <= most; n++) {
                skin_playing(); face_put(F, w, 1); g_writes = 0; g_fail_at = n; g_fail_how = how; int r = skin_put(P, w); g_fail_at = 0; assert(!g_stopped && safe(P));
                if (r == 1) { assert(how == 1 && has_skin(P, w)); continue; }      /* the half that arrived was all that differs */
                assert(r == FACE_REFUSED && (how == 2 || !entry_ours(P)) && skin_put(P, w) == 1 && has_skin(P, w) && skin_put(P, 0) == 1 && has_skin(P, 0));
            }
            if (most) { skin_playing(); face_put(F, w, 1); g_no_stop = 1; g_writes = 0; assert(skin_put(P, w) == FACE_REFUSED && !g_writes); g_no_stop = 0; g_between = between_closes; assert(skin_put(P, w) == FACE_REFUSED && !g_writes && !g_stopped); }
        }
        /* an entry that is not as we know it is left alone, and what was kept has to be whole */
        uint64_t e = (skin_playing(), entry_of(record_of(SKIN_PIECE[P][0]) + 0x30, MARK_KEY)); put(e + 0xC, 2, 4); keep(); assert(skin_put(P, 1) == -1 && !changed());
        skin_playing(); assert(!row(1)); memset(mem(g_base + SKIN_BOX, 0x360), 0, 0x360); keep(); g_writes = 0; assert(skin_put(P, 0) == -1 && !changed() && !g_writes);
        skin_playing(); put(record_of(SKIN_PIECE[P][1]) + 0x50, 0, 2); keep(); assert(skin_put(P, 1) == -1 && !changed());
    }
    puts("looks_skin: everybody's layers, strengths and tattoos are right"); return 0;
}
