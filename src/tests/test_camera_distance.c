/* needs: gCD */
/* Camera Distance and Vehicle Camera Distance: the real sites and cave (the bytes in game/<version>/) with every kind of factor, weapon, vehicle
   and camera, beside the same rule written in C; then what the payload does with the two rows, settings.txt and the log. The game's own
   camera around the site runs on the PC only with the eboot (not in this repository). x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#pragma GCC diagnostic pop

static uint64_t g_base;
static uint8_t *at(uint64_t rva) { return (uint8_t *)(uintptr_t)(g_base + rva); }
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); at(l->rva)[i] = (uint8_t)v; } }

/* ------------------------------------------------ vipatch.c, live_code.h and log_check.h on this block */
static int g_on[N_GROUPS], g_cfg[N_GROUPS], g_tab_ready = 1, g_own_gone, unwritable, no_file, closes;
static int reads, writes, sites, notes, says; static char file[80], last_log[600], last_note[300];
static int phys_rw(uint64_t a, void *b, size_t n, int w) {
    reads++;
    if (w && unwritable) return -1;
    if (w) { writes++; memcpy((void *)(uintptr_t)a, b, n); } else memcpy(b, (void *)(uintptr_t)a, n);
    return 0;
}
static int cfg_index(const char *k) { for (int i = 0; i < N_GROUPS; i++) if (!strcmp(GROUPS[i].name, k)) return i; assert(0); return -1; }
static int cfg_set(const char *k, int v) { snprintf(file, sizeof file, "%s=%d", k, v); return no_file; }
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static int row_here(uint32_t rva, uint32_t key) { return !memcmp(at(rva), &key, 4); }
static int is(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); if (at(l->rva)[i] != v) return 0; } return 1; }
static int live_state(const struct pline *l, int n) {
    assert(l == gCD && n == 3); reads++;
    if (!is(&l[0], l[0].new_) && !is(&l[0], l[0].orig)) return -1;
    return is(&l[1], l[1].new_) && is(&l[2], l[2].new_) && is(&l[0], l[0].new_) ? 1 : is(&l[1], l[1].orig) && is(&l[2], l[2].orig) ? 0 : -1;
}
static int live_write(const struct pline *l, int n, int on) {
    if (closes) { g_own_gone = 1; reads = 0; return -1; }
    assert(live_state(l, n) == !on); sites++;
    if (on) line(&l[0], l[0].new_);
    for (int i = 1; i < 3; i++) line(&l[i], on ? l[i].new_ : l[i].orig);
    return 0;
}
#define KEEP(name, to, count) static void name(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(to, sizeof to, f, a); va_end(a); count++; }
static int logs; static char last_say[200];
KEEP(lg, last_log, logs) KEEP(notify, last_note, notes) KEEP(switched, last_say, says)
static char row[80]; static void check_row(const char *n, const char *to) { snprintf(row, sizeof row, "%s: %s", n, to); }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static char text[2][192]; static int verdict[2]; static uint32_t ran[2];
static int which(const char *n) { assert(!strcmp(n, CD_FOOT) || !strcmp(n, CD_RIDE)); return !strcmp(n, CD_RIDE); }
static void check_value(const char *n, int ok, const char *f, ...) { int k = which(n); verdict[k] = ok; va_list a; va_start(a, f); assert(vsnprintf(text[k], sizeof text[k], f, a) < (int)sizeof text[k]); va_end(a); }
static void check_ran(const char *n, uint32_t c) { ran[which(n)] = c; }
#include "camera_distance.h"
#define BOX (*(struct cd_box *)at(CD_BOX))

