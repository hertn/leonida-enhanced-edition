/* LEONIDA > Weather: Weather and Time of Day. The rows are our own u32 values in the game's memory (0 = the
   game's choice), so they start at 0 in every game and a payload restart finds them again. The game's weather thread
   carries out weather and clock requests (asm/weather_req.asm); its hook is in the game only while they are needed.
   The sky changes over WR_MS, both to a pick and back to the game's weather: the game's own timed change, see the assembly.
   A mission's weather wins: while a script pins, blends, holds or shifts the weather, nothing is written, a change of ours
   ends, and the player's pick comes back WR_BACK polls after the script let go. A lock a script left behind ends by the Weather fix
   rules (weather.h), which also run while the Weather row is set.
   Included by vipatch.c after weather_runtime.h; the decisions are tested in tests/test_world_rows.c. */
#ifndef LEONIDA_WORLD_ROWS_H
#define LEONIDA_WORLD_ROWS_H
#include "data_world.h"

#include "weather_runtime.h"
#include "weather_names.h"

#define WR_BACK 3                 /* polls (seconds) without a script's weather before the pick comes back */
#define WR_MS    20003.0f         /* a change takes this long; an odd length, so that a script's change does not look like ours */
#define WR_SOON  3001.0f          /* what is left of a change when another pick waits for its end */
#define WR_BOX   0xE818600u       /* struct wr_box: asm/weather_req.asm S */
struct wr_ask { float length, left, share; };
struct wr_box { uint32_t req; int32_t type, expect; uint32_t owned, time, sets, refused, change; float length; struct wr_ask ask; };
struct wr_block {
    int32_t cur, next; uint8_t a[24];
    int32_t target; struct wr_ask t; uint8_t b[8];
    int32_t hold, pin; uint8_t frozen, c[23];
    int32_t from, to;
};
_Static_assert(offsetof(struct wr_block, target) == 0x20 && sizeof(struct wr_box) == 0x30 && offsetof(struct wr_block, hold) == 0x38 &&
               offsetof(struct wr_block, pin) == 0x3C && offsetof(struct wr_block, frozen) == 0x40 &&
               offsetof(struct wr_block, from) == 0x58, "weather state");

struct wr_view { struct wr_block w; int32_t over, owned, offset; float fraction; int64_t clock; int ours; };
struct wr_state {
    int want, clear, have;        /* the type last asked for; quiet polls; offset / fraction / clock hold a sample */
    int32_t offset, forced; float fraction; int64_t clock;
};
enum wr_action { WR_WAIT, WR_BUSY, WR_SET, WR_RELEASE, WR_TURN, WR_YIELD, WR_HURRY };
static void wr_init(struct wr_state *s) { memset(s, 0, sizeof *s); s->want = s->forced = -1; }

/* A script can also ask for a weather by moving the day offset to a day that has it (0x14F29F0 in 01.002.001): the
   pin goes and no lock is left. That weather is the script's until the schedule moves on. A load or a time skip
   changes the offset too, but with the clock. An offset of 0 is never a wish: a script took its own back, or the game
   put the story's season in, as it does a moment after a load. */
