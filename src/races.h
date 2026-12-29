/* No Rubber Banding and Race Difficulty: how fast the opponents of a race are. Data only. Included by vipatch.c.
   The game keeps a table of the cars that drive a route. Each has a block of 96 bytes there that says how it is helped or held back, by how far
   it is ahead of the player, and the game reads it in every frame: extra grip, power and brakes, and a change of the car's top speed in percent.
   The scripts have one part for races. It writes the block of an opponent anew when he is behind or ahead for long or near the end, a few times in
   a race. Here such a block is changed and nothing else: the car's number, the rest of the table and the scripts stay the game's.
   - No Rubber Banding: a block that says the same at any distance, 0 for everything. Nobody is helped, nobody waits.
   - Race Difficulty: speed, grip, power and brakes on top, of that or of what the game's block says.
   Our block is always made from the game's, never from one of ours, and has a mark in three bytes the game leaves 0 and does not read.
   Two things must be true before anything is written: the block has the shape only the scripts' race part gives it, and one of the programs
   below runs that has races we know. A chase or somebody to follow has another shape. In doubt nothing is written. */
#ifndef LEONIDA_RACES_H
#define LEONIDA_RACES_H

#define RACE_CARS 64
#define RACE_THREADS_MOST 1024
#define RACE_NOBODY 0x1FFFFu        /* the car of a free entry */
#define RACE_MS 100                 /* between two looks in a race; the game's own block stands no longer than that */
#define RACE_IDLE_MS 1000
#define RACE_GONE_MS 3000           /* no opponent for so long: the race is over */
#define RACE_SLOWEST (-75)          /* percent: the most the scripts hold a leader back, their comparison of the cars in it */
#define RACE_KEY_BAND "No rubber banding"
#define RACE_KEY_EASY "Race difficulty easy"
#define RACE_KEY_HARD "Race difficulty hard"
#define RACE_KEY_VERY "Race difficulty very hard"
enum { RACE_EASY = 1, RACE_DEFAULT, RACE_HARD, RACE_VERY_HARD };

struct race_block {
    uint8_t grip_on, zero1[3]; float grip_near, grip_far, power, grip;                     /* all of the grip below near, none from far on, metres ahead of the player */
    uint8_t lead_on, zero2[3]; float lead[4];
    uint8_t band_on, mark[3]; float middle, behind_m, behind, ahead_m, ahead;              /* top speed in percent: 0 at the middle, all of it so many metres behind and ahead */
    uint8_t drive, zero3[3]; float brakes, draft;
    uint8_t spin_on, zero4[3]; float spin[4];
};
struct race_car { uint32_t car, pad; uint64_t route; uint32_t kind; struct race_block b; uint32_t rest[5]; };
_Static_assert(sizeof(struct race_block) == 0x60 && sizeof(struct race_car) == 0x88, "the game's table of cars on a route");
static const uint8_t RACE_MARK[3] = { 'L', 'E', 'E' };

static const struct race_step { const char *name; float speed, grip, power, brakes; } RACE_STEPS[] = {   /* speed in percent of the car's own; the others as the game counts them */
    { "", 0, 0, 0, 0 }, { "Easy", -12, 0, 0, 0 }, { "Default", 0, 0, 0, 0 }, { "Hard", 4, 0.1f, 0.1f, 0.1f }, { "Very Hard", 8, 0.2f, 0.2f, 0.3f },
};
/* The programs that use the scripts' race part, all there are in both versions (joaat of their names). In those with a race the script goes on when
   the player is through, whatever his place, and asks no opponent to be near. The last one is staged: its script writes blocks of its own. */
static const struct { uint32_t program; const char *what; int staged; } RACE_PROGRAMS[] = {
    { 0x3B87E6A5u, "a race of the free world", 0 }, { 0xE27526D0u, "a challenge on the road", 0 }, { 0xFE9E9CD7u, "a challenge after a switch", 0 },
    { 0x5CBDA7AEu, "a race in a mission", 0 }, { 0xED912B03u, "a race in a mission", 0 }, { 0x8B52C44Cu, "a race in a mission", 0 },
    { 0xD232246Du, "a race the game stages", 1 },
};
struct race_kept { uint32_t car; struct race_block game, ours; };
static struct {
    struct race_kept car[RACE_CARS]; int n;
    int64_t at, who_at, seen;          /* the next look, the next look at the programs, the last one with an opponent */
    int on, who, band, step, changed, listed, lost;   /* a race runs; its place in RACE_PROGRAMS or -1; the rows it was last written for; blocks written; race_list came; race_lost */
    const char *why;                   /* nothing is written for this reason, NULL = it is */
    float far_ahead, far_behind;                /* metres ahead and behind of the player, the most since the rows changed */
    uint32_t programs[64]; int running;
    struct race_block other; int others;   /* race_other */
} g_race;

