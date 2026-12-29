/* needs: HAS_WORLD */
/* No Rubber Banding and Race Difficulty: the game's table of cars on a route, its upkeep's arithmetic and the blocks of the scripts' race part, written
   after the game's code (the same in both versions), with whole races, chases beside them, missions and tables that are not as we know them. */
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#pragma GCC diagnostic pop

/* ---- the game's memory: pieces at made-up addresses */
static struct { uint64_t at; uint8_t b[0x2800]; } g_mem[8];
static int g_pieces, g_writes, g_reads, g_dead;
static int g_close_in, g_closed;          /* the game closes at this read from now; reads since then, 0 = it runs */
static const uint64_t g_base = 0x7000000;
static uint8_t *mem(uint64_t a, size_t n) {
    for (int i = 0; i < g_pieces; i++) if (a >= g_mem[i].at && a + n <= g_mem[i].at + sizeof g_mem[i].b) return g_mem[i].b + (a - g_mem[i].at);
    return NULL;
}
static uint64_t piece(uint64_t at) { assert(g_pieces < 8); g_mem[g_pieces++].at = at; return at; }
static void put(uint64_t a, const void *v, size_t n) { memcpy(mem(a, n), v, n); }

/* ---- vipatch.c, log_check.h and workout.h on this memory */
static int g_on[N_GROUPS], g_only_tab;
static int64_t g_now;
static int64_t now_ms(void) { return g_now; }
static char logged[1024], text[256]; static int lines, verdict;
static void (*g_between)(void);           /* what the game does between our look and the write */
static void (*g_after)(void);             /* and between the write and the look at it */
static int phys_rw(uint64_t a, void *b, size_t n, int w) {
    uint8_t *p = mem(a, n);
    g_reads += !w;
    if (g_closed) { assert(!w); assert(++g_closed <= 18); }   /* its page tables are gone: no write, and 16 reads at most until we notice */
    else if (!w && g_close_in && !--g_close_in) g_closed = 1;
    if (!p || g_dead) return -1;
    if (!w) {
        if (g_between && n == 0x88) { void (*f)(void) = g_between; g_between = NULL; f(); }
        memcpy(b, p, n);
        return 0;
    }
    uint64_t o = a - (g_base + RACE_TABLE + 4);
    assert(n == 0x60 && o < 64 * 0x88 && o % 0x88 == 0x14);   /* a block of the table and nothing else, ever */
    g_writes++;
    memcpy(p, b, n);
    if (g_after) { void (*f)(void) = g_after; g_after = NULL; f(); }
    return 0;
}
static int g_own_gone; static const int g_pid = 7;
static int own_gone(int pid) { assert(pid == g_pid); return g_own_gone |= g_closed != 0; }
static int cfg_index(const char *name) { for (int i = 0; i < N_GROUPS; i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); lines++; if (getenv("SHOW")) puts(logged); }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_value(const char *n, int ok, const char *f, ...) { assert(cfg_index(n) >= 0); verdict = ok; va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
static int gym_ptr(uint64_t at, uint64_t *p) { return phys_rw(at, p, 8, 0) || *p < 0x10000 || *p >> 47 ? -1 : 0; }
#include "races.h"

/* ---- the game: the upkeep (0x7E56000 / 0x7DC3640) for one car, metres ahead of the player */
struct car_now { float speed, grip, power, brakes; };   /* speed is the shift that stays on the car */
static float f01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static void upkeep(const struct race_block *b, float ahead, struct car_now *c) {
    c->grip = b->grip; c->power = b->power; c->brakes = b->brakes;
    if (b->grip_on == 1) {
        float d = b->grip_far - b->grip_near;
        c->grip *= d >= 1e-6f ? 1 - f01((ahead - b->grip_near) / d) : b->grip_far <= ahead ? 0 : 1;
    }
    if (b->band_on == 1) {
        float a = ahead - b->middle;
        c->speed = 0;
        if (a < 0) c->speed = b->behind * (b->behind_m >= 1e-6f ? f01(-a / b->behind_m) : 1);
        else if (a > 0) c->speed = b->ahead * (b->ahead_m >= 1e-6f ? f01(a / b->ahead_m) : 1);
    }
}
/* The race part's block (fn_114eb0) for a style and a mode, without the comparison of the cars. The random numbers of three styles: r, 0 to 5. */
static struct race_block script_block(int style, int mode, int r) {
    struct race_block b;
    memset(&b, 0, sizeof b);
    b.grip_on = b.band_on = b.spin_on = 1; b.grip = 0.2f; b.grip_near = -20; b.grip_far = 25; b.behind = 30; b.ahead = -50; b.behind_m = 100; b.ahead_m = 200; b.draft = 0.2f;
    b.spin[0] = 0.5f; b.spin[1] = 0.8f; b.spin[2] = 1.2f; b.spin[3] = 12;
    int own = 0, strong = 1;
    float m = mode == 0 ? 0.9f : mode == 2 ? 0.7f : mode == 3 ? 0.5f : mode == 4 ? 1.3f : 1;
#define SET(A, AM, MID, BM, B) (b.ahead = A, b.ahead_m = AM, b.middle = MID, b.behind_m = BM, b.behind = B)
#define HELP(P, G, BR) (b.power = P, b.grip = G, b.brakes = BR, b.drive = 1)
    switch (style) {
    case 1: SET(-45, 30, 5, 15, 50); break;
    case 2: SET(-30, 20, 5, 10, 50); break;
    case 3: SET(-30, 50, 0, 15, 45); b.grip = 0.1f; b.draft = 0.05f; break;
    case 4: SET(-50, 25 + r, 10 + 2 * r, 10, 40 + r); HELP(0.5f, 0.5f, 0.7f); own = 1; break;
    case 5: HELP(0.5f, 1, 0.7f); b.draft = 1; own = 1; break;
    case 6: SET(-50, 15, -5, 100, 0); strong = 0; break;
    case 7: case 21: case 22: case 23: SET(-50, 30 + r, 5, 15, 45 + r); break;
    case 9: SET(-50, 100, -20, 100, 30); b.spin_on = 0; break;
    case 10: SET(-50, 100, 0, 100, 30); break;
    case 11: SET(-50, 100, 30, 100, 30); break;
    case 12: SET(-50, 20, 10, 40, 50); HELP(0.5f, 0.5f, 1); break;
    case 13: SET(-50, 25, 10, 30, 50); HELP(0.5f, 0.5f, 1); break;
    case 14: SET(-50, 30, 20, 25, 50); HELP(0.5f, 0.5f, 1); break;
    case 15: case 16: SET(-50, 20, 5, 40, 40); HELP(0.5f, 0.5f, 1); break;
    case 17: SET(-50, 100, -20, 100, 30); b.grip = 0; b.draft = 0.1f; strong = 0; break;
    case 18: SET(-50, 10, 0, 30, 40); HELP(0.25f, 0.3f, 0.7f); break;
    case 19: SET(-50, 10, 0, 30, 40); HELP(0.34f, 0.5f, 0.7f); break;
    case 24: SET(-50, 30, 10, 20, 40); HELP(0.2f, 0.5f, 1); break;
    default: break;
    }
    (void)own;
    if (mode == 1) return b;
    if (mode == 4 && !strong) m = 1;
    b.power *= m; b.brakes *= m; b.behind *= m; b.draft *= m;
    if (mode == 3) { b.band_on = 0; b.draft = 0; if (b.grip > 0) b.grip = 0; }
    if (mode == 4 && strong) { b.drive = b.spin_on = 1; b.power = fmaxf(b.power, 0.5f); b.brakes = fmaxf(b.brakes, 0.5f); b.grip = fmaxf(b.grip, 0.3f); }
    return b;
}

/* the blocks of the other programs, as they give them (blocks.py), and the engine's own at the start of a route */
struct other { uint8_t grip_on; float n[3 + 1]; uint8_t lead_on; float lead[4]; uint8_t band_on; float band[5]; uint8_t drive; float brakes, draft; int spin; };
static const struct other OTHERS[] = {   /* the fifth is the nearest to a race: only the 0 instead of -20 tells it apart */
    { 1, { 0 }, 1, { -15, 30, 30, 7 }, 0, { 0 }, 0, 0, 0, 0 }, { 1, { 10, 25, 0.25f, 0.5f }, 1, { 50, 30, 100, 15 }, 0, { 0 }, 0, 0, 0, 0 },
    { 0, { 0, 0, 0.8f, 0.7f }, 1, { 20, 60, 100, 10 }, 0, { 0 }, 0, 0, 0, 0 }, { 1, { 1, 1, 0.25f, 0.5f }, 1, { 40, 18, 80, 12 }, 0, { 0 }, 0, 0, 0, 0 },
    { 1, { 0, 20, 0.1f, 0.2f }, 0, { 0 }, 1, { 10, 10, 30, 24, -10 }, 0, 0, 0, 1 }, { 0, { 0, 0, 0, 2 }, 1, { 30, 100, 100, 17 }, 0, { 0 }, 0, 0, 0, 0 },
    { 1, { 0, 0, 0, 2 }, 1, { 20, 100, 100, 15 }, 0, { 0 }, 0, 0, 0, 0 }, { 0, { 0 }, 1, { 40, 30, 100, 5 }, 1, { 20, 5, 100, 30, -50 }, 1, 1.5f, 0, 0 },
    { 1, { 10, -20, 0, 0.2f }, 0, { 0 }, 1, { 0, 3, 60, 3, -40 }, 0, 0, 0, 0 }, { 1, { 10, -20, 0, 0.2f }, 0, { 0 }, 1, { -3, 3, -70, 3, -80 }, 0, 0, 0, 0 },
    { 0, { 20, 30, 0, 4 }, 0, { 0 }, 1, { 0, 3, 100, 3, 50 }, 1, 1, 0.5f, 0 }, { 0, { 50, 100, 0, 5 }, 0, { 0 }, 1, { 10, 5, 100, 5, -50 }, 1, 1.5f, 0, 0 },
    { 0, { 50, 100, 0, 5 }, 0, { 0 }, 1, { 0, 5, 50, 25, -65 }, 1, 1, 0, 0 }, { 0, { 50, 100, 0, 3 }, 0, { 0 }, 1, { -10, 25, 50, 25, -65 }, 1, 1, 0, 0 },
    { 0, { 50, 100, 0, 5 }, 0, { 0 }, 1, { 25, 5, 150, 50, -50 }, 1, 1.5f, 0, 0 }, { 0, { 0, 0, 0, 5 }, 1, { -150, 150, 100, 25 }, 1, { 75, 50, 100, 50, -50 }, 1, 0.5f, 0, 0 },
    { 1, { -20, 20, 0, 1.5f }, 0, { 0 }, 1, { 10, 12, 65, 30, -50 }, 1, 1.5f, 0, 0 }, { 0, { 0 }, 1, { 40, 28, 100, 3.5f }, 1, { 30, 5, 50, 30, -50 }, 1, 1, 0, 0 },
    { 1, { 40, 80, 0, 0 }, 1, { 100, 50, 240, 25 }, 0, { 0, 100, 50, 200, -50 }, 0, 0, 0.2f, 1 },   /* the engine's */
};
#define N_OTHERS (int)(sizeof OTHERS / sizeof OTHERS[0])
static struct race_block other_block(int i) {
    const struct other *o = &OTHERS[i];
    struct race_block b;
    memset(&b, 0, sizeof b);
    b.grip_on = o->grip_on; b.grip_near = o->n[0]; b.grip_far = o->n[1]; b.power = o->n[2]; b.grip = o->n[3]; b.lead_on = o->lead_on; memcpy(b.lead, o->lead, sizeof b.lead);
    b.band_on = o->band_on; b.middle = o->band[0]; b.behind_m = o->band[1]; b.behind = o->band[2]; b.ahead_m = o->band[3]; b.ahead = o->band[4];
    b.drive = o->drive; b.brakes = o->brakes; b.draft = o->draft;
    if (o->spin) { b.spin_on = 1; b.spin[0] = 0.5f; b.spin[1] = 0.8f; b.spin[2] = 1.2f; b.spin[3] = 12; }
    return b;
}

/* ---- a race on that memory */
#define FREE_RACE 0x3B87E6A5u
static const uint32_t MISSIONS[] = { 0xE27526D0u, 0xFE9E9CD7u, 0x5CBDA7AEu, 0xED912B03u, 0x8B52C44Cu };
#define STAGED 0xD232246Du
static uint64_t g_threads, g_thread, g_route;
static int g_n;
static uint64_t entry(int i) { return g_base + RACE_TABLE + 4 + (uint64_t)i * 0x88; }
static uint32_t car_of(int i) { return 0x40000u + (uint32_t)i * 0x20001u; }
static struct race_block block(int i) { struct race_block b; memcpy(&b, mem(entry(i) + 0x14, sizeof b), sizeof b); return b; }
static int is(int i, const struct race_block *b) { struct race_block x = block(i); return !memcmp(&x, b, sizeof x); }
static void script_puts(int i, struct race_block b) { put(entry(i) + 0x14, &b, sizeof b); }
static void cars(int n) { g_n = n; put(g_base + RACE_TABLE, &n, 4); }
static void metres(int i, float m) { put(g_route + (uint64_t)i * 0x180 + 0x160, &m, 4); }
static void thread_is(int i, uint32_t program, uint32_t id, uint8_t state) {
    uint64_t t = g_thread + (uint64_t)i * 0x380;
    put(g_threads + (uint64_t)i * 8, &t, 8); put(t + 0x2B8, &program, 4); put(t + 0x350, &id, 4); put(t + 0x34C, &state, 1);
}
static void threads(uint16_t n) { put(g_base + RACE_THREADS + 8, &n, 2); }
static void rows(int band_off, int step) { assert(!rbr_set(band_off) && !rdr_set(step)); }
static void look(int n) { while (n--) { g_now += RACE_MS; race_tick(); } }
static void new_game(void) {
    memset(g_mem, 0, sizeof g_mem); g_pieces = 0; memset(g_on, 0, sizeof g_on);
    g_only_tab = g_dead = g_writes = lines = g_close_in = g_closed = g_own_gone = 0; g_between = g_after = NULL;
    piece(g_base + (RACE_TABLE & ~0xFFull)); piece(g_base + (RACE_THREADS & ~0xFFull));
    if (!mem(g_base + RACE_ME, 4)) piece(g_base + (RACE_ME & ~0xFFull));
    g_threads = piece(0x20000000); g_thread = piece(0x21000000); g_route = piece(0x22000000);
    put(g_base + RACE_THREADS, &g_threads, 8);
    race_new_game();
    g_now += 100000;
}
/* n cars with the player's as number me (its block is the engine's), all opponents in the given style and mode; the free race runs beside three others. */
static void race(int n, int me, int style, int mode) {
    new_game();
    put(g_base + RACE_ME, &me, 4);
    for (int i = 0; i < n; i++) {
        struct race_car c = { .car = car_of(i), .route = g_route + (uint64_t)i * 0x180, .kind = 1, .b = i == me ? other_block(N_OTHERS - 1) : script_block(style, mode, i % 6), .rest = { 0x1FFFF, 0x1FFFF, 7, 8, 9 } };
        put(entry(i), &c, sizeof c);
        metres(i, 1000 + 40.0f * (float)(me - i));
    }
    cars(n);
    thread_is(0, 0x17CA1D94u, 1, 2); thread_is(1, 0x26AEA22Eu, 2, 1); thread_is(2, FREE_RACE, 3, 2); thread_is(3, STAGED, 0, 2); thread_is(4, STAGED, 9, 5);   /* the last two are over */
    threads(5);
}
static float gap_speed(const struct race_block *b, float a) { struct car_now c = { 0 }; upkeep(b, a, &c); return c.speed; }

/* 1: every block of the race part is known as one, no other is; what the car gets from ours, at every distance */
static void arithmetic(void) {
    float worst = 0;
    for (int style = 0; style < 25; style++) for (int mode = 0; mode < 5; mode++) for (int r = 0; r < 6; r++) for (int cmp = 0; cmp < 4; cmp++) {
        struct race_block g = script_block(style, mode, r), o;
        if (cmp & 1) { g.grip_far *= 0.4f; g.behind *= 0.72f; g.ahead_m *= 1.5f; if (g.band_on) g.middle = -0.8f; }      /* the comparison of the cars, both ways */
        if (cmp & 2) { g.grip_far = 0; g.ahead *= 1.6f; g.behind_m *= 1.4f; g.grip = g.grip > 0 ? -0.1f : g.grip; }
        assert(race_games(&g) && !race_marked(&g));
        for (int step = RACE_EASY; step <= RACE_VERY_HARD; step++) {
            const struct race_step *d = &RACE_STEPS[step];
            race_make(&g, 0, step, &o);                    /* no rubber banding: the step's four numbers, wherever the car is */
            assert(race_marked(&o) && !race_games(&o));
            for (int a = -3000; a <= 3000; a++) {
                struct car_now c = { .speed = 77 };
                upkeep(&o, (float)a, &c);
                assert(c.speed == d->speed && c.grip == d->grip && c.power == d->power && c.brakes == d->brakes && !o.draft && !o.drive && !o.spin_on);
            }
            if (step == RACE_DEFAULT) continue;
            race_make(&g, 1, step, &o);                    /* on top of the game's */
            const float low = fminf(-75, g.ahead);         /* nobody slower than in the stock game */
            assert(race_marked(&o) && !race_games(&o));
            for (float a = -300; a <= 300; a += 0.5f) {
                struct car_now was = { .speed = 5 }, c = { .speed = 5 };
                upkeep(&g, a, &was); upkeep(&o, a, &c);
                assert(fabsf(c.power - was.power - d->power) < 1e-5f && fabsf(c.brakes - was.brakes - d->brakes) < 1e-5f);
                assert(step == RACE_EASY ? c.grip == was.grip : c.grip >= was.grip && c.grip <= was.grip + d->grip + 1e-5f);
                if (!g.band_on) { assert(c.speed == 5); continue; }   /* the end of a race: what stands on the car stays */
                float more = c.speed - was.speed;
                assert(c.speed >= low);
                assert(fabsf(more - d->speed) <= fabsf(d->speed) + 0.01f && more * d->speed >= -0.01f);        /* never the wrong way, never twice */
                if (!cmp && fabsf(more - d->speed) > worst) worst = fabsf(more - d->speed);
                if (a < g.middle - g.behind_m - 0.5f) assert(fabsf(more - d->speed) < 0.01f);   /* outside the band: all of it */
                if (a > g.middle + g.ahead_m + 0.5f) assert(fabsf(c.speed - fmaxf(was.speed + d->speed, low)) < 0.01f);
            }
        }
    }
    for (int i = 0; i < N_OTHERS; i++) { struct race_block b = other_block(i); assert(!race_games(&b) && !race_marked(&b)); }
    struct race_block g = script_block(13, 1, 0), o;
    race_make(&g, 1, RACE_VERY_HARD, &o); assert(gap_speed(&g, 100) == -50 && gap_speed(&o, 100) == -42 && gap_speed(&o, -100) == 58 && fabsf(gap_speed(&o, 20) - gap_speed(&g, 20) - 8) < 0.01f);
    g.ahead = -75; race_make(&g, 1, RACE_EASY, &o); assert(gap_speed(&g, 100) == -75 && gap_speed(&o, 100) == -75 && gap_speed(&o, -100) == 38);
    printf("arithmetic: on top of the rubber banding at most %.1f %% of speed is missing near the player\n", (double)worst);
}

/* 2: both rows in every combination, switched at any time, with the script writing new blocks: ours is always made from the game's last one */
static void combinations(void) {
    unsigned seed = 1;
    for (int band_off = 0; band_off < 2; band_off++) for (int step = 1; step <= 4; step++) {
        struct race_block game[8], o;
        race(8, 3, 13, 1);
        for (int i = 0; i < 8; i++) game[i] = block(i);
        rows(band_off, step); look(1);
        for (int turn = 0; turn < 3000; turn++) {
            int b = rbr_get(), s = rdr_get();
            for (int i = 0; i < 8; i++) {
                if (i == 3 || (!b && s == RACE_DEFAULT)) { assert(is(i, &game[i])); continue; }   /* the player's car, and both rows on the game's own */
                race_make(&game[i], !b, s, &o);
                assert(is(i, &o));
            }
            int w = g_writes;
            look(2); assert(g_writes == w);                /* nothing new: nothing is written */
            seed = seed * 1103515245 + 12345;
            unsigned v = seed >> 16;
            if (v % 3 == 0) { int i = (int)(v / 3 % 8); if (i != 3) { game[i] = script_block((int)(v / 24 % 25), (int)(v / 7 % 5), (int)(v % 6)); script_puts(i, game[i]); } }
            else if (v % 3 == 1) rows((int)(v / 3 % 2), 1 + (int)(v / 6 % 4));
            look(1);
        }
        rows(0, RACE_DEFAULT); look(1);
        for (int i = 0; i < 8; i++) assert(is(i, &game[i]));
    }
}

/* 3: which program runs decides, and in doubt nothing is written */
static void programs(void) {
    struct race_block g = script_block(1, 1, 0);
    race(6, 0, 1, 1); rows(1, 4); look(1);
    assert(g_writes == 5 && lines == 2 && strstr(logged, "3 scripts run: 17ca1d94 26aea22e 3b87e6a5"));
    look(5); assert(lines == 2 && verdict == CHECK_OK && strstr(text, "No Rubber Banding on, Race Difficulty 4, 5 of 5 opponents have our numbers, 5 blocks written"));
    for (int m = 0; m < 5; m++) {                          /* the races of the story whose scripts were read */
        race(6, 0, 1, 1); thread_is(2, MISSIONS[m], 3, 1); rows(1, 2); look(1); assert(g_writes == 5);
        race(6, 0, 1, 1); thread_is(3, MISSIONS[m], 8, 1); rows(0, 3); look(1); assert(g_writes == 5);
    }
    for (int k = 0; k < 7; k++) {
        race(6, 0, 1, 1); rows(1, 4);
        switch (k) {
        case 0: thread_is(2, 0xD0D0D0D0u, 3, 2); break;   /* a program nobody knows */
        case 1: thread_is(3, STAGED, 8, 1); break;        /* the staged one beside the free race */
        case 2: thread_is(2, FREE_RACE, 0, 2); break;     /* the name is left of a race that is over */
        case 3: thread_is(2, FREE_RACE, 3, 4); break;
        case 4: threads(0); break;                         /* lists that are not as we know them */
        case 5: threads(1025); break;
        case 6: { uint64_t bad = 0x1234; put(g_threads + 8, &bad, 8); break; }
        }
        look(30);
        assert(!g_writes && is(1, &g) && lines && lines <= 2 && verdict == CHECK_WAITS && strstr(text, "nothing is written"));
        if (k > 1) continue;
        thread_is(2, FREE_RACE, 3, 2); thread_is(3, STAGED, 0, 1); look(11); assert(g_writes == 5);   /* and then it is one */
    }
    race(6, 0, 1, 1); rows(1, 3); look(3); assert(g_writes == 5);   /* the program ends, or the staged one comes, in a race: the game's come back */
    thread_is(3, STAGED, 8, 1); look(12); assert(is(1, &g) && is(5, &g) && g_writes == 10);
    for (int i = 0; i < N_OTHERS; i++) {                   /* the cars of other programs, and a chase beside a race */
        struct race_block b = other_block(i);
        race(6, 0, 1, 1); rows(1, 4);
        for (int c = 1; c < 6; c++) script_puts(c, b);
        look(30); assert(!g_writes && lines == 1 && strstr(logged, "none, but 6 cars on a route have other numbers") && is(3, &b));
        script_puts(2, g); look(12); assert(g_writes == 1 && is(3, &b) && !is(2, &g));
    }
}

/* 4: cars leave (the last entry takes the free place) and the script writes, also between our look and our write */
static void script_new(void) { script_puts(1, script_block(13, 2, 0)); }
static void swap(int a) {
    struct race_car last;
    memcpy(&last, mem(entry(g_n - 1), sizeof last), sizeof last); put(entry(a), &last, sizeof last); cars(g_n - 1);
}
static void first_leaves(void) { swap(1); }
static void changing(void) {
    struct race_block o, g13 = script_block(13, 2, 0), g1 = script_block(1, 1, 5);
    race(7, 0, 1, 1); rows(1, 4); g_between = script_new; look(1);
    assert(is(1, &g13) && g_writes == 5);                  /* it is not what we looked at any more */
    look(1); race_make(&g13, 0, 4, &o); assert(is(1, &o)); rows(0, 2); look(1); assert(is(1, &g13));

    race(7, 0, 1, 1); rows(1, 4); g_between = first_leaves; look(1);
    assert(g_n == 6 && is(1, &g1)); look(2);               /* entry 1 is car 6 now, untouched, then ours */
    race_make(&g1, 0, 4, &o); assert(is(1, &o)); rows(0, 2); look(1); assert(is(1, &g1));

    race(7, 0, 1, 1); rows(0, 4); g_after = first_leaves; look(1); look(2);   /* right after the write */
    { struct race_block g = script_block(1, 1, 0); race_make(&g, 1, 4, &o); assert(is(1, &o)); }
    rows(0, 2); look(2); { struct race_block g = script_block(1, 1, 0); assert(is(1, &g)); }

    race(7, 0, 1, 1); rows(1, 3); look(3);
    while (g_n > 1) { swap(1); look(3); for (int i = 1; i < g_n; i++) { struct race_block b = block(i); assert(race_marked(&b)); } }
    look(10); assert(!strstr(logged, "over")); look(30); assert(strstr(logged, "Race: over, No Rubber Banding on, Race Difficulty 3: the farthest opponents were 0 m ahead and 240 m behind, 6 blocks"));
    assert(!g_race.on && !g_race.n);
}

/* 5: numbers that make no sense, memory that is gone, a safe start, ours from before Leonida was loaded again, both rows on the game's own */
static void odd(void) {
    const float nan_ = NAN;
    struct race_block g = script_block(1, 1, 0), o;
    race(6, 0, 1, 1); rows(1, 4); { int n = 65; put(g_base + RACE_TABLE, &n, 4); } look(30); assert(!g_writes && verdict == CHECK_WRONG); cars(6); look(10); assert(g_writes == 5);
    race(6, 0, 1, 1); rows(1, 4); { int n = -1; put(g_base + RACE_TABLE, &n, 4); } look(30); assert(!g_writes);
    race(6, 0, 1, 1); rows(1, 4); g_dead = 1; look(30); assert(!g_writes && !lines); g_dead = 0; look(10); assert(g_writes == 5);
    race(6, 0, 1, 1); rows(1, 4);
    { uint32_t none = RACE_NOBODY; uint64_t null = 0, low = 0x40; put(entry(1), &none, 4); put(entry(2) + 8, &null, 8); put(entry(3) + 8, &low, 8); }
    look(3); assert(g_writes == 2 && is(1, &g) && is(2, &g) && is(3, &g));
    for (size_t at = 4; at < 0x60; at += 4) {              /* one number of a block broken: it is not one of a race */
        struct race_block b = g;
        if (at == offsetof(struct race_block, lead_on) || at == offsetof(struct race_block, band_on) || at == offsetof(struct race_block, drive) || at == offsetof(struct race_block, spin_on)) { uint32_t x = 0x101; memcpy((uint8_t *)&b + at, &x, 4); }
        else if (at > offsetof(struct race_block, lead_on) && at < offsetof(struct race_block, band_on)) continue;   /* switched off by lead_on */
        else memcpy((uint8_t *)&b + at, &nan_, 4);
        race(3, 0, 1, 1); rows(1, 4); script_puts(1, b); look(2); assert(is(1, &b) && g_writes == 1);
    }
    race(6, 0, 1, 1); rows(1, 4); g_only_tab = 1; look(30); assert(!g_writes && lines == 2 && is(1, &g) && strstr(text, "a safe start"));
    race(6, 0, 1, 1); look(30); assert(!g_writes && lines == 2 && strstr(text, "both rows stand on the game's own"));   /* the log has the race all the same */
    rows(0, 1); look(1); assert(g_writes == 5 && lines == 3 && strstr(logged, "until now, No Rubber Banding off, Race Difficulty 2: the farthest opponents were 0 m ahead and 200 m behind"));

    race(6, 0, 1, 1); rows(0, 4); look(1); race_new_game(); look(20);      /* loaded again: ours is known by its mark and never taken for the game's */
    assert(verdict == CHECK_WAITS && strstr(text, "0 of 5 opponents have our numbers"));
    race_make(&g, 1, 4, &o); assert(is(1, &o) && g_writes == 5); rows(0, 2); look(2); assert(is(1, &o));
    rows(0, 3); script_puts(1, g); look(1); race_make(&g, 1, 3, &o); assert(is(1, &o) && g_writes == 6);
    race(6, 0, 1, 1); rows(1, 4); look(1); { struct race_block b = block(1); b.power = 0.9f; script_puts(1, b); rows(0, 2); look(2); assert(is(1, &b) && is(2, &g)); }   /* another mod's hand in it: left alone */

    race(6, 0, 1, 1); rows(1, 1); script_puts(0, g); look(30); assert(g_writes == 5 && is(0, &g));   /* never the player's car, whatever its block */
    new_game(); rows(1, 4); g_reads = 0; look(100); assert(g_reads <= 12 && !lines && !g_writes);   /* no race: one number once a second */
    assert(rdr_set(0) && rdr_set(5) && rdr_get() == 4);
}
/* 6: an opponent whose drive is started anew, races started again and again, a game that closes at any moment */
static void later(void) {
    struct race_block start = other_block(N_OTHERS - 1), g = script_block(1, 1, 0), o;
    race(6, 0, 1, 1); rows(1, 4); look(3); int l = lines;
    script_puts(2, start); look(30);                       /* the engine's own numbers: left alone, said once, counted */
    assert(is(2, &start) && g_writes == 5 && lines == l + 1 && strstr(logged, "1 of 5 opponents had our numbers") && verdict == CHECK_OK && strstr(text, "4 of 5 opponents have our numbers"));
    script_puts(2, g); look(1); race_make(&g, 0, 4, &o); assert(is(2, &o) && strstr(text, "5 of 5 opponents")); rows(0, 2); look(1); assert(is(2, &g));

    race(8, 0, 1, 1); rows(1, 3); look(1); race_make(&g, 0, 3, &o);
    for (int again = 1; again < 40; again++) {             /* other cars each time and never 3 s without one */
        for (int i = 1; i < 8; i++) { uint32_t car = car_of(i + 8 * again); put(entry(i), &car, 4); script_puts(i, g); }
        look(2);
        for (int i = 1; i < 8; i++) assert(is(i, &o));
    }
    rows(0, 2); look(1); for (int i = 1; i < 8; i++) assert(is(i, &g));

    int all = 0;
    for (int k = 1; ; k++) {                               /* it closes at read k of the first look: 1000 threads, 23 opponents */
        race(24, 0, 1, 1); rows(1, 4);
        for (int i = 0; i < 1000; i++) { uint64_t t = g_thread; put(g_threads + (uint64_t)i * 8, &t, 8); }
        thread_is(0, FREE_RACE, 3, 2); threads(1000);
        g_close_in = k; g_reads = 0; look(1);
        if (!g_closed) { all = g_reads; assert(g_writes == 23); break; }
    }
    assert(all > 1000 + 23 * 3);
}
int main(void) {
    arithmetic(); combinations(); programs(); changing(); odd(); later();
    printf("races: rows, programs, cars that leave, broken tables: ok\n");
    return 0;
}