/* ---- one pass through the site: all registers in and out */
enum { AX, BX, CX, DX, SI, DI, BP, R8, R9, R10, R11, R12, R13, R14, R15, NREG };
__attribute__((visibility("hidden"))) uint64_t g_r[NREG], g_site;
__attribute__((visibility("hidden"))) float g_x[8][4];
__asm__(".text\n.globl run_site\nrun_site:\n"
        "push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"
        "vmovups g_x(%rip),%xmm0; vmovups 16+g_x(%rip),%xmm1\n"
        "mov g_r(%rip),%rax; mov 8+g_r(%rip),%rbx; mov 16+g_r(%rip),%rcx; mov 24+g_r(%rip),%rdx; mov 32+g_r(%rip),%rsi; mov 40+g_r(%rip),%rdi; mov 48+g_r(%rip),%rbp\n"
        "mov 56+g_r(%rip),%r8; mov 64+g_r(%rip),%r9; mov 72+g_r(%rip),%r10; mov 80+g_r(%rip),%r11; mov 88+g_r(%rip),%r12; mov 96+g_r(%rip),%r13; mov 104+g_r(%rip),%r14; mov 112+g_r(%rip),%r15\n"
        "call *g_site(%rip)\n"
        "mov %rax,g_r(%rip); mov %rbx,8+g_r(%rip); mov %rcx,16+g_r(%rip); mov %rdx,24+g_r(%rip); mov %rsi,32+g_r(%rip); mov %rdi,40+g_r(%rip); mov %rbp,48+g_r(%rip)\n"
        "mov %r8,56+g_r(%rip); mov %r9,64+g_r(%rip); mov %r10,72+g_r(%rip); mov %r11,80+g_r(%rip); mov %r12,88+g_r(%rip); mov %r13,96+g_r(%rip); mov %r14,104+g_r(%rip); mov %r15,112+g_r(%rip)\n"
        "vmovups %xmm0,g_x(%rip); vmovups %xmm1,16+g_x(%rip)\n"
        "pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
extern void run_site(void);

/* How he moves: 0 while he stands, 0.27 to 0.93 while he walks (seen on the console). The game's camera reads it, 3.4.0-rc2 took it for the time of a
   frame, and the camera did not move while he stood. Ours must not look at it. */
#define MOVES (CD_SITE == 0x111AF6Du ? 0xAD0E3D4u : 0xADB71A4u)
static uint8_t *camera, *part, *director, *radio;      /* the camera, its part with the distances, what tells weapon and vehicle */
static const float DATA[4] = { 2.5f, 3.5f, 1.25f, -7 }, SCALE[4] = { 1, 1.5f, 0.1f, 3 };
static float out[4];
static void p32(void *p, uint32_t v) { memcpy(p, &v, 4); }
static void p64(void *p, uint64_t v) { memcpy(p, &v, 8); }
static float pass(void) {                              /* returns by how much the longest one was multiplied */
    uint64_t in[NREG]; static uint8_t was[0x1400];
    for (int i = 0; i < NREG; i++) in[i] = 0x1111111111111111ull * (uint64_t)(i + 1);
    in[BX] = (uint64_t)(uintptr_t)part;
    memcpy(g_r, in, sizeof in); memcpy(g_x[0], DATA, 16); memcpy(was, camera, sizeof was);
    g_site = g_base + CD_SITE; run_site();
    static const int KEPT[] = { BX, SI, DI, BP, R12, R13, R14, R15 };   /* rdi and rsi are set for the game's next call */
    for (unsigned i = 0; i < sizeof KEPT / sizeof *KEPT; i++) assert(g_r[KEPT[i]] == in[KEPT[i]]);
    assert(!memcmp(was, camera, sizeof was));          /* the game stores the distances itself */
    memcpy(out, g_x[0], 16);
    return out[1] / (DATA[1] * SCALE[1]);
}
/* the second site: what becomes of the distance the camera had */
static float held(float was) {
    static float frame[64] __attribute__((aligned(64))); uint64_t in[NREG]; float x[4] = { was, 7, 8, 9 }, *bp = frame + 48;
    for (int i = 0; i < NREG; i++) in[i] = 0x2222222222222222ull + (uint64_t)i;
    in[BP] = (uint64_t)(uintptr_t)bp; memset(frame, 0, sizeof frame);
    memcpy(g_r, in, sizeof in); memcpy(g_x[0], DATA, 16); memcpy(g_x[1], x, 16);
    g_site = g_base + CD_KEEP; run_site();
    assert(!memcmp(g_r, in, sizeof in) && !memcmp(g_x[0], DATA, 16));               /* no other register */
    for (int i = 0; i < 64; i++) assert(i >= 8 && i < 12 ? !memcmp(&frame[i], &x[i - 8], 4) : frame[i] == 0);   /* [rbp - 0xA0]: the game's own number */
    return g_x[1][0];
}
static void passes(int n) { while (n--) pass(); }
static int near_(float a, float b) { return fabsf(a - b) < 1e-5f; }
static float okay(float f) { return f >= 0.7f && f <= 2.0f ? f : 1.0f; }
/* The rule in C: where the factor is after this frame */
static float rule(float now, float want, int up, uint32_t us) {
    float to = up ? 1.0f : okay(want), from = okay(now), step = (float)(us < 5000 ? 5000 : us > 50000 ? 50000 : us) * 3e-6f;
    return fabsf(to - from) > step ? from + copysignf(step, to - from) : to;
}
static void game_like_new(void) {
    memset(at(gCD[0].rva - 0x100), 0xCC, 0x100); memset(at(gCD[0].rva), 0, CD_BOX - gCD[0].rva); BOX = (struct cd_box){ 0 }; line(&gCD[1], gCD[1].orig); line(&gCD[2], gCD[2].orig); at(CD_SITE)[5] = at(CD_KEEP)[8] = 0xC3;
    memset(g_on, 0, sizeof g_on); memset(g_cfg, 0, sizeof g_cfg); cd_new_game(); writes = sites = notes = says = logs = 0; file[0] = 0;
    memset(text, 0, sizeof text); ran[0] = ran[1] = 0;
}
static void row_set(int k, uint32_t v) { p32(at(CD_ROWS[k].val), v); }
static uint32_t row_is(int k) { uint32_t v; memcpy(&v, at(CD_ROWS[k].val), 4); return v; }

int main(void) {
    uint8_t *m = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(m != MAP_FAILED);
    g_base = (uint64_t)(uintptr_t)m; camera = at(0x200000); part = camera + 0xEA0; director = at(0x210000); radio = at(0x220000);
    assert(gCD[1].rva == CD_SITE && gCD[1].n == 5 && gCD[2].rva == CD_KEEP && gCD[2].n == 8 && gCD[0].rva + gCD[0].n <= CD_BOX);
    const int foot = cfg_index(CD_FOOT), ride = cfg_index(CD_RIDE);
    game_like_new();
    p64(camera, g_base + GY_VT_TP); memcpy(part + 0x10, SCALE, 16); p32(part + 8, 0x40490FDB);
    p64(at(GY_DIRECTOR), (uint64_t)(uintptr_t)director); p64(at(RADIO_OBJECT), (uint64_t)(uintptr_t)radio); director[0x300] = 0xFF;
    uint32_t us = 16667; float dt = 1 / 60.f; p32(at(FRAME_US), us);

    /* not in: the game's own instruction */
    assert(near_(pass(), 1)); float own[4]; memcpy(own, out, 16); for (int i = 0; i < 4; i++) assert(own[i] == DATA[i] * SCALE[i]);
    assert(held(4.7f) == 4.7f);

    /* in, both on the game's own, or broken: to the last bit the same */
    for (int i = 0; i < 3; i++) line(&gCD[i], gCD[i].new_);
    static const float BAD[] = { 0, -0.0f, 1, NAN, -NAN, INFINITY, -INFINITY, 0.69f, 2.0001f, -1.5f, 150, 1e-40f, 1e38f };
    for (unsigned i = 0; i < sizeof BAD / sizeof *BAD; i++) for (unsigned k = 0; k < sizeof BAD / sizeof *BAD; k++) {
        BOX = (struct cd_box){ { { .want = BAD[i] }, { .want = BAD[k] } }, .now = BAD[k] };
        pass(); assert(!memcmp(out, own, 16) && BOX.now == 1 && BOX.way[0].used == 1 && held(4.7f) == 4.7f);
        p64(radio + 0xF98, 1); pass(); p64(radio + 0xF98, 0); assert(!memcmp(out, own, 16) && BOX.way[1].used == 1);
    }

    /* every mix: beside the rule in C */
    static const float F[] = { 0, 0.7f, 0.8f, 1, 1.1f, 1.5f, 2, 2.5f, NAN }, WALK[] = { 0, 0.27f, 0.93f, NAN };
    static const uint32_t T[] = { 0, 1000, 8333, 16667, 25000, 33333, 50000, 0xFFFFFFFF };
    static const uint8_t WEAPON[] = { 0xFF, 0, 1, 3, 2, 0x7F };
    int n = 0;
    for (unsigned a = 0; a < 9; a++) for (unsigned b = 0; b < 9; b++) for (unsigned c = 0; c < 9; c++) for (unsigned t = 0; t < 8; t++) for (unsigned w = 0; w < 6; w++) for (int car = 0; car < 2; car++) {
        BOX = (struct cd_box){ { { .want = F[a] }, { .want = F[b] } }, .now = F[c] };
        p32(at(FRAME_US), T[t]); memcpy(at(MOVES), &WALK[n % 4], 4); director[0x300] = WEAPON[w]; p64(radio + 0xF98, car ? 0x12345678 : 0);
        float x = rule(F[c], car ? F[b] : F[a], WEAPON[w] != 0xFF, T[t]), got = pass();
        assert(near_(got, x) && near_(BOX.now, x) && BOX.way[car].used == BOX.now && !BOX.way[!car].frames && BOX.way[car].frames == 1 && BOX.aimed == (WEAPON[w] != 0xFF) && !BOX.other);
        assert(BOX.now >= 0.7f && BOX.now <= 2 && BOX.way[car].nearest == own[0] && BOX.way[car].farthest == own[1] && near_(BOX.way[car].at, 3.1415927f));
        for (int i = 0; i < 4; i++) assert(near_(out[i], own[i] * BOX.now));
        assert(BOX.way[0].want == F[a] || F[a] != F[a]); n++;
        assert(near_(held(3.3f) * okay(F[c]), 3.3f * BOX.now));    /* the distance goes the same way as the factor */
    }
    p32(at(FRAME_US), us); director[0x300] = 0xFF; p64(radio + 0xF98, 0);

    /* it moves there in a third of a second, never past it, and stays; a weapon up and down again; into a car */
    BOX = (struct cd_box){ { { .want = 2 }, { .want = 0.7f } }, .now = 1 };
    int k = 0; float last = 1; while (last != 2) { float f = pass(); assert(f >= last && f <= 2 && ++k < 30); last = BOX.now; } assert(k >= 19 && k <= 21);
    for (int i = 0; i < 1000; i++) assert(near_(pass(), 2) && BOX.now == 2);
    director[0x300] = 0; for (k = 0; BOX.now != 1; k++) { pass(); assert(k < 30); } assert(k >= 19 && k <= 21); pass(); assert(!memcmp(out, own, 16));
    director[0x300] = 0xFF; passes(40); assert(BOX.now == 2);
    p64(radio + 0xF98, 1); passes(40); assert(BOX.now == 0.7f && BOX.way[1].used == 0.7f && BOX.way[0].used == 2);
    p64(radio + 0xF98, 0); passes(40); assert(BOX.now == 2);

    /* he had 6 m of 5.0 to 7.0 at 200 %, aims and lets go, by hand and with a car between: each time the same share of what there is */
    float far = 6; for (int turn = 0; turn < 6; turn++) {
        director[0x300] = turn & 1 ? 0xFF : 0; p64(radio + 0xF98, turn == 4); k = 0;
        do { pass(); float f = held(far), x = far; far = f; assert(fabsf(f - x) <= 3 * 3 * dt + 1e-3f && ++k < 40); } while (BOX.step != 1);
        assert(fabsf(far - 3 * (turn & 1 ? 2.0f : 1)) < 1e-3f);
    }

    /* a third of a second at every frame rate, whether he stands or walks */
    for (unsigned f = 0; f < 5; f++) for (unsigned w = 0; w < 4; w++) {
        static const uint32_t RATE[] = { 60, 40, 30, 24, 20 }; p32(at(FRAME_US), 1000000 / RATE[f]); memcpy(at(MOVES), &WALK[w], 4);
        for (int up = 1; up >= 0; up--) { director[0x300] = up ? 0 : 0xFF; for (k = 0; BOX.now != (up ? 1 : 2); k++) { pass(); assert(k < 30); } assert(abs(k - (int)(RATE[f] / 3)) <= 1); }
    }
    p32(at(FRAME_US), us); p32(at(MOVES), 0);

    /* another camera of the same parts, no director, no radio object */
    p64(camera, g_base + GY_VT_TP + 8); k = (int)BOX.way[0].frames; pass(); assert(!memcmp(out, own, 16) && BOX.other == 1 && (int)BOX.way[0].frames == k && BOX.now == 2);
    BOX.step = 1.5f; pass(); assert(held(4.7f) == 4.7f); BOX.other = 1;    /* and not the step of ours before it */
    p64(camera, g_base + GY_VT_TP);
    p64(at(GY_DIRECTOR), 0); passes(40); assert(!memcmp(out, own, 16)); p64(at(GY_DIRECTOR), (uint64_t)(uintptr_t)director);
    p64(at(RADIO_OBJECT), 0); passes(40); assert(BOX.now == 2 && BOX.way[0].used == 2); p64(at(RADIO_OBJECT), (uint64_t)(uintptr_t)radio);

    /* ---- settings.txt: 0 is the game's own, and so is everything that is no percentage */
    static const struct { const char *v; int n; } LINES_[] = { { "0", 0 }, { "100", 0 }, { "70", 70 }, { "200\n", 200 }, { " 150 \r\n", 150 }, { "155", 155 }, { "69", 0 }, { "201", 0 }, { "1", 0 },
        { "-150", 0 }, { "", 0 }, { "nan", 0 }, { "NaN", 0 }, { "inf", 0 }, { "on", 0 }, { "0x96", 0 }, { "1.5", 0 }, { "150.7", 150 }, { "4294967446", 0 }, { "99999999999999999999", 0 } };
    for (unsigned i = 0; i < sizeof LINES_ / sizeof *LINES_; i++) assert(cfg_value(CD_FOOT, LINES_[i].v) == LINES_[i].n && cfg_value(CD_RIDE, LINES_[i].v) == LINES_[i].n);
    static const char *const ODD[] = { "1", "250", "69", "-150", "nan", "", "0x96", "100x", " \n" }, *const FINE[] = { "0", "100", " 0 \r\n", "100\n", "70", "150.7", "200\t" };
    for (unsigned i = 0; i < sizeof ODD / sizeof *ODD; i++) assert(!cfg_value(CD_RIDE, ODD[i]) && cfg_ignored(CD_RIDE, ODD[i]) && !cfg_ignored("Prone", ODD[i]));
    for (unsigned i = 0; i < sizeof FINE / sizeof *FINE; i++) assert(!cfg_ignored(CD_FOOT, FINE[i]));
    assert(cfg_value("Prone", "150") == 1 && cfg_value("Prone", "0") == 0 && cfg_value("Prone", "x") == 0);
    assert(!GROUPS[foot].def && !GROUPS[ride].def && supported_setting(&GROUPS[foot]) && supported_setting(&GROUPS[ride]));

    /* ---- both on the game's own: the site is never touched, nothing is said */
    game_like_new(); p32(at(CD_ROWS[0].title), joaat_l(CD_ROWS[0].key)); p32(at(CD_ROWS[1].title), joaat_l(CD_ROWS[1].key));
    for (int i = 0; i < 5; i++) cd_tick();
    assert(!sites && is(&gCD[1], gCD[1].orig) && is(&gCD[0], gCD[0].orig) && !logs && !notes && !text[0][0] && !text[1][0] && row_is(0) == 100 && row_is(1) == 100);
    g_tab_ready = 0; reads = 0; for (int i = 0; i < 5; i++) cd_tick(); assert(!reads); g_tab_ready = 1;    /* and nothing looked at but the rows */

    /* from settings.txt, one of them */
    game_like_new(); g_on[ride] = g_cfg[ride] = 150; cd_tick();
    assert(sites == 1 && live_state(gCD, 3) == 1 && BOX.way[0].want == 1 && BOX.way[1].want == 1.5f && BOX.now == 1 && logs == 1 && !strcmp(last_log, "Camera Distance: on foot 100%, in a vehicle 150%"));
    assert(row_is(0) == 100 && row_is(1) == 150 && !text[0][0] && verdict[1] == CHECK_WAITS && !strcmp(text[1], "150% wanted, the game holds 150%; not in a vehicle yet"));
    p64(radio + 0xF98, 1); director[0x300] = 1; pass(); director[0x300] = 0xFF; passes(40); cd_tick();
    assert(verdict[1] == CHECK_OK && ran[1] == 41 && !strcmp(text[1], "150% wanted, the game holds 150%; last in a vehicle: 150%, the game's own 2.50 to 5.25 m, the camera at 3.14 m; weapon up 1 times"));
    p64(radio + 0xF98, 0); passes(40); assert(!memcmp(out, own, 16)); cd_tick(); assert(live_state(gCD, 3) == 1 && !text[0][0]);

    /* the rows, live: on foot too, more than there is, the same again */
    row_set(0, 200); cd_tick();
    assert(sites == 1 && g_on[foot] == 200 && g_cfg[foot] == 200 && !strcmp(file, "Camera distance=200") && !strcmp(row, "Camera Distance: changed") && !strcmp(last_say, "Camera Distance 200%") && BOX.way[0].want == 2 && BOX.now == 1);
    passes(40); cd_tick(); assert(verdict[0] == CHECK_OK && !strncmp(text[0], "200% wanted, the game holds 200%; last on foot: 200%", 52));
    says = 0; cd_tick(); assert(!says); row_set(0, 7000); cd_tick(); assert(row_is(0) == 200 && g_on[foot] == 200); row_set(0, 3); cd_tick(); assert(row_is(0) == 70 && g_on[foot] == 70 && BOX.way[0].want == 0.7f);
    row_set(0, 101); cd_tick(); assert(g_on[foot] == 101 && BOX.way[0].want == 1.01f && verdict[0] == CHECK_OK);   /* a menu with steps of 1 would do no harm */
    /* both back: the camera moves there first, then the game has its bytes again; and on once more */
    row_set(0, 100); cd_tick(); assert(!g_on[foot] && !strcmp(file, "Camera distance=0") && !strcmp(last_say, "Camera Distance 100% (the game's own)") && live_state(gCD, 3) == 1);
    row_set(0, 180); cd_tick(); passes(40);
    row_set(0, 100); row_set(1, 100); cd_tick(); assert(live_state(gCD, 3) == 1 && !g_on[ride] && near_(BOX.now, 1.8f)); pass(); cd_tick(); assert(live_state(gCD, 3) == 1);
    passes(40); cd_tick(); assert(live_state(gCD, 3) == 0 && sites == 2 && strstr(last_log, "our code is out")); pass(); assert(!memcmp(out, own, 16));
    logs = 0; cd_tick(); assert(!logs && sites == 2); g_tab_ready = reads = 0; cd_tick(); assert(!reads); g_tab_ready = 1; cd_tick();
    BOX.now = 1.7f; row_set(1, 70); cd_tick(); assert(sites == 3 && BOX.now == 1 && BOX.way[1].want == 0.7f && !strcmp(file, "Vehicle camera distance=70"));   /* it begins at the game's own */

    /* the same from below: not before the camera is back */
    passes(40); assert(BOX.now == 1); p64(radio + 0xF98, 1); passes(40); assert(BOX.now == 0.7f); row_set(1, 100); cd_tick(); assert(sites == 3 && live_state(gCD, 3) == 1);
    pass(); cd_tick(); assert(sites == 3 && BOX.now < 1 && live_state(gCD, 3) == 1); passes(40); cd_tick(); assert(sites == 4 && live_state(gCD, 3) == 0); p64(radio + 0xF98, 0);
    row_set(1, 70); cd_tick(); assert(sites == 5);

    /* a new start of Leonida in the same game: what is in stays, what settings.txt does not want goes */
    cd_new_game(); cd_tick(); assert(sites == 5 && live_state(gCD, 3) == 1); cd_new_game(); g_on[ride] = 0; cd_tick(); assert(live_state(gCD, 3) == 0);
    /* settings.txt not written; the row is not there */
    no_file = 1; row_set(0, 120); cd_tick(); no_file = 0; assert(strstr(last_log, "NOT written") && g_on[foot] == 120);
    p32(at(CD_ROWS[0].title), 0); row_set(0, 200); cd_tick(); assert(g_on[foot] == 120 && g_cd_row[0] == -1); p32(at(CD_ROWS[0].title), joaat_l(CD_ROWS[0].key)); cd_tick(); assert(row_is(0) == 120);

    /* other code in a site or the cave: nothing is written there, he is told once, CHECK says WRONG, the row goes back */
    for (int c = 0; c < 3; c++) {
        game_like_new(); if (!c) line(&gCD[0], gCD[0].new_); *at(gCD[c].rva + 3) ^= 0x55; g_on[foot] = 130; cd_tick(); cd_tick();
        assert(!sites && BOX.way[0].want == 0 && notes == 1 && strstr(last_note, "not switched on") && verdict[0] == CHECK_WRONG && !strcmp(text[0], "130% wanted, its code is not in the game"));
        row_set(0, 160); cd_tick(); assert(row_is(0) == 130 && g_on[foot] == 130 && notes == 2 && !sites && !file[0]);
    }
    /* the factor cannot be written: the code does not go in; the game closes meanwhile: no message */
    game_like_new(); g_on[foot] = 130; g_tab_ready = 0; unwritable = 1; cd_tick(); assert(!sites && notes == 1); unwritable = 0; g_tab_ready = 1;
    game_like_new(); g_on[foot] = 130; closes = 1; cd_tick(); assert(!notes && !logs && g_own_gone); g_own_gone = 0;
    game_like_new(); cd_tick(); row_set(0, 130); cd_tick(); assert(!notes && !logs && !file[0] && !g_on[foot] && g_own_gone); g_own_gone = closes = 0;
    /* it closes while the code goes out: not one look after that */
    game_like_new(); g_on[foot] = 150; cd_tick(); passes(40); g_on[foot] = 0; BOX.way[0].want = 1; passes(40); assert(sites == 1 && BOX.now == 1);
    closes = 1; cd_tick(); assert(g_own_gone && !reads && sites == 1); g_own_gone = closes = 0;
    printf("Camera Distance: %d mixes as the rule in C, the rows, settings.txt and the log\n", n);
    return 0;
}