static int race_between(float v, float lo, float hi) { return v >= lo && v <= hi; }   /* not a number: no */
static int race_zero(const uint8_t b[3]) { return !(b[0] | b[1] | b[2]); }
/* The scripts' race part made this block. */
static int race_games(const struct race_block *b) {
    return b->grip_on == 1 && b->grip_near == -20 && race_between(b->grip_far, 0, 25) && b->lead_on == 0 && b->band_on <= 1 && b->drive <= 1 && b->spin_on <= 1 &&
           b->spin[0] == 0.5f && b->spin[1] == 0.8f && b->spin[2] == 1.2f && b->spin[3] == 12 &&
           race_zero(b->zero1) && race_zero(b->zero2) && race_zero(b->mark) && race_zero(b->zero3) && race_zero(b->zero4) &&
           race_between(b->power, 0, 2) && race_between(b->grip, -1, 2) && race_between(b->brakes, 0, 2) && race_between(b->draft, 0, 2) &&
           race_between(b->middle, -100, 100) && race_between(b->behind_m, 0, 1000) && race_between(b->ahead_m, 0, 1000) &&
           race_between(b->behind, 0, 100) && race_between(b->ahead, -100, 0);
}
static int race_marked(const struct race_block *b) { return !memcmp(b->mark, RACE_MARK, 3); }
/* The band with s more at every distance. It is a line from its value behind through 0 at the middle to its value ahead, so the values get s and the
   middle goes where the steeper side has its 0 then. The ends of the line stay where they are. Between the two old and new zeros, some metres around
   the player, up to s is missing, everywhere else it is right to the last digit. Nobody is held back more than the scripts do it at their most. */
static void race_shift(struct race_block *b, float s) {
    float x = b->behind > 0 ? b->behind_m / b->behind : -1, y = b->ahead < 0 ? b->ahead_m / -b->ahead : -1;   /* metres for one percent */
    float per = x < 0 ? y : y < 0 || x < y ? x : y, move = per < 0 ? 0 : s * per;
    const float low = b->ahead < RACE_SLOWEST ? b->ahead : RACE_SLOWEST;
    b->behind_m = b->behind > 0 ? b->behind_m + move : s > 0 ? move : 0;
    b->ahead_m = b->ahead < 0 ? b->ahead_m - move : s < 0 ? -move : 0;
    if (b->behind_m < 0) b->behind_m = 0;
    if (b->ahead_m < 0) b->ahead_m = 0;
    b->middle += move; b->behind += s; b->ahead += s;
    if (b->ahead < low) b->ahead = low;
}
static void race_make(const struct race_block *game, int band, int step, struct race_block *o) {   /* band: the rubber banding stays */
    const struct race_step *d = &RACE_STEPS[step];
    *o = *game;
    if (!band) {
        o->grip_on = o->drive = o->spin_on = 0;                       /* 0: the grip at any distance */
        o->grip = o->power = o->brakes = o->draft = 0;
        o->band_on = 1; o->middle = -100000; o->behind_m = o->ahead_m = 0; o->behind = o->ahead = d->speed;   /* everybody is ahead of the middle */
    } else if (o->band_on) race_shift(o, d->speed);                   /* off in the last part of a race: the car keeps the speed it had, ours is in it */
    o->grip += d->grip; o->power += d->power; o->brakes += d->brakes;
    memcpy(o->mark, RACE_MARK, 3);
}

