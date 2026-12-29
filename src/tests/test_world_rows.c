/* needs: HAS_WORLD */
/* The Weather and Time of Day rows against a simulated game: its weather state, its season tables, and what
   asm/weather_req.asm does with a request. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"

static uint64_t g_base = 0x400000;
static int g_own = 1, g_on[N_GROUPS], hooked, hook_bad, write_bad, logs, live_writes, writes, notes;
static char last_note[256];
static unsigned char weather[0x800], clock_data[32], story[16], box[0x40], vals[0x100], heap[0x8000], skies[0x300];
static void *region(uint64_t a, size_t n) {
    const struct { uint64_t addr; void *data; size_t len; } blocks[] = {
        {g_base + WX_TYPES, weather, sizeof weather}, {g_base + WF_CLOCK, clock_data, sizeof clock_data},
        {g_base + WF_FLAGS, story, sizeof story}, {g_base + 0xE818600u, box, sizeof box},
        {g_base + OWNTOG_VAL_0, vals, sizeof vals}, {g_base + 0xE81B400u, skies, sizeof skies}, {0x1000, heap, sizeof heap},
    };
    for (unsigned i = 0; i < sizeof blocks / sizeof *blocks; i++)
        if (n <= blocks[i].len && a - blocks[i].addr <= blocks[i].len - n)
            return (unsigned char *)blocks[i].data + (a - blocks[i].addr);
    return NULL;
}
static void put(uint64_t a, const void *p, size_t n) { void *d = region(a, n); assert(d); memcpy(d, p, n); }
static void i32(uint32_t rva, int32_t v) { put(g_base + rva, &v, 4); }
static int32_t get(uint32_t rva) { int32_t v; void *s = region(g_base + rva, 4); assert(s); memcpy(&v, s, 4); return v; }
static void u64(uint64_t a, uint64_t v) { put(a, &v, 8); }
static uint64_t no_write;                       /* a write there fails */
static int cf_prd(void *c, uint64_t a, void *p, size_t n) { (void)c; void *s = region(a, n); if (!s) return -1; memcpy(p, s, n); return 0; }
static int cf_pwr(void *c, uint64_t a, const void *p, size_t n) { (void)c; if (a == no_write) return -1; put(a, p, n); writes++; return 0; }
static int cfg_index(const char *k) { return !strcmp(k, "Rain fix"); }
static int64_t now_ms(void) { return 0; }
static int64_t wf_latest_save(void) { return 0; }
__attribute__((unused)) static int guest_in_game(void) { return 0; }
static void lg(const char *f, ...) { (void)f; logs++; }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last_note, sizeof last_note, f, a); va_end(a); notes++; }
#define switched notify
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static int row_here(uint32_t rva, uint32_t key) { (void)rva; (void)key; return 1; }
static int live_state(const struct pline *l, int n) { assert(l == gWR && n == N_LINES(gWR)); return hook_bad ? -1 : hooked; }
static int live_write(const struct pline *l, int n, int on) { (void)l; (void)n; if (write_bad) return -1; hooked = on; live_writes++; return 0; }
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static int lines_state(const struct pline *l, int n) { (void)l; (void)n; return S_MIXED; }   /* no season code here */
static int lines_write(const struct pline *l, int n, int on) { (void)l; (void)n; (void)on; assert(0); return -1; }
static int game_stop(void) { assert(0); return -1; }
static void game_cont(void) {}
#include "world_rows.h"
#pragma GCC diagnostic pop

