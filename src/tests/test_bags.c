/* needs: HAS_WORLD */
/* Clothes at Motorcycle Bags: the game's table of loaded scripts and the piece of the script gamemodes on the PC (the real bytes of both versions),
   with the game's own way to a script and the few instructions that decide; loads, other mods, broken tables and a game that closes. */
#include <assert.h>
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
static struct { uint64_t at; uint8_t b[0x800]; } g_mem[12];
static int g_pieces, g_reads, g_writes, g_stops, g_stopped, g_dead, g_no_write, g_half;
static int g_close_in, g_closed, g_most = 16;      /* the game closes at this read from now; reads since then */
static const uint64_t g_base = 0x7000000;
static uint8_t *mem(uint64_t a, size_t n) {
    for (int i = 0; i < g_pieces; i++) if (a >= g_mem[i].at && a + n <= g_mem[i].at + sizeof g_mem[i].b) return g_mem[i].b + (a - g_mem[i].at);
    return NULL;
}
static uint64_t piece(uint64_t at) { assert(g_pieces < 12); memset(g_mem[g_pieces].b, 0, sizeof g_mem[0].b); g_mem[g_pieces++].at = at; return at; }
static void put(uint64_t a, const void *v, size_t n) { uint8_t *p = mem(a, n); assert(p); memcpy(p, v, n); }
static void put32(uint64_t a, uint32_t v) { put(a, &v, 4); }
static void put64(uint64_t a, uint64_t v) { put(a, &v, 8); }
static uint64_t get(uint64_t a, size_t n) { uint64_t v = 0; uint8_t *p = mem(a, n); assert(p); memcpy(&v, p, n); return v; }