static int wr_forced(struct wr_state *s, const struct wr_view *v) {
    int64_t dt = v->clock - s->clock;
    int moved = s->have && (v->offset != s->offset || v->fraction != s->fraction);
    if (!s->have || dt < 0 || dt > WF_JUMP * 60 || (v->w.pin >= 0 && v->w.pin == v->owned)) s->forced = -1;
    else if (moved && v->w.pin < 0) s->forced = v->offset || v->fraction != 0 ? -2 : -1;   /* -2: the type it brings shows from the next poll on */
    else if (s->forced == -2) s->forced = v->w.cur;
    else if (s->forced != v->w.cur) s->forced = -1;
    s->have = 1; s->offset = v->offset; s->fraction = v->fraction; s->clock = v->clock;
    return s->forced != -1;
}
/* Our change that runs now: 1 to its target, -1 back from it, 0 = none (a script's is none of ours). */
static int wr_ours(const struct wr_block *w, const struct wr_box *b) {
    if (!b->change || w->target != (int)b->change - 1 || memcmp(&w->t.length, &b->length, sizeof b->length)) return 0;
    return b->length < 0 ? -1 : 1;
}
/* The type the row has pinned, -1 none. The game pins the target at the end of a change, our code notes it a frame later. */
static int wr_pinned(const struct wr_block *w, const struct wr_box *b) {
    int target = (int)b->change - 1;
    return b->change && b->length > 0 && w->target < 0 && w->pin == target ? target : (int)b->owned - 1;
}
static float wr_left(const struct wr_view *v) { return v->ours < 0 ? v->w.t.share * -v->w.t.length : v->w.t.left; }
/* What goes into the game for an action: the numbers of the change, so that the sky goes on from the share it has. */
static int wr_plan(enum wr_action a, const struct wr_view *v, int type, struct wr_ask *k) {
    float share = a == WR_SET ? 0 : a == WR_RELEASE ? 1 : v->w.t.share, ms = WR_MS;
    int back = a == WR_RELEASE || a == WR_YIELD || (a == WR_TURN ? v->ours > 0 : v->ours < 0);
    if (a == WR_TURN) ms *= back ? share : 1 - share;
    if (a == WR_HURRY || a == WR_YIELD) ms = WR_SOON;
    if (share > 0.9999f) share = 0.9999f;                  /* never 1, that is the end of a change; back: never 0, it divides */
    if (back && share < 0.0001f) share = 0.0001f;
    k->share = share;
    k->length = back ? -ms / share : ms / (1 - share);
    k->left = k->length * (1 - share);
    return a == WR_SET ? type : a == WR_RELEASE ? v->owned : v->w.target;
}
/* type: the row's weather type, -1 = the game's weather. WR_BUSY = a script has the weather. */
static enum wr_action wr_decide(struct wr_state *s, const struct wr_view *v, int type) {
    const struct wr_block *w = &v->w;
    int forced = wr_forced(s, v);
    enum wr_action end = wr_left(v) > WR_SOON ? WR_HURRY : WR_WAIT;   /* the next pick waits for the end of this change */
    if (type < 0) {
        s->want = -1; s->clear = 0;
        if (v->ours) return v->ours < 0 ? WR_WAIT : w->pin < 0 ? WR_TURN : end;   /* over another pick of ours: first to its end */
        return v->owned >= 0 && w->target < 0 ? WR_RELEASE : WR_WAIT;
    }
    if (forced && v->ours > 0) return WR_YIELD;            /* a script moved the day under our change: its weather comes out soon */
    if (forced || (w->target >= 0 && !v->ours) || w->hold || w->frozen || (w->from >= 0 && w->to >= 0) || v->over >= 0 ||
        (w->pin >= 0 && w->pin != v->owned)) { s->want = type; s->clear = 0; return WR_BUSY; }
    if (v->ours) {
        s->want = type; s->clear = WR_BACK;                /* its end is no script's: the next one at once */
        return w->target != type ? end : v->ours > 0 ? WR_WAIT : WR_TURN;
    }
    /* The pin alone is not enough: a blend or an override that ended can leave another type in the sky. */
    if (w->pin == type && w->cur == type && w->next == type) { s->want = type; s->clear = 0; return WR_WAIT; }
    if (s->want == type && ++s->clear < WR_BACK) return WR_WAIT;
    s->want = type; s->clear = 0;
    return WR_SET;
}

/* A new row value counts once it stands still for a poll, so scrolling to 8 does not run through seven weathers. A
   value already there at the first look is from before a payload restart: it is in use. */
struct row_pick { uint32_t seen, used; int have; };
static int row_changed(struct row_pick *p, uint32_t v) {
    if (!p->have) p->used = v;
    int still = p->have && p->seen == v && p->used != v;
    p->seen = v; p->have = 1;
    if (still) p->used = v;
    return still;
}

/* ------------------------------------------------------------ in the game */
/* The row's options, in the order of its names in port/tabrows.py, and the game's weather type for each. All types that rain have a sky it
   falls from in the game's own data, so none hangs on Rain Fix. The game's "thunder storm" rains at 0.6 of the most there is, a few minutes
   after it began: it is Rain and thunder, with the rain of Rain. Its "tropical storm" has the rain of Heavy rain and Hurricane and the most
   lightning of all with rain: Thunderstorm.
   WR_SKY: the kinds whose own clouds leave holes, minutes of sun each, get a closed sky (storm_sky.h). */
#define WR_N WN_N
static const char *const WR_KEY[WR_N] = { NULL, "am_sunny", "am_clouds", "am_haze_su", "am_overcast", "am_fog",
    "am_veryfoggy", "am_drizzle", "am_shower_thick_sp", "am_rain", "am_heavyrain", "am_thunder_storm",
    "am_tropical_storm", "am_hurricane" };
static const char *const WR_NAME[WR_N] = { "the game's weather", "Sunny", "Clouds", "Summer haze", "Overcast", "Fog",
    "Thick fog", "Drizzle", "Light rain", "Rain", "Heavy rain", "Rain and thunder", "Thunderstorm", "Hurricane" };