static int rbr_get(void) { int i = cfg_index(RACE_KEY_BAND); return i < 0 ? -1 : g_on[i]; }
static int rdr_get(void) {
    int e = cfg_index(RACE_KEY_EASY), h = cfg_index(RACE_KEY_HARD), v = cfg_index(RACE_KEY_VERY);
    return e < 0 || h < 0 || v < 0 ? -1 : g_on[e] ? RACE_EASY : g_on[h] ? RACE_HARD : g_on[v] ? RACE_VERY_HARD : RACE_DEFAULT;
}
static void race_say_safe(void) { if (g_only_tab) lg("Race rows: a safe start leaves the races as they are, it counts from the next start on"); }
static int rbr_set(int v) { int i = cfg_index(RACE_KEY_BAND); if (i < 0) return -1; g_on[i] = v; g_race.at = 0; race_say_safe(); return 0; }   /* race_tick follows */
static int rdr_set(int v) {
    if (rdr_get() < 0 || v < RACE_EASY || v > RACE_VERY_HARD) return -1;
    g_on[cfg_index(RACE_KEY_EASY)] = v == RACE_EASY; g_on[cfg_index(RACE_KEY_HARD)] = v == RACE_HARD; g_on[cfg_index(RACE_KEY_VERY)] = v == RACE_VERY_HARD;
    g_race.at = 0;
    race_say_safe();
    return 0;
}
static void race_new_game(void) { memset(&g_race, 0, sizeof g_race); }

/* The programs whose threads run now, into g_race.programs, and the race among them: its place in RACE_PROGRAMS, or -1 and g_race.why. */
static int race_program(void) {
    static uint64_t thread[RACE_THREADS_MOST];
    uint64_t list;
    uint16_t n = 0;
    int found = -1, staged = 0;
    g_race.running = 0;
    g_race.why = "the list of running scripts cannot be read";
    if (gym_ptr(g_base + RACE_THREADS, &list) || phys_rw(g_base + RACE_THREADS + 8, &n, 2, 0) || !n || n > RACE_THREADS_MOST || phys_rw(list, thread, n * sizeof thread[0], 0)) return -1;
    for (int i = 0; i < n; i++) {
        uint8_t b[0x354 - 0x2B8];               /* program at 0, state at +0x94, number of the thread at +0x98 */
        uint32_t program, id;
        if (!(i % 16) && own_gone(g_pid)) return -1;
        if (thread[i] < 0x10000 || thread[i] >> 47 || phys_rw(thread[i] + 0x2B8, b, sizeof b, 0)) return -1;
        memcpy(&program, b, 4); memcpy(&id, b + 0x98, 4);
        if (!id || (b[0x94] >= 4 && b[0x94] <= 7)) continue;      /* a free one keeps the name of its last program; 4 to 7: it is over */
        if (g_race.running < 64) g_race.programs[g_race.running++] = program;
        for (int k = 0; k < (int)(sizeof RACE_PROGRAMS / sizeof RACE_PROGRAMS[0]); k++) {
            if (RACE_PROGRAMS[k].program != program) continue;
            if (RACE_PROGRAMS[k].staged) staged = k + 1;
            else if (k > found) found = k;                         /* a mission before the free world, only for the log */
        }
    }
    g_race.why = staged ? "the game stages this one itself" : found < 0 ? "no program runs that is known to have a race" : NULL;
    return staged ? staged - 1 : found;
}
static void race_list(void) {                                      /* once in a game, and when nothing is known about the race */
    char s[64 * 9 + 1] = "";
    for (int i = 0, o = 0; i < g_race.running; i++) o += snprintf(s + o, sizeof s - (size_t)o, " %08x", g_race.programs[i]);
    lg("Race: %d scripts run:%s", g_race.running, s);
}