/* ---- vipatch.c, live_code.h, workout.h and log_check.h on this memory */
static int g_on[N_GROUPS], g_only_tab, g_own_gone; static const int g_pid = 7;
static long g_play_s;
static char logged[512], text[192]; static int verdict, lines;
static uint64_t g_place;                            /* the only place that may be written */
static int phys_rw(uint64_t a, void *b, size_t n, int w) {
    uint8_t *p = mem(a, n);
    if (g_closed) { assert(!w); assert(++g_closed <= 1 + g_most); }
    else if (!w && g_close_in && !--g_close_in) g_closed = 1;
    g_reads += !w;
    if (!p || g_dead || (w && g_no_write)) return -1;
    if (w && g_half) { assert(g_stopped && a == g_place); g_half--; *p = *(uint8_t *)b; return -1; }   /* only the first byte gets in */
    if (w) { assert(g_stopped && n == 2 && a == g_place); g_writes++; memcpy(p, b, n); } else memcpy(b, p, n);
    return 0;
}
static int own_gone(int pid) { assert(pid == g_pid); return g_own_gone |= g_closed != 0; }
static void (*g_between)(void);                     /* what the game does between our look and the stop */
static int game_stop(void) { if (own_gone(g_pid)) return -1; if (g_between) { g_between(); g_between = NULL; } g_stopped = 1; g_stops++; return 0; }
static void game_cont(void) { assert(g_stopped); g_stopped = 0; }
static int cfg_index(const char *k) { for (int i = 0; i < N_GROUPS; i++) if (!strcmp(GROUPS[i].name, k)) return i; return -1; }
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); lines++; if (getenv("SHOW")) puts(logged); }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_value(const char *n, int ok, const char *f, ...) { assert(cfg_index(n) >= 0); verdict = ok; va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
static int gym_ptr(uint64_t at, uint64_t *p) { return phys_rw(at, p, 8, 0) || *p < 0x10000 || *p >> 47 ? -1 : 0; }
#include "bags.h"

/* ---- the game: 40 bytes before the place and 56 from it on, from the script file of each version */
static const char *const SCRIPT = BAG_AT == 0x26E315
    ? "8fdc32ea676785dc325eb2c9a7f11fcdd53f24e80bd0038b1d7a087545d5f143b659c6aa94a087511a9076e10894a7b61a906919aadd0b7be11ba087bcdc321b6a2f38f1f6c2099b4aa4b017e05e7be1eda08786dc32ed676785b017e05e7be1"
    : "8fdc32ea676785dc325eb2c9a7f11fcdb5d6c9e80bd0038b1d7a087545d5f143b659c6aa94a087511a9076e10894a7b61a906919aadd0b7be11ba087bcdc321b6a2f38f1f6c2099b4aa4b017e05e7be1eda08786dc32ed676785b017e05e7be1";
#define TABLE 0x20000400ull          /* the object the pointer leads to */
#define SLOTS 0x21000000ull
#define NODES 0x22000000ull
#define HEADS 0x23000000ull
#define PROGRAM 0x24000000ull
#define PROGRAM_2 0x25000000ull
#define HEAD_N 61u
#define SLOT_SIZE 24u
#define SLOT 9u
static const uint32_t CHAIN[] = { 0xEB46413Cu, BAG_PROGRAM + 3 * HEAD_N, BAG_PROGRAM + HEAD_N, BAG_PROGRAM };   /* the last three in one chain, ours at its end */
/* The game's own lookup (0x6D584F0 / 0x6E3E750), instruction by instruction. */
static uint64_t games_lookup(uint32_t name) {
    uint64_t q = get(g_base + BAG_SCRIPTS, 8);
    if (!name) return 0;
    uint32_t i = (uint32_t)get(get(q - 0x20, 8) + 4ull * (name % (uint32_t)get(q - 0x18, 4)), 4);
    for (; i != 0xFFFFFFFF; i = (uint32_t)get(get(q - 0x30, 8) + 12ull * i + 8, 4)) {
        uint64_t node = get(q - 0x30, 8) + 12ull * i;
        if (get(node, 4) != name) continue;
        uint32_t h = (uint32_t)get(node + 4, 4);
        if (h == 0xFFFFFFFF || (h & 0x3FFFFF) == 0x3FFFFF) return 0;
        return get(get(q - 0x70, 8) + (uint32_t)((h & 0x3FFFFF) * (uint32_t)get(q - 0x68, 4)), 8);
    }
    return 0;
}
static uint64_t code_page(uint64_t program) { return program + 0x1000000 * 16; }
/* The script comes into memory: its header and the piece of its code. */
static void load(uint64_t program) {
    uint8_t b[96];
    const uint64_t code = code_page(program) + 0x400 - BAG_AT;
    for (int i = 0; i < 96; i++) { unsigned v; assert(sscanf(SCRIPT + 2 * i, "%2x", &v) == 1); b[i] = (uint8_t)v; }
    assert(!SCRIPT[192]);
    put(code + BAG_AT - 40, b, sizeof b);
    put32(program + 0x10, BAG_PROGRAM); put64(program + 0xE8, code); put64(program + 0xF0, code + BAG_LENGTH); put32(program + 0xF8, BAG_LENGTH);
    put64(SLOTS + SLOT * SLOT_SIZE, program);
    g_place = code + BAG_AT;
}
static void unload(void) { put64(SLOTS + SLOT * SLOT_SIZE, 0); }
static void fresh(int on) {
    memset(g_on, 0, sizeof g_on); g_on[cfg_index(BAG_KEY)] = on;
    g_pieces = g_reads = g_writes = g_stops = g_stopped = g_dead = g_no_write = g_half = g_close_in = g_closed = g_own_gone = g_only_tab = lines = 0; verdict = -1;
    logged[0] = text[0] = 0; g_between = NULL;
    g_play_s = 100;
    piece(g_base + BAG_SCRIPTS - 0x400); piece(g_base + PLAYER_PED - 0x400); piece(TABLE - 0x400); piece(SLOTS); piece(NODES); piece(HEADS);
    piece(PROGRAM); piece(PROGRAM_2); piece(code_page(PROGRAM)); piece(code_page(PROGRAM_2));
    put64(g_base + BAG_SCRIPTS, TABLE); put64(g_base + PLAYER_PED, 0x12345678);
    put64(TABLE - 0x70, SLOTS); put32(TABLE - 0x68, SLOT_SIZE); put32(TABLE - 0x64, 40); put64(TABLE - 0x30, NODES); put64(TABLE - 0x20, HEADS); put32(TABLE - 0x18, HEAD_N);
    for (uint32_t i = 0; i < HEAD_N; i++) put32(HEADS + 4 * i, 0xFFFFFFFF);
    for (uint32_t i = 0; i < 4; i++) {
        uint32_t *head = (uint32_t *)(void *)mem(HEADS + 4 * (CHAIN[i] % HEAD_N), 4), next = 0xFFFFFFFF;
        const uint32_t node = 20 + i;
        if (*head == 0xFFFFFFFF) *head = node;
        else { uint32_t k = *head; while ((next = (uint32_t)get(NODES + 12 * k + 8, 4)) != 0xFFFFFFFF) k = next; put32(NODES + 12 * k + 8, node); }
        put32(NODES + 12 * node, CHAIN[i]); put32(NODES + 12 * node + 4, 0x05400000u | (SLOT - 3 + i)); put32(NODES + 12 * node + 8, 0xFFFFFFFF);
    }
    load(PROGRAM);
    bag_new_game();
}
static void play(int seconds) { while (seconds--) { g_play_s++; bag_tick(); } }
/* What the script does with a kind of storage: number = (its two bytes x 0x3315) & 0xFFFF, 0x21 to 0x24 push 0 to 3; then "greater: 0, else 1". */
static int page_turns(uint64_t program, int kind) {
    const uint64_t code = get(program + 0xE8, 8);
    const int pushed = (int)(((uint32_t)get(code + BAG_AT, 2) * 0x3315u) & 0xFFFF) - 0x21;
    assert(program == games_lookup(BAG_PROGRAM) && pushed >= 0 && pushed <= 3);
    assert((((uint32_t)get(code + BAG_AT + 8, 2) * 0x3315u) & 0xFFFF) == 0x22);   /* the 1 of the answer is another place and stays */
    return kind <= pushed;
}
enum { SITTING, TRUNK, BIKE, NOTHING };
static void only_bikes(uint64_t p, int bike) { assert(page_turns(p, SITTING) && page_turns(p, TRUNK) && page_turns(p, BIKE) == bike && !page_turns(p, NOTHING)); }
/* All bytes of the script but our two are the game's. */
static void rest_is_games(uint64_t program) {
    for (int i = 0; i < 96; i++) { unsigned v; assert(sscanf(SCRIPT + 2 * i, "%2x", &v) == 1); if (i / 2 != 20) assert(get(get(program + 0xE8, 8) + BAG_AT - 40 + (uint64_t)i, 1) == v); }
}

static void normal(void) {
    fresh(0); play(20); assert(!g_writes && !g_stops && g_reads < 24); only_bikes(PROGRAM, 0);       /* off: one look, then nothing at all */
    int at_rest = g_reads; play(600); assert(g_reads == at_rest);
    bgr_set(1); assert(g_writes == 1 && g_stops == 1 && strstr(logged, "the clothes can be opened there")); only_bikes(PROGRAM, 1); rest_is_games(PROGRAM);
    play(4); assert(verdict == CHECK_OK && !strcmp(text, "the clothes open at the bags"));
    play(600); assert(g_writes == 1 && g_stops == 1 && lines == 1);
    bgr_set(0); assert(g_writes == 2 && strstr(logged, "the game's own again")); only_bikes(PROGRAM, 0); rest_is_games(PROGRAM);
    play(600); assert(g_writes == 2 && g_stops == 2);
    fresh(1); play(3); assert(g_writes == 1); only_bikes(PROGRAM, 1);                                /* on from the start */
    put64(g_base + PLAYER_PED, 0); g_reads = 0; play(10); assert(g_reads == 5);                      /* a save loads: nothing but the look for the player */
}
static void loads(void) {
    fresh(1); play(3); assert(g_writes == 1);
    unload(); play(4); assert(verdict == CHECK_WAITS && strstr(text, "not loaded") && g_writes == 1);
    load(PROGRAM_2); play(4); assert(g_writes == 2 && verdict == CHECK_OK); only_bikes(PROGRAM_2, 1);   /* at another address */
    play(60); load(PROGRAM_2); only_bikes(PROGRAM_2, 0); play(4); assert(g_writes == 3); only_bikes(PROGRAM_2, 1);   /* at the same one */
    for (int i = 0; i < 40; i++) { play(20); load(i & 1 ? PROGRAM_2 : PROGRAM); play(3); }           /* many loads are no fight with another mod */
    assert(g_writes == 43 && verdict == CHECK_OK);
    unload(); bgr_set(0); assert(g_writes == 43); load(PROGRAM); play(10); only_bikes(PROGRAM, 0); assert(g_writes == 43);
    fresh(1); put32(HEADS + 4 * (BAG_PROGRAM % HEAD_N), 0xFFFFFFFF); play(4); assert(!g_writes && verdict == CHECK_WAITS && strstr(logged, "not loaded, nothing is written"));
    fresh(1); put32(NODES + 12 * 23 + 4, 0xFFFFFFFF); play(4); assert(!g_writes && verdict == CHECK_WAITS && !games_lookup(BAG_PROGRAM));
    fresh(1); put64(g_base + BAG_SCRIPTS, 0); play(4); assert(!g_writes && verdict == CHECK_WAITS);
}
static void moves(void) { memset(mem(code_page(PROGRAM), 0x800), 0xEE, 0x800); load(PROGRAM_2); }
static void goes(void) { unload(); g_place = 0; memset(mem(code_page(PROGRAM), 0x800), 0xEE, 0x800); }
static void ours_already(void) { put(g_place, BAG_OURS, 2); }
static void at_the_stop(void) {
    fresh(1); g_between = moves; play(2); assert(g_writes == 1); only_bikes(PROGRAM_2, 1); assert(get(code_page(PROGRAM) + 0x400, 2) == 0xEEEE);
    fresh(1); g_between = goes; play(2); assert(!g_writes && !g_stopped && verdict == CHECK_WAITS);
    fresh(1); g_between = ours_already; play(2); assert(!g_writes && !g_stopped && verdict == CHECK_OK);
    fresh(1); g_no_write = 1; play(60); assert(g_stops == 1 && !g_stopped && verdict == CHECK_WRONG && strstr(logged, "could not be written"));   /* once, not every two seconds */
}
static void others(void) {
    for (int i = 0; i < (int)sizeof BAG_CODE; i++) {                                                  /* any other byte around the place, or in it */
        fresh(1); *mem(g_place - BAG_BEFORE + (uint64_t)i, 1) ^= 0x40; play(20); assert(!g_writes && !g_stops && verdict == CHECK_WRONG && strstr(text, "another mod"));
        bgr_set(0); play(20); assert(!g_writes);
    }
    fresh(1); play(3); *mem(g_place, 1) ^= 0x40; bgr_set(0); play(20); assert(g_writes == 1);         /* no longer ours: off leaves it */
    fresh(0); put(g_place, BAG_OURS, 2); play(60); assert(!g_writes && lines == 1 && strstr(logged, "the work of a Leonida before this one or of another mod")); bgr_set(0); play(20); assert(!g_writes);
    fresh(1); put(g_place, BAG_OURS, 2); play(3); assert(!g_writes && verdict == CHECK_OK); bgr_set(0); assert(g_writes == 1); only_bikes(PROGRAM, 0);   /* Leonida loaded again: ours */
    fresh(1); for (int i = 0; i < 100; i++) { play(2); put(g_place, BAG_CODE + BAG_BEFORE, 2); }      /* somebody puts the game's back each time */
    assert(g_writes == 1 + BAG_FIGHTS && strstr(logged, "again and again") && verdict == CHECK_WRONG);
    bgr_set(1); assert(g_writes == 2 + BAG_FIGHTS);                                                   /* switched again: tried again */
}
static void after_review(void) {
    fresh(1); g_half = 1; play(4); only_bikes(PROGRAM, 0); rest_is_games(PROGRAM);                    /* half a write: the game's bytes are whole again */
    assert(g_writes == 1 && g_stops == 1 && !g_stopped && verdict == CHECK_WRONG && strstr(logged, "could not be written"));
    bgr_set(1); only_bikes(PROGRAM, 1); g_half = 1; bgr_set(0); only_bikes(PROGRAM, 1); bgr_set(0); only_bikes(PROGRAM, 0);   /* off, half of it: ours whole again, then off */
    fresh(1); play(2); for (int i = 1; i <= 8; i++) { play(6); load(PROGRAM); } play(4);              /* the same save eight times, 6 s of play each: no fight */
    assert(g_writes == 9 && verdict == CHECK_OK); only_bikes(PROGRAM, 1);
    fresh(0); for (int i = 0; i < 50; i++) { bgr_set(1); only_bikes(PROGRAM, 1); bgr_set(0); only_bikes(PROGRAM, 0); }        /* on and off within one second */
    rest_is_games(PROGRAM); assert(g_writes == 100 && g_stops == 100);
    fresh(0); put(g_place, BAG_OURS, 2); play(20); bgr_set(1); bgr_set(0); only_bikes(PROGRAM, 0);    /* a Leonida before this one, row off since: on and off puts it right */
}
static void odd(void) {
    static const struct { uint64_t at; int n; } FIELD[] = { { TABLE - 0x70, 8 }, { TABLE - 0x68, 4 }, { TABLE - 0x64, 4 }, { TABLE - 0x30, 8 }, { TABLE - 0x20, 8 }, { TABLE - 0x18, 4 },
        { HEADS + 4 * (BAG_PROGRAM % HEAD_N), 4 }, { NODES + 12 * 23, 4 }, { NODES + 12 * 23 + 4, 4 }, { NODES + 12 * 21 + 8, 4 }, { SLOTS + SLOT * SLOT_SIZE, 8 }, { PROGRAM + 0x10, 4 },
        { PROGRAM + 0xE8, 8 }, { PROGRAM + 0xF8, 4 } };
    static const uint64_t BAD[] = { 0, 1, 0xFFFF, 0x7FFFFFFFFFFFull, ~0ull, 0x123456789ABCull, 0x8000000000000000ull };
    for (size_t f = 0; f < sizeof FIELD / sizeof FIELD[0]; f++) for (size_t b = 0; b < sizeof BAD / sizeof BAD[0]; b++) {
        fresh(1); put(FIELD[f].at, &BAD[b], (size_t)FIELD[f].n);
        if (f == 2 && BAD[b] == 0xFFFF) continue;                                                     /* more slots than there are: harmless */
        play(20); assert(!g_writes && !g_stops && verdict != CHECK_OK && text[0]);
    }
    fresh(1); put32(NODES + 12 * 22 + 8, 21); play(4); assert(!g_writes && verdict == CHECK_WRONG);   /* a chain in a circle */
    fresh(1); put32(PROGRAM + 0xF8, BAG_LENGTH + 1); play(4); assert(!g_writes && strstr(text, "not the one we know"));
    fresh(1); g_only_tab = 1; play(20); assert(!g_writes && !g_stops && verdict == CHECK_WAITS); bgr_set(0); bgr_set(1); assert(!g_writes && strstr(logged, "safe start"));
    fresh(1); g_dead = 1; play(20); assert(!g_writes);
}
static void closes(void) {                          /* the game closes at any read: no write after it, 16 reads at most until we notice */
    int whole;
    fresh(1); play(2); whole = g_reads; assert(whole > 10 && g_writes == 1);
    for (int i = 1; i <= whole; i++) { fresh(1); g_close_in = i; play(2); assert(g_closed && !g_stopped && g_writes <= 1); own_gone(g_pid); }
    for (int i = 1; i <= whole; i++) { fresh(1); play(2); g_close_in = i; int w = g_writes; bgr_set(0); assert(!g_stopped && g_writes <= w + 1); }
}
int main(void) {
    normal(); loads(); at_the_stop(); others(); after_review(); odd(); closes();
    printf("bags: the clothes open at a trunk and at a motorcycle's bags with the row on, 55 bytes compared, loads, other mods, broken tables and a closing game pass\n");
    return 0;
}