#define TYPES 46
#define PIN    WF_PINNED
#define ROW_WX OWNTOG_VAL_46
#define ROW_TD OWNTOG_VAL_47
enum { STORY, SUNNY, CLOUDS, SUMMER_HAZE, OVERCAST, FOG, THICK_FOG, DRIZZLE, LIGHT_RAIN, RAIN, HEAVY_RAIN, RAIN_AND_THUNDER, THUNDERSTORM, HURRICANE };
static int sched = 19;                          /* the type the season's schedule has now */
static struct wf_clock now_c;
static void game(void) {                        /* one second of the game: the request hook, the schedule, the timed change */
    struct wr_box b;
    struct wr_block w;
    memcpy(&b, box, sizeof b);
    memcpy(&w, region(g_base + WR_CUR, sizeof w), sizeof w);
    if (hooked && b.change) {
        int ours = wr_ours(&w, &b), taken = w.pin >= 0 && w.pin != (int)b.owned - 1;
        if (!ours) { b.owned = (uint32_t)wr_pinned(&w, &b) + 1; b.change = 0; }
        else if (taken || w.hold || get(WR_OVER) >= 0 || (ours < 0 && w.t.share == 0)) { w.target = -1; memset(&w.t, 0, sizeof w.t); b.change = 0; }
    }
    if (hooked && b.req) {
        assert(b.req == 1 && b.ask.length != 0 && b.ask.share >= 0 && b.ask.share < 1 && b.ask.left / b.ask.length > 0);
        if (w.pin == b.expect && (w.target == -1 || b.change) && (uint32_t)b.type < TYPES) {
            w.target = b.type; w.t = b.ask; b.length = b.ask.length; b.change = (uint32_t)b.type + 1; b.sets++;
            if (b.length < 0) { w.pin = -1; b.owned = 0; }
        } else b.refused++;
        b.req = 0;
    }
    if (hooked && b.time) { now_c.hour = (int32_t)b.time - 1; now_c.minute = now_c.second = 0; b.time = 0; }
    memcpy(box, &b, sizeof b);
    now_c.second += 29; if (now_c.second > 59) { now_c.second -= 60; now_c.minute++; } if (now_c.minute > 59) { now_c.minute = 0; now_c.hour = (now_c.hour + 1) % 24; }
    put(g_base + WF_CLOCK, &now_c, sizeof now_c);
    if (get(WR_OVER) >= 0) w.cur = w.next = get(WR_OVER);
    else if (w.pin < 0) w.cur = w.next = sched;
    if (w.target >= 0 && w.t.length != 0) {
        w.t.left -= 1000;
        float r = w.t.left / w.t.length;
        w.t.share = r < 0 ? 1 : 1 - (r > 1 ? 1 : r);
        if (w.t.share == 1) { w.cur = w.next = w.pin = w.target; w.target = -1; memset(&w.t, 0, sizeof w.t); }
    }
    put(g_base + WR_CUR, &w, sizeof w);
}
/* The sky of a type: record 0 cloudless, 1 the rain's, 2 the storm's, 3 the hurricane's. Rain looks: 1 none, 2 light, 3 of Rain, 4 heavy. */
#define SKIES 0x6000u
static struct rf_type *type_at(int t) { return (struct rf_type *)region(0x1000 + (uint64_t)t * 0x38, 0x38); }
static uint64_t own_cloud(int t) { return SKIES + 0x170u * (t == 45 ? 3 : t == 43 ? 2 : t == 35 || t == 36 || t == 44 ? 1 : 0); }
static uint32_t own_rain(int t) { return t == 44 ? 2 : t == 36 ? 3 : t == 35 || t == 43 || t == 45 ? 4 : 1; }
static uint8_t records[4 * 0x170];
static int closed(int t) {                      /* 1 = by the copy, whole and with the hurricane's map; 0 = the type as the game made it */
    const struct rf_type *e = type_at(t);
    if (e->cloud == own_cloud(t)) { assert(e->modifier == own_rain(t)); return 0; }
    uint64_t at = e->cloud - (g_base + 0xE81B400u);
    assert(!(at % 0x180) && at < sizeof skies && e->modifier == (t == 44 ? 3 : own_rain(t)));
    const uint8_t *own = records + (own_cloud(t) - SKIES);
    assert(!memcmp(skies + at, own, 0x154) && !memcmp(skies + at + 0x154, records + 3 * 0x170 + 0x154, 8) && !memcmp(skies + at + 0x15C, own + 0x15C, 0x14));
    return 1;
}
static int skies_right(void) {                  /* after the payload's look: only what the row has in the sky or asked for is closed */
    struct wr_block w; memcpy(&w, region(g_base + WR_CUR, sizeof w), sizeof w);
    const struct wr_box *b = (const struct wr_box *)box;
    int n = 0;
    assert(!memcmp(region(SKIES, sizeof records), records, sizeof records));   /* the game's own records never change */
    for (int t = 0; t < TYPES; t++) {
        if (!closed(t)) continue;
        int ours = w.pin == t && (b->owned == (uint32_t)t + 1 || b->change == (uint32_t)t + 1), ask = b->req && b->type == t, change = b->change == (uint32_t)t + 1 && w.target == t;
        assert(ours || ask || change);
        n++;
    }
    return n;
}
static void run(int seconds) { while (seconds--) { world_tick(); skies_right(); game(); } }
static int sky(void) { return get(WR_CUR); }
static void fresh(void) {
    static const uint8_t pick[WR_N] = { 0, 21, 27, 32, 31, 24, 25, 40, 20, 36, 35, 44, 43, 45 };
    memset(weather, 0, sizeof weather); memset(box, 0, sizeof box); memset(vals, 0, sizeof vals); memset(heap, 0, sizeof heap); memset(skies, 0, sizeof skies);
    no_write = 0;
    hooked = hook_bad = write_bad = live_writes = writes = notes = logs = 0; sched = 19;
    now_c = (struct wf_clock){0,17,7,2019,16,0,0,0};
    put(g_base + WF_CLOCK, &now_c, sizeof now_c);
    i32(WX_TYPES, TYPES); i32(WX_TYPES + 4, 25); u64(g_base + WX_TYPES + 0x38, 0x1000);
    for (int v = 1; v < WR_N; v++) { uint32_t h = joaat_l(WR_KEY[v]); put(0x1000 + pick[v] * 0x38ull, &h, 4); }
    u64(g_base + WX_TYPES + 0x18, SKIES);
    for (unsigned i = 0; i < sizeof records; i++) records[i] = (uint8_t)(i * 7 + i / 0x170 * 31);
    memcpy(records + 3 * 0x170 + 0x154, SK_MAP, 8);
    put(SKIES, records, sizeof records);
    for (int t = 0; t < TYPES; t++) { type_at(t)->cloud = own_cloud(t); type_at(t)->modifier = own_rain(t); if (!type_at(t)->name) type_at(t)->name = 0x1000u + (uint32_t)t; }
    i32(PIN, -1); i32(WF_TARGET, -1); i32(WR_CUR + 0x58, -1); i32(WR_CUR + 0x5C, -1); i32(WR_OVER, -1);
    i32(WR_CUR, sched); i32(WR_CUR + 4, sched);
    i32(WF_SETS - 8, 181); i32(WF_SETS + 8, 4); u64(g_base + WF_SETS, 0x3000);
    static const uint32_t set[4] = { 0x3eac282a, 0x6a4fdbc9, 0x91f6d955, 0x6c51f409 };
    static const uint32_t cyc[4][2] = { {0xb0dcb669, 0xd74c17e3}, {0x011cfbc6, 0x6f9d6d8a}, {0xe402eeea, 0x968b63d3}, {0xb0f34e0c, 0x2f8a57a0} };
    for (unsigned i = 0; i < 4; i++) {
        struct wf_set s = { .name = set[i], .n = 2, .cycles = 0x3100 + 0x80 * i };
        put(0x3000 + i * sizeof s, &s, sizeof s);
        for (unsigned k = 0; k < 2; k++) { struct wf_cycle c = { .name = cyc[i][k], .n = 52, .days = 0x4000 }; put(s.cycles + k * sizeof c, &c, sizeof c); }
    }
    uint32_t n = 32; put(g_base + WF_FLAGS, &n, 4); u64(g_base + WF_FLAGS + 8, 0x5000);
    put(0x5000 + (wf_story[1].flag & 31) * 12, &wf_story[1].flag, 4);   /* story: Summer cycle 0 */
    i32(WF_ACTIVE, 2);
    world_reset();
}