/* Writes a block when the entry still is what it was a moment ago: cars leave, and the last one of the table takes their place. */
static int race_write(int i, const struct race_car *was, const struct race_block *b) {
    const uint64_t at = g_base + RACE_TABLE + 4 + (uint64_t)i * sizeof *was;
    struct race_car now;
    if (phys_rw(at, &now, sizeof now, 0) || now.car != was->car || memcmp(&now.b, &was->b, sizeof now.b)) { own_gone(g_pid); return -1; }   /* asked here too: reads that differ may come from a closed game */
    if (own_gone(g_pid)) return -1;                                /* never through the page tables of a game that closed */
    if (phys_rw(at + offsetof(struct race_car, b), (void *)b, sizeof *b, 1)) return -1;
    if (phys_rw(at, &now, sizeof now, 0) || now.car != was->car || memcmp(&now.b, b, sizeof *b)) return -1;
    g_race.changed++;
    return 0;
}
static struct race_kept *race_find(uint32_t car, int add) {
    for (int i = 0; i < g_race.n; i++) if (g_race.car[i].car == car) return &g_race.car[i];
    if (!add || g_race.n >= RACE_CARS) return NULL;
    g_race.car[g_race.n] = (struct race_kept){ .car = car };
    return &g_race.car[g_race.n++];
}
/* Many restarts without a pause: only the cars that are in the table are remembered then. */
static void race_forget(const struct race_car *c, int n) {
    int left = 0;
    for (int k = 0; k < g_race.n; k++) for (int i = 0; i < n; i++) if (c[i].car == g_race.car[k].car) { g_race.car[left++] = g_race.car[k]; break; }
    g_race.n = left;
}
/* One car. want: ours goes in, else what the game had comes back, and only over ours. 1 = it has our numbers now. */
static int race_one(int i, const struct race_car *c, int want, int band, int step) {
    const int games = race_games(&c->b);                           /* the script wrote a new one, or this is the first look */
    struct race_kept *k = race_find(c->car, games && want);
    struct race_block o;
    if (!k || (games ? !want : !race_marked(&c->b))) return 0;     /* marked and no record: from before Leonida was loaded again. It stays until the script's next */
    if (games) k->game = c->b;
    else if (!want && memcmp(&c->b, &k->ours, sizeof o)) return 0; /* not as we wrote it */
    if (want) race_make(&k->game, band, step, &o); else o = k->game;
    if (memcmp(&o, &c->b, sizeof o) && race_write(i, c, &o)) return 0;
    if (want) k->ours = o;
    return want;
}
static void race_gaps(const struct race_car *c, int n, int me) {   /* the most ahead and behind, for the log */
    float mine, m;
    if (me < 0 || me >= n || c[me].route < 0x10000 || c[me].route >> 47 || phys_rw(c[me].route + 0x160, &mine, 4, 0)) return;
    for (int i = 0; i < n; i++) {
        if (!(i % 16) && own_gone(g_pid)) return;
        if (!c[i].car || phys_rw(c[i].route + 0x160, &m, 4, 0)) continue;
        m -= mine;
        if (!race_between(m, -100000, 100000)) continue;
        if (m > g_race.far_ahead) g_race.far_ahead = m;
        if (-m > g_race.far_behind) g_race.far_behind = -m;
    }
}
static const char *race_rows(char *s, size_t n, int band, int step) {
    snprintf(s, n, "No Rubber Banding %s, Race Difficulty %d", band ? "off" : "on", step);
    return s;
}
static void race_say(const char *what) {
    char s[64];
    lg("Race: %s, %s: the farthest opponents were %.0f m ahead and %.0f m behind, %d blocks written", what, race_rows(s, sizeof s, g_race.band, g_race.step),
       (double)g_race.far_ahead, (double)g_race.far_behind, g_race.changed);
    g_race.far_ahead = g_race.far_behind = 0;
}
/* An opponent's drive was started anew: he has the engine's own numbers until the script writes his. The same car can get them after its finish or for
   another part of a mission, nothing in the table tells that apart, so they are left alone. */