static const uint8_t WR_SKY[WR_N] = { [9] = SK_SKY, [10] = SK_SKY, [11] = SK_SKY | SK_RAIN, [12] = SK_SKY };
static struct wr_state g_wr;
static struct row_pick g_wr_row, g_td_row;
static int g_wr_busy, g_wr_told;  /* a script has the weather, and the player was told since the last pick */
static int g_wr_asked, g_wr_refused;   /* the row value of a request on its way (0 none); refused last time (logged once) */
static int g_wr_shown;            /* the pick was announced: once, and again after a script's weather */
static uint32_t g_wr_sets;        /* wr_box.sets when the request went out */
static int g_wr_stuck;            /* the hook could not be taken out (logged once) */
static int g_wr_nosky;            /* no closed sky in this game (logged once) */
static void world_reset(void) {
    wr_init(&g_wr);
    memset(&g_wr_row, 0, sizeof g_wr_row); memset(&g_td_row, 0, sizeof g_td_row);
    g_wn_at = g_wn_told = g_wn_in = 0;
    g_wr_busy = g_wr_told = g_wr_asked = g_wr_refused = g_wr_shown = g_wr_stuck = g_wr_nosky = 0;
}
static int wr_box_read(struct wr_box *b) { return !g_own || cf_prd(NULL, g_base + WR_BOX, b, sizeof *b); }
/* The type the Weather row has pinned in this game, -1 = none. */
static int wr_owned(void) {
    struct wr_box b;
    struct wr_block w;
    return wr_box_read(&b) || cf_prd(NULL, g_base + WR_CUR, &w, sizeof w) ? -1 : wr_pinned(&w, &b);
}
static int wr_active(void) { return g_wr_row.used != 0; }

/* The hook goes in with the first request and out when no row needs it. 0 = in the wanted state. */
static int wr_hook(int on) {
    int st = live_state(gWR, N_LINES(gWR));
    if (st == on) return 0;
    return st < 0 || live_write(gWR, N_LINES(gWR), on) ? -1 : 0;
}
static int wr_type(uint32_t row) {                /* the row value's weather type by name, -1 = no table yet, -2 = not in it */
    static uint8_t t[512 * 0x38];
    uint32_t n, h = joaat_l(WR_KEY[row]), name;
    uint64_t p;
    if (cf_prd(NULL, g_base + WX_TYPES, &n, 4) || !n || n > 512 || cf_prd(NULL, g_base + WX_TYPES + 0x38, &p, 8) || !p ||
        cf_prd(NULL, p, t, n * 0x38ull)) return -1;
    for (uint32_t i = 0; i < n; i++) { memcpy(&name, t + i * 0x38, 4); if (name == h) return (int)i; }
    return -2;
}
/* Row value, clamped to its maximum; -1 = the row is not in the game (no tab). */
static int row_get(uint32_t title, const char *key, uint32_t val, uint32_t max) {
    uint32_t v;
    if (!row_here(title, joaat_l(key)) || cf_prd(NULL, g_base + val, &v, 4)) return -1;
    if (v > max) { v = max; cf_pwr(NULL, g_base + val, &v, 4); }
    return (int)v;
}
static void row_off(uint32_t val, const char *name, const char *why) {
    uint32_t z = 0;
    cf_pwr(NULL, g_base + val, &z, 4);
    lg("%s row: not available: %s", name, why);
    notify("%s: not available, %s", name, why);
}
#define WR_TAKEN "another mod changed the game's weather code"
/* A request: its fields first, the word the game waits for last. */
static int wr_ask(int type, int expect, const struct wr_ask *k) {
    int32_t f[2] = { type, expect };
    uint32_t req = 1;
    return cf_pwr(NULL, g_base + WR_BOX + offsetof(struct wr_box, ask), k, sizeof *k) ||
           cf_pwr(NULL, g_base + WR_BOX + 4, f, sizeof f) || cf_pwr(NULL, g_base + WR_BOX, &req, 4);
}
/* Our marks go; a pin of ours and a change of ours too when nothing in the game can take them back slowly. */
static void wr_forget(const struct wr_view *v, int all) {
    struct { int32_t type; struct wr_ask t; } none = { .type = -1 };
    uint32_t z = 0;
    if (all && v->ours) cf_pwr(NULL, g_base + WF_TARGET, &none, sizeof none);
    if (all && v->owned >= 0 && v->w.pin == v->owned) cf_pwr(NULL, g_base + WF_PINNED, &none.type, 4);
    cf_pwr(NULL, g_base + WR_BOX + offsetof(struct wr_box, change), &z, 4);
    cf_pwr(NULL, g_base + WR_BOX + offsetof(struct wr_box, owned), &z, 4);
}
static int wr_view_read(struct wr_view *v, const struct wr_box *b) {
    struct wf_clock c;
    if (cf_prd(NULL, g_base + WR_CUR, &v->w, sizeof v->w) || cf_prd(NULL, g_base + WR_OVER, &v->over, 4) ||
        cf_prd(NULL, g_base + WF_DAYOFS, &v->offset, 4) || cf_prd(NULL, g_base + WF_DAYOFS + 4, &v->fraction, 4) ||
        cf_prd(NULL, g_base + WF_CLOCK, &c, sizeof c) || c.year < 1970 || c.year > 2038 || c.month < 0 || c.month > 11) return -1;
    v->owned = wr_pinned(&v->w, b);
    v->ours = wr_ours(&v->w, b);
    v->clock = wf_seconds(&c);
    return 0;
}
/* The type is in the sky because of the row: its pin, or a change of ours to it or back from it. What a script brings is the script's. */
static int wr_shown(const struct wr_view *v, int type) {
    const struct wr_block *w = &v->w;
    if (v->over == type || w->from == type || w->to == type || (w->target == type && !v->ours)) return 0;
    return w->target == type || (v->owned == type && w->pin == type);
}
/* A closed sky for the storms the row has in the sky or is about to bring (set), their own one for every other. v = NULL: the row is at Story and
   nothing of it is left. */