#define BOX ((struct wr_box *)box)
#define LONG 22                                 /* seconds: a change and the poll that asks for it */
static void weather_rows(void) {
    fresh(); run(20);
    assert(!hooked && !live_writes && !writes);           /* rows at 0: nothing is written, no hook */
    i32(ROW_WX, OVERCAST); run(1); i32(ROW_WX, DRIZZLE); run(1); i32(ROW_WX, THUNDERSTORM); run(4);
    assert(sky() == 19 && get(WF_TARGET) == 43 && BOX->sets == 1 && notes == 1);   /* only the one it stopped at */
    assert(!strcmp(last_note, "Weather: changing to Thunderstorm"));
    run(LONG); assert(sky() == 43 && get(PIN) == 43 && BOX->owned == 44);
    run(5000); assert(BOX->sets == 1 && live_writes == 1 && notes == 1);          /* it stays, without asking again */

    i32(PIN, 24); i32(WR_CUR, 24); i32(WR_CUR + 4, 24);   /* a mission pins fog */
    run(600); assert(sky() == 24 && get(PIN) == 24 && notes == 2);
    i32(ROW_WX, RAIN); run(60); assert(sky() == 24 && notes == 3);   /* another pick waits too, said once more */
    i32(PIN, -1); run(2); assert(sky() == 19 && get(WF_TARGET) == -1);   /* the mission lets go: a moment for its next command */
    run(3 + LONG); assert(sky() == 36);

    i32(WF_TARGET, 27); run(20); i32(PIN, 27); i32(WR_CUR, 27); i32(WR_CUR + 4, 27); i32(WF_TARGET, -1);   /* faded in */
    run(60); assert(sky() == 27);
    i32(PIN, -1); run(6 + LONG); assert(sky() == 36);
    i32(WR_OVER, 22); run(60); assert(sky() == 22 && BOX->sets == 3);   /* scripted override */
    i32(WR_OVER, -1); run(6 + LONG); assert(sky() == 36 && BOX->sets == 4);    /* pin ours, sky not: again */

    i32(PIN, -1); i32(WF_DAYOFS, 5); sched = 31;          /* a script moves the day to one with overcast */
    run(30); assert(sky() == 31);
    sched = 26; run(6 + LONG); assert(sky() == 36);       /* until the schedule moves on */
    i32(PIN, -1); i32(WF_DAYOFS, 0); now_c.hour = 2; sched = 21;   /* a load: other clock, other offset, no lock */
    run(6 + LONG); assert(sky() == 36);

    i32(ROW_WX, 0); run(4); assert(hooked && get(WF_TARGET) == 36 && get(PIN) == -1);   /* on its way back */
    run(LONG); assert(get(PIN) == -1 && get(WF_TARGET) == -1 && sky() == 21 && !hooked && !BOX->owned && !BOX->change);   /* off: all gone */

    fresh(); i32(ROW_WX, THUNDERSTORM); run(8);                     /* the day moves in the middle of a change: ours goes soon */
    i32(WF_DAYOFS, 5); sched = 31; run(6); assert(sky() == 31 && get(WF_TARGET) == -1 && get(PIN) == -1);
    run(60); assert(sky() == 31 && notes == 2); sched = 26; run(6 + LONG); assert(sky() == 43);

    fresh(); i32(ROW_WX, THUNDERSTORM); run(5 + LONG); world_reset(); run(10);   /* payload restart: the pin is known as ours */
    assert(BOX->sets == 1 && sky() == 43);
    i32(PIN, 24); i32(WR_CUR, 24); i32(WR_CUR + 4, 24); i32(ROW_WX, 0); run(5);   /* off during a mission: its lock stays */
    assert(get(PIN) == 24 && !BOX->owned && !hooked);
    fresh(); i32(ROW_WX, THUNDERSTORM); run(5 + LONG); i32(WF_TARGET, 24); i32(ROW_WX, 0); run(30);   /* off while a script fades: its end first */
    assert(get(PIN) == 43 && get(WF_TARGET) == 24); i32(WF_TARGET, -1); run(4 + LONG); assert(get(PIN) == -1 && !hooked);

    fresh(); i32(WF_TARGET, 3); i32(ROW_WX, SUNNY); run(5); assert(!hooked && sky() == 19);   /* picked during a transition */
    i32(WF_TARGET, -1); run(6 + LONG); assert(sky() == 21);

    fresh(); hook_bad = 1; i32(ROW_WX, CLOUDS); run(5);        /* another mod's bytes at the site: refused, row back to 0 */
    assert(!get(ROW_WX) && sky() == 19 && !live_writes && notes == 1);
    fresh(); hook_bad = 1; logs = 0; run(100);            /* another mod's hook there and every row at 0: not our business */
    assert(!logs && !writes);
    fresh(); i32(ROW_WX, CLOUDS); run(5 + LONG); hook_bad = 1; hooked = 0; i32(ROW_WX, 0); run(3);   /* the hook lost: at once, nothing stays */
    assert(get(PIN) == -1 && !BOX->owned && !BOX->change);
    fresh(); i32(ROW_WX, CLOUDS); run(8); hook_bad = 1; hooked = 0; i32(ROW_WX, 0); run(3);          /* and in the middle of a change */
    assert(get(PIN) == -1 && get(WF_TARGET) == -1 && !BOX->change);
    fresh(); i32(ROW_WX, CLOUDS); run(5 + LONG); write_bad = 1; logs = 0; i32(ROW_WX, 0); run(100);   /* ours cannot go out: said once */
    assert(hooked && logs == 3);
    write_bad = 0; run(2); assert(!hooked);

    fresh(); put(0x1000 + 45 * 0x38, "none", 4);          /* a game without Hurricane: said once, the row goes back */
    i32(ROW_WX, THUNDERSTORM); run(5 + LONG); i32(ROW_WX, HURRICANE); run(5 + LONG);
    assert(!get(ROW_WX) && notes == 2 && strstr(last_note, "Hurricane: not available") && sky() == 19 && !hooked);

    fresh(); i32(ROW_WX, THUNDERSTORM); run(5 + LONG); assert(notes == 1); /* set again and again: announced once */
    for (int i = 0; i < 20; i++) { i32(WR_CUR, 19); run(4 + LONG); }
    assert(notes == 1 && BOX->sets > 10);

    fresh(); i32(ROW_WX, THUNDERSTORM); run(5 + LONG);              /* a request refused with the same type still owned: not done */
    i32(WR_CUR, 19); world_tick(); world_tick(); world_tick(); world_tick();
    assert(BOX->req == 1);
    i32(PIN, 24); game(); logs = 0; world_tick(); assert(BOX->refused == 1 && logs && notes == 2 && !strstr(last_note, "Weather: changing"));
}
/* A load: no lock and no change any more, the clock and the day of the save. The season switch that follows puts the day back to 0. */
static void load(int hour, int offset, int type) {
    i32(PIN, -1); i32(WF_TARGET, -1); memset(region(g_base + WF_TARGET + 4, 12), 0, 12);
    now_c.hour = hour; now_c.minute = 21; put(g_base + WF_CLOCK, &now_c, sizeof now_c); i32(WF_DAYOFS, offset); sched = type;
}
static void season(int type) { i32(WF_DAYOFS, 0); i32(WF_DAYOFS + 4, 0); sched = type; }
static void loads(void) {
    for (int v = 1; v < WR_N; v++) for (int wait = 0; wait < 12; wait++) for (int in = 0; in < 2; in++) {
        fresh(); i32(ROW_WX, v); run(in ? 60 : 10);       /* the row's weather is in, or on its way */
        int type = wr_type((uint32_t)v), told = notes;
        for (int k = 0; k < 3; k++) {                     /* one load after the other */
            uint32_t sets = BOX->sets;
            load(15, 4, 7); run(wait); season(6); run(6 + LONG);
            assert(sky() == type && get(PIN) == type && BOX->owned == (uint32_t)type + 1 && BOX->sets == sets + 1 && !g_wr_busy);
        }
        assert(notes == told);                            /* no word of a mission */
        i32(ROW_WX, STORY); run(5 + LONG);
        assert(sky() == 6 && get(PIN) == -1 && !get(WF_DAYOFS) && !BOX->owned && !hooked);
    }
    fresh(); i32(ROW_WX, SUNNY); run(60); load(15, 4, 7); run(5);     /* Story in the middle of it */
    i32(ROW_WX, STORY); run(1); season(6); run(6 + LONG); assert(sky() == 6 && get(PIN) == -1 && !hooked);
    fresh(); i32(ROW_WX, SUNNY); run(8); world_reset(); run(1); load(15, 4, 7); run(4); world_reset(); season(6); run(6 + LONG);   /* a new payload, twice */
    assert(sky() == 21 && BOX->owned == 22 && !g_wr_busy);

    fresh(); i32(ROW_WX, SUNNY); run(60); load(15, 0, 7); run(3 + LONG);   /* a script's wish: its weather, until it takes it back */
    i32(PIN, -1); i32(WF_DAYOFS, 3); sched = 31; run(60); assert(sky() == 31 && g_wr_busy && get(WF_DAYOFS) == 3);
    season(6); run(6 + LONG); assert(sky() == 21 && !g_wr_busy);
    i32(PIN, -1); put(g_base + WF_DAYOFS + 4, &(float){ -0.25f }, 4); sched = 31; run(60); assert(sky() == 31 && g_wr_busy);   /* moved by hours only */
    season(6); run(6 + LONG); assert(sky() == 21);

    i32(ROW_WX, SUNNY); load(15, 0, 7); run(1);           /* after a load a mission locks the row's own type: its lock, not ours */
    i32(PIN, 21); i32(WR_CUR, 21); i32(WR_CUR + 4, 21); run(30);
    assert(g_wr_busy && wr_owned() == -1 && !BOX->owned);
    i32(ROW_WX, STORY); run(30); assert(get(PIN) == 21 && sky() == 21 && !hooked);

    fresh(); i32(ROW_WX, SUNNY); run(60); i32(WF_TARGET, 24); i32(ROW_WX, STORY); run(9);   /* Story while a mission fades to its own, which it then locks */
    i32(WF_TARGET, -1); i32(PIN, 24); i32(WR_CUR, 24); i32(WR_CUR + 4, 24); run(30); assert(get(PIN) == 24 && sky() == 24 && !hooked);
    fresh(); i32(ROW_WX, RAIN); run(60); i32(ROW_WX, OVERCAST); run(8); assert(BOX->change == 32 && BOX->owned == 37);
    i32(PIN, 24); world_tick(); game(); assert(get(PIN) == 24 && get(WF_TARGET) == -1);     /* a mission's lock in the middle of a change: seen before the game's next picture */

    fresh(); i32(ROW_WX, SUNNY); run(60);                 /* a night's sleep, a new day, midnight in the middle of a change */
    now_c.hour = 7; now_c.day++; sched = 6; run(100); assert(sky() == 21 && BOX->sets == 1 && !g_wr_busy);
    now_c.hour = 23; now_c.minute = 59; i32(ROW_WX, FOG); run(1); now_c.day++; run(5 + LONG); assert(sky() == 24 && BOX->sets == 2);
}
static void names(void) {                       /* the same order as the names on the row, see test_weather_names.c */
    char all[300] = "";
    for (int i = 1; i < WR_N; i++) strcat(strcat(all, WR_NAME[i]), "|");
    assert(!strcmp(all, "Sunny|Clouds|Summer haze|Overcast|Fog|Thick fog|Drizzle|Light rain|Rain|Heavy rain|Rain and thunder|Thunderstorm|Hurricane|") && !strcmp(WR_NAME[HURRICANE], "Hurricane"));
    for (int i = 1; i < WR_N; i++) for (int k = 1; k < i; k++) assert(strcmp(WR_KEY[i], WR_KEY[k]));   /* none twice */
}
/* The storms' closed sky (storm_sky.h). Every second of every test above is looked at too, see skies_right. */
static void storms(void) {
    assert(SK_MAP[0] == joaat_l("cloudmap_4_hurricaneclouds_a") && SK_MAP[1] == joaat_l("cloudmap_4_hurricaneclouds_b"));
    assert(SK_HURRICANE == joaat_l("am_hurricane") && SK_RAINS == joaat_l("am_rain"));
    static const int storm[][2] = { {RAIN, 36}, {HEAVY_RAIN, 35}, {RAIN_AND_THUNDER, 44}, {THUNDERSTORM, 43} };
    for (unsigned i = 0; i < 4; i++) {
        int t = storm[i][1];
        fresh(); i32(ROW_WX, storm[i][0]); world_tick();
        assert(closed(t) && BOX->req && skies_right() == 1); game();   /* there before anything of it is in the sky */
        run(500); assert(sky() == t && closed(t) && skies_right() == 1);
        i32(ROW_WX, STORY); run(3 + LONG - 3); assert(get(WF_TARGET) == t && closed(t));   /* until the last of it is gone */
        run(5); assert(sky() == 19 && !closed(t) && !skies_right() && !hooked);
        int w = writes; run(50); assert(writes == w);
    }
    for (int v = 1; v < WR_N; v++) {                      /* the other kinds keep the game's sky */
        int is = 0; for (unsigned i = 0; i < 4; i++) is |= storm[i][0] == v;
        fresh(); i32(ROW_WX, v); run(60); assert(skies_right() == is);
    }
    fresh(); i32(ROW_WX, RAIN); run(60); i32(ROW_WX, THUNDERSTORM); run(12);     /* from storm to storm: both, then the new one */
    assert(sky() == 36 && get(WF_TARGET) == 43 && closed(36) && closed(43)); run(LONG); assert(!closed(36) && closed(43));
    i32(ROW_WX, RAIN_AND_THUNDER); run(8); i32(ROW_WX, RAIN); run(3); i32(ROW_WX, HEAVY_RAIN); run(2 * LONG);
    assert(sky() == 35 && closed(35) && skies_right() == 1);
    i32(ROW_WX, SUNNY); run(10); assert(closed(35)); run(LONG); assert(!skies_right());

    fresh(); i32(ROW_WX, RAIN); run(60); i32(PIN, 24); i32(WR_CUR, 24); i32(WR_CUR + 4, 24);   /* a mission: its weather has the game's sky */
    run(1); assert(!skies_right()); run(60); i32(PIN, -1); run(6 + LONG); assert(sky() == 36 && closed(36));
    i32(WF_TARGET, 36); run(1); assert(!skies_right()); i32(WF_TARGET, -1); run(2 + LONG);      /* it fades to the same type */
    i32(WR_OVER, 36); run(1); assert(!skies_right()); i32(WR_OVER, -1); run(6 + LONG); assert(closed(36));
    i32(WR_CUR + 0x58, 21); i32(WR_CUR + 0x5C, 36); run(1); assert(!skies_right()); i32(WR_CUR + 0x58, -1); i32(WR_CUR + 0x5C, -1);

    fresh(); i32(ROW_WX, RAIN_AND_THUNDER); run(60);      /* a load: the game makes its types anew */
    type_at(44)->cloud = own_cloud(44); type_at(44)->modifier = own_rain(44); run(1); assert(closed(44) && skies_right() == 1);
    world_reset(); run(5); assert(closed(44)); i32(ROW_WX, STORY); world_reset(); run(5 + LONG); assert(!skies_right());   /* a new payload puts it back too */
    fresh(); i32(ROW_WX, RAIN_AND_THUNDER); run(60);      /* and what Rain Fix sees is the game's own */
    static struct rf_type all[TYPES]; memcpy(all, type_at(0), sizeof all); sk_own(all, TYPES);
    for (int t = 0; t < TYPES; t++) assert(all[t].cloud == own_cloud(t) && all[t].modifier == own_rain(t));

    fresh(); records[3 * 0x170 + 0x155] ^= 1; put(SKIES, records, sizeof records);   /* other maps: not the records we know */
    i32(ROW_WX, RAIN); logs = 0; run(60); assert(sky() == 36 && !skies_right() && g_wr_nosky && logs < 6);
    fresh(); i32(ROW_WX, RAIN); run(60);                  /* new types with another sky each: nothing old is written over it, and Rain Fix sees it */
    static struct rf_type load[TYPES]; type_at(36)->cloud = SKIES; memcpy(load, type_at(0), sizeof load); sk_own(load, TYPES); assert(load[36].cloud == SKIES);
    i32(PIN, -1); i32(ROW_WX, STORY); world_reset(); for (int i = 0; i < 30; i++) { world_tick(); game(); } assert(type_at(36)->cloud == SKIES && !((struct sk_slot *)skies)->type);
    fresh(); { uint32_t other = 7; memcpy(type_at(36), &other, 4); } i32(ROW_WX, HEAVY_RAIN); run(60); assert(sky() == 35 && !skies_right() && g_wr_nosky);   /* no am_rain */
    for (int i = 0; i < 3; i++) {                         /* a sky that is none of the game's records: below, behind, between them */
        fresh(); uint64_t odd = i == 0 ? SKIES - 0x170 : i == 1 ? SKIES + 25 * 0x170 : SKIES + 8; type_at(36)->cloud = odd; i32(ROW_WX, RAIN);
        for (int k = 0; k < 9; k++) { world_tick(); game(); }
        assert(type_at(36)->cloud == odd && g_wr_nosky);
    }
    fresh(); type_at(36)->cloud = 0x4000; i32(ROW_WX, RAIN); for (int i = 0; i < 9; i++) { world_tick(); game(); }
    assert(type_at(36)->cloud == 0x4000 && g_wr_nosky && get(WF_TARGET) == 36);
    for (int k = 0; k < 3; k++) {                         /* a write that fails: tried again, never half */
        fresh(); no_write = k == 0 ? g_base + 0xE81B400u : k == 1 ? 0x1000 + 36 * 0x38 + 0x28 : g_base + 0xE81B400u + 0x178;
        i32(ROW_WX, RAIN); run(40); assert(sky() == 36 && closed(36) == (k == 2));
        if (k < 2) { no_write = 0; run(1); assert(closed(36)); continue; }
        i32(ROW_WX, STORY); run(5 + LONG); assert(!closed(36)); no_write = 0; run(1); i32(ROW_WX, HEAVY_RAIN); run(60); assert(skies_right() == 1);
    }
}
static void clock_rows(void) {
    fresh(); i32(ROW_TD, 7); run(1); i32(ROW_TD, 3); run(3);
    assert(now_c.hour == 3 && now_c.minute < 5 && !hooked);
    run(300); assert(now_c.hour > 4);                     /* set once, then it runs on */
    now_c.hour = 12; world_reset(); run(5); assert(now_c.hour == 12);   /* payload restart: not again */
    i32(ROW_TD, 0); run(5); assert(now_c.hour == 12);
    i32(ROW_TD, 24); run(3); assert(get(ROW_TD) == 23 && now_c.hour == 23);   /* past the end of the slider */
}
int main(void) {
    names();
    weather_rows();
    loads();
    storms();
    clock_rows();
    puts("World row checks passed");
    return 0;
}