static void race_lost(int lost, int cars) {
    if (lost > g_race.lost) lg("Race: %d of %d opponents had our numbers and have others now, not those of a race: left alone until the script writes theirs", lost, cars);
    g_race.lost = lost;
}
static void race_over(void) {
    if (g_race.on) race_say("over");
    g_race.on = g_race.n = g_race.changed = g_race.lost = 0; g_race.who_at = 0;
}
static void race_check(int ok, const char *text) {                 /* the CHECK lines show it for the settings that are on */
    static const char *const KEYS[] = { RACE_KEY_BAND, RACE_KEY_EASY, RACE_KEY_HARD, RACE_KEY_VERY };
    for (int i = 0; i < 4; i++) check_value(KEYS[i], ok, "%s", text);
}
/* Cars drive a route with the player, but not with the numbers of a race: a chase, or a race we do not know. Said a few times in a game, for the log. */
static void race_other(const struct race_car *c, int n, int me) {
    int i = me == 0;
    if (me < 0 || i >= n || me >= n || g_race.others >= 5 || c[i].route < 0x10000 || !memcmp(&c[i].b, &g_race.other, sizeof g_race.other)) return;
    const struct race_block *b = &g_race.other;
    g_race.other = c[i].b; g_race.others++;
    lg("Race: none, but %d cars on a route have other numbers and are left alone: grip %d %g %g %g, power %g, held back %d, band %d %g %g %g %g %g, brakes %g, spin %d %g", n, b->grip_on,
       (double)b->grip_near, (double)b->grip_far, (double)b->grip, (double)b->power, b->lead_on, b->band_on, (double)b->middle, (double)b->behind_m, (double)b->behind, (double)b->ahead_m,
       (double)b->ahead, (double)b->brakes, b->spin_on, (double)b->spin[0]);
}
static void race_look(int64_t t) {
    static struct race_car c[RACE_CARS];
    uint32_t n = 0;
    int32_t me = -1;
    int cars = 0, ours = 0, lost = 0, band = rbr_get() != 1, step = rdr_get();
    char s[64], said[160];
    if (step < 0) step = RACE_DEFAULT;
    int failed = phys_rw(g_base + RACE_TABLE, &n, 4, 0) || n > RACE_CARS || (n && (phys_rw(g_base + RACE_TABLE + 4, c, n * sizeof c[0], 0) || phys_rw(g_base + RACE_ME, &me, 4, 0)));
    if (!failed && g_race.n == RACE_CARS) race_forget(c, (int)n);
    for (int i = 0; !failed && i < (int)n; i++) {                  /* car = 0: not an opponent in a race */
        const int other = !race_games(&c[i].b) && !race_marked(&c[i].b);
        lost += other && i != me && race_find(c[i].car, 0);
        if (i == me || c[i].car == RACE_NOBODY || c[i].route < 0x10000 || c[i].route >> 47 || other) c[i].car = 0;
        cars += c[i].car != 0;
    }
    if (!cars) {                                                   /* between two parts of a race the table can be empty for a moment */
        if (g_race.on && t - g_race.seen >= RACE_GONE_MS) race_over();
        if (!failed && !g_race.on) race_other(c, (int)n, me);
        race_check(failed ? CHECK_WRONG : CHECK_WAITS, failed ? "the table of cars on a route cannot be read or holds too many" : "no race runs");
        return;
    }
    g_race.seen = t;
    if (t >= g_race.who_at) {
        const char *was = g_race.why;
        g_race.who_at = t + 1000;
        g_race.who = race_program();
        if (g_race.on && was && !g_race.why) g_race.on = 0;        /* its program was not there yet at the first look: the line of a start comes now */
        else if (g_race.on && !was && g_race.why) lg("Race: nothing more is written, %s", g_race.why);
        race_gaps(c, (int)n, me);
        if (g_own_gone) return;                                    /* it closed: game_loop ends */
    }
    const int own = band && step == RACE_DEFAULT;                  /* both rows on the game's own */
    if (g_race.on && (band != g_race.band || step != g_race.step)) race_say("until now");
    g_race.band = band; g_race.step = step;
    for (int i = 0; i < (int)n && !g_only_tab; i++) if (c[i].car && !g_own_gone) ours += race_one(i, &c[i], !own && !g_race.why, band, step);
    if (g_own_gone) return;
    race_lost(lost, cars + lost);
    race_rows(s, sizeof s, band, step);
    const char *why = g_only_tab ? "a safe start changes no races" : g_race.why ? g_race.why : own ? "both rows stand on the game's own" : NULL;
    if (!g_race.on) {
        g_race.on = 1;
        lg("Race: %s (%08x), %d opponents, %s: %d blocks written%s%s", g_race.who < 0 ? "not known" : RACE_PROGRAMS[g_race.who].what,
           g_race.who < 0 ? 0 : RACE_PROGRAMS[g_race.who].program, cars, s, g_race.changed, why ? ", " : "", why ? why : "");
        if (!g_race.listed || g_race.who < 0) { g_race.listed = 1; race_list(); }
    }
    if (why) snprintf(said, sizeof said, "%d opponents, nothing is written, %s", cars, why);
    else snprintf(said, sizeof said, "%s, %d of %d opponents have our numbers, %d blocks written", s, ours, cars + lost, g_race.changed);
    race_check(why || !ours ? CHECK_WAITS : CHECK_OK, said);
}
/* Once a second, ten times a second in a race. */
static void race_tick(void) {
    int64_t t = now_ms();
    if (t < g_race.at) return;
    race_look(t);
    g_race.at = t + (g_race.on ? RACE_MS : RACE_IDLE_MS);
}
#endif