static void wr_sky(const struct wr_view *v, int type, uint32_t used, int set) {
    if (!g_own) return;
    for (int k = 0; k < SK_N; k++) {
        struct sk_slot s;
        if (sk_slot(k, &s) == 1 && !(v && (wr_shown(v, (int)s.type - 1) || (set && (int)s.type - 1 == type))) && !sk_off(k))
            lg("Weather row: type %u has its own sky again", s.type - 1);
    }
    if (!v || !WR_SKY[used] || !(set || wr_shown(v, type)) || sk_has(type)) return;
    int r = sk_on(type, WR_SKY[used]);
    if (r > 0) lg("Weather row: %s: closed sky for type %d", WR_NAME[used], type);
    if (r < 0 && !g_wr_nosky) { g_wr_nosky = 1; lg("Weather row: no closed sky, this game's cloud records are not the ones we know"); }
}
static void weather_row(const struct wr_box *b) {
    int row = row_get(OWNTOG_TITLE_46, "vip_weather", OWNTOG_VAL_46, WR_N - 1);
    if (row < 0) return;
    weather_names();
    if (row_changed(&g_wr_row, (uint32_t)row)) {
        lg("Weather row: %s", WR_NAME[row]);
        if (!row) switched("Weather: %s", WR_NAME[0]);
        g_wr_told = g_wr_shown = 0;
    }
    if (b->req) return;                            /* the last request waits for the game's next weather update */
    uint32_t used = g_wr_row.used;
    if (!used && !b->owned && !b->change && !g_wr_asked) { wr_init(&g_wr); g_wr_busy = 0; wr_sky(NULL, -1, 0, 0); return; }
    struct wr_view v;
    if (g_wr_asked) {
        int done = b->sets != g_wr_sets;
        if (done && (uint32_t)g_wr_asked == used && !g_wr_shown) { g_wr_shown = 1; switched("Weather: changing to %s", WR_NAME[used]); }
        else if (!done && !g_wr_refused) lg("Weather row: the game changed its weather at that moment: asked again later");
        g_wr_refused = !done;
        g_wr_asked = 0;
    }
    if (wr_view_read(&v, b)) return;               /* not loaded yet */
    if (v.owned >= 0 && !v.ours && v.w.pin != v.owned) { wr_forget(&v, 0); v.owned = -1; }   /* a load or a script took our pin: the next one is not ours */
    int type = used ? wr_type(used) : -1;
    if (used && type == -1) return;                /* the weather table is being loaded */
    if (used && type < 0) { row_off(OWNTOG_VAL_46, WR_NAME[used], "this game does not have that weather"); g_wr_row.used = 0; return; }
    enum wr_action a = wr_decide(&g_wr, &v, type);
    wr_sky(&v, type, used, a == WR_SET);
    if ((a == WR_BUSY) != g_wr_busy) {
        g_wr_busy = a == WR_BUSY;
        lg(g_wr_busy ? "Weather row: the game sets the weather itself (pin %d target %d hold %d override %d day offset %d): %s waits"
                     : "Weather row: the game let go (pin %d target %d hold %d override %d day offset %d): %s again",
           v.w.pin, v.w.target, v.w.hold, v.over, v.offset, WR_NAME[used]);
    }
    if (g_wr_busy) g_wr_shown = 0;
    if (g_wr_busy && !g_wr_told) {
        g_wr_told = 1;
        notify("Weather: the game sets its own now (a mission?). %s follows after it.", WR_NAME[used]);
    }
    if (a == WR_WAIT || a == WR_BUSY) return;
    if (wr_hook(1)) {
        wr_forget(&v, 1);
        if (used) { row_off(OWNTOG_VAL_46, "Weather", WR_TAKEN); g_wr_row.used = 0; }
        return;
    }
    struct wr_ask k;
    int to = wr_plan(a, &v, type, &k);
    if (wr_ask(to, v.w.pin, &k)) { lg("Weather row: request not written"); return; }
    if (used && k.length > 0 && to == type) { g_wr_asked = (int)used; g_wr_sets = b->sets; }
    lg("Weather row: %s: %s type %d, %.1f s, from %.0f %% (now %d / %d, pin %d)", WR_NAME[used], k.length > 0 ? "to" : "back from", to,
       (double)(k.length > 0 ? k.left : k.left - k.length) / 1000, (double)k.share * 100, v.w.cur, v.w.next, v.w.pin);
}
static void time_row(void) {
    int row = row_get(OWNTOG_TITLE_47, "vip_time_of_day", OWNTOG_VAL_47, 23);
    if (row < 0) return;
    if (!row_changed(&g_td_row, (uint32_t)row) || !row) return;
    uint32_t ask = (uint32_t)row + 1;
    if (wr_hook(1)) { row_off(OWNTOG_VAL_47, "Time of Day", WR_TAKEN); g_td_row.used = 0; return; }
    if (cf_pwr(NULL, g_base + WR_BOX + offsetof(struct wr_box, time), &ask, 4)) { lg("Time of Day row: request not written"); return; }
    lg("Time of Day row: %02d:00", row);
    switched("Time of day: %02d:00", row);
}
#ifdef WR_LOOK_FIRST
/* A version whose memory we could not look at ourselves: no request while its weather state does not look like one. */
static int g_wr_odd;
static int wr_plausible(void) {
    struct wr_view v;
    struct wr_box none = {0};
    int32_t n[2] = {0};
    if (cf_prd(NULL, g_base + WX_TYPES, n, sizeof n) || n[0] <= 0 || wr_view_read(&v, &none)) return 0;   /* not loaded yet */
    const int32_t any[] = { v.w.target, v.w.pin, v.over, v.w.from, v.w.to };   /* a type or -1 */
    int ok = n[0] <= 512 && n[1] > 0 && n[1] <= 64 && v.w.cur >= 0 && v.w.cur < n[0] && v.w.next >= 0 && v.w.next < n[0] &&
             v.w.hold >= 0 && v.w.frozen <= 1 && v.offset >= -366 && v.offset <= 366 && v.fraction >= -1 && v.fraction <= 1 &&
             wr_type(1) >= 0;
    for (unsigned i = 0; i < sizeof any / sizeof *any; i++) ok &= any[i] >= -1 && any[i] < n[0];
    if (!ok && !g_wr_odd)
        lg("World rows: not used, the weather state looks wrong: %d types, %d clouds, now %d next %d target %d hold %d pin %d "
           "frozen %u blend %d to %d override %d day offset %d", n[0], n[1], v.w.cur, v.w.next, v.w.target, v.w.hold, v.w.pin,
           v.w.frozen, v.w.from, v.w.to, v.over, v.offset);
    g_wr_odd = !ok;
    return ok;
}
#endif
static void world_tick(void) {                     /* once a second, with the other rows */
    struct wr_box b;
    if (wr_box_read(&b)) return;
#ifdef WR_LOOK_FIRST
    if (!wr_plausible()) return;
#endif
    weather_row(&b);
    time_row();
    /* Only our own hook: another mod's at that place is not ours to touch. */
    if (wr_active() || wr_box_read(&b) || b.req || b.owned || b.change || b.time || live_state(gWR, N_LINES(gWR)) != 1 || !wr_hook(0) || g_wr_stuck) return;
    g_wr_stuck = 1;
    lg("World rows: the weather hook could not be taken out (tried again every second)");
}
#endif
