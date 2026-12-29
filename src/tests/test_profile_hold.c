/* needs: gPH */
/* Lock Criminal Profile: the real site and cave (the bytes in game/<version>/) with every kind of points and action, and what the payload says
   about it. The game's function around the site runs on the PC only with the eboot (not in this repository). x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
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
static int g_own = 1, g_on[1], reads, unreadable;
static long g_play_s;
static char text[192]; static int verdict;
static int phys_rw(uint64_t a, void *b, size_t n, int w) { assert(!w); reads++; if (unreadable) return -1; memcpy(b, (void *)(uintptr_t)a, n); return 0; }
static int cfg_index(const char *k) { assert(!strcmp(k, "Lock criminal profile")); return 0; }
static int live_get(const char *n) { cfg_index(n); return at(PH_SITE)[0] == 0xE9; }
static int live_set(const char *n, int on) {
    cfg_index(n);
    if (on) line(&gPH[0], gPH[0].new_);
    line(&gPH[1], on ? gPH[1].new_ : gPH[1].orig);
    return 0;
}
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_none(const char *n) { cfg_index(n); text[0] = 0; verdict = -1; }
static void check_value(const char *n, int ok, const char *f, ...) { cfg_index(n); verdict = ok; va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
#include "profile_hold.h"
#define BOX (*(struct ph_box *)at(PH_BOX))

/* ---- one pass through the site: all registers in and out */
enum { AX, BX, CX, DX, SI, DI, BP, R8, R9, R10, R11, R12, R13, R14, R15, NREG };
__attribute__((visibility("hidden"))) uint64_t g_r[NREG], g_site;
__attribute__((visibility("hidden"))) float g_x[8][4];
__asm__(".text\n.globl run_site\nrun_site:\n"
        "push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"
        "vmovups g_x(%rip),%xmm0; vmovups 16+g_x(%rip),%xmm1; vmovups 32+g_x(%rip),%xmm2; vmovups 48+g_x(%rip),%xmm3\n"
        "vmovups 64+g_x(%rip),%xmm4; vmovups 80+g_x(%rip),%xmm5; vmovups 96+g_x(%rip),%xmm6; vmovups 112+g_x(%rip),%xmm7\n"
        "mov g_r(%rip),%rax; mov 8+g_r(%rip),%rbx; mov 16+g_r(%rip),%rcx; mov 24+g_r(%rip),%rdx; mov 32+g_r(%rip),%rsi; mov 40+g_r(%rip),%rdi; mov 48+g_r(%rip),%rbp\n"
        "mov 56+g_r(%rip),%r8; mov 64+g_r(%rip),%r9; mov 72+g_r(%rip),%r10; mov 80+g_r(%rip),%r11; mov 88+g_r(%rip),%r12; mov 96+g_r(%rip),%r13; mov 104+g_r(%rip),%r14; mov 112+g_r(%rip),%r15\n"
        "call *g_site(%rip)\n"
        "mov %rax,g_r(%rip); mov %rbx,8+g_r(%rip); mov %rcx,16+g_r(%rip); mov %rdx,24+g_r(%rip); mov %rsi,32+g_r(%rip); mov %rdi,40+g_r(%rip); mov %rbp,48+g_r(%rip)\n"
        "mov %r8,56+g_r(%rip); mov %r9,64+g_r(%rip); mov %r10,72+g_r(%rip); mov %r11,80+g_r(%rip); mov %r12,88+g_r(%rip); mov %r13,96+g_r(%rip); mov %r14,104+g_r(%rip); mov %r15,112+g_r(%rip)\n"
        "vmovups %xmm0,g_x(%rip); vmovups %xmm1,16+g_x(%rip); vmovups %xmm2,32+g_x(%rip); vmovups %xmm3,48+g_x(%rip)\n"
        "vmovups %xmm4,64+g_x(%rip); vmovups %xmm5,80+g_x(%rip); vmovups %xmm6,96+g_x(%rip); vmovups %xmm7,112+g_x(%rip)\n"
        "pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
extern void run_site(void);

static uint8_t *profile, *frame;                /* one character's entry, and the function's stack */
struct sum { float points, score; };
static struct sum pass(float points, float score, uint32_t action) {
    uint64_t in[NREG]; float x[8][4];
    int first = gPH[1].n == 8;                  /* 01.003.001: rbx and the stack; 01.002.001: r14 and ebx */
    for (int i = 0; i < NREG; i++) in[i] = 0x1111111111111111ull * (uint64_t)(i + 1);
    for (int i = 0; i < 8; i++) for (int k = 0; k < 4; k++) x[i][k] = (float)(100 * i + k);
    in[first ? BX : R14] = (uint64_t)(uintptr_t)profile; in[BP] = (uint64_t)(uintptr_t)frame + 0x100;
    uint32_t other = ~action;
    memcpy(frame, first ? &action : &other, 4);
    if (!first) in[BX] = 0xABCDull << 32 | action;
    x[1][0] = points; memcpy(profile + 0x144, &score, 4);
    memcpy(g_r, in, sizeof in); memcpy(g_x, x, sizeof x);
    g_site = g_base + PH_SITE;
    run_site();
    for (int i = 1; i < NREG; i++) assert(g_r[i] == in[i]);
    assert(!memcmp(g_x[2], x[2], sizeof x - 2 * sizeof x[0]));
    assert(!memcmp(profile + 0x144, &score, 4));                /* only the sum: the game stores it later */
    return (struct sum){ g_x[1][0], g_x[0][0] };
}
static int same(float a, float b) { return !memcmp(&a, &b, 4); }

int main(void) {
    uint8_t *m = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(m != MAP_FAILED);
    g_base = (uint64_t)(uintptr_t)m; profile = at(0x200000); frame = at(0x300000);
    memset(at(gPH[0].rva - 0x100), 0xCC, 0x400);                /* a jump beside the code stops there */
    BOX = (struct ph_box){ 0 };
    assert(gPH[1].rva == PH_SITE && gPH[0].rva + gPH[0].n <= PH_BOX);
    at(PH_SITE)[gPH[1].n] = 0xC3;                               /* the game goes on here: ret */

    static const uint32_t UP = 0x3B5969E7u, DOWN = 0xFBB59AECu;
    static const float POINTS[] = { -20, -5, -1, -0.25f, 0, -0.0f, 0.5f, 1, 5, 40, -100, 1e30f, -1e30f, 1e-40f };
    static const float SCORES[] = { 0, -5, -25, -59, -100, 10, 3.5f };
    static const uint32_t ACTIONS[] = { 0x2EA3ED76u, 0xEDFB28D0u, 0, 0xFFFFFFFFu, 0x3B5969E6u, 0xFBB59AEDu, 0x7BB59AECu, 0x3B5969E7u, 0xFBB59AECu };
    enum { NP = sizeof POINTS / sizeof *POINTS, NS = sizeof SCORES / sizeof *SCORES, NA = sizeof ACTIONS / sizeof *ACTIONS };

    /* off: the game's own instruction, none of our code */
    live_set("Lock criminal profile", 0); assert(phr_get() == 0);
    struct sum r = pass(-20, -5, ACTIONS[0]); assert(r.points == -20 && r.score == -25 && !BOX.events);

    /* on: no points, so the sum is the score to the last bit, but for the two actions of the story's step */
    assert(!phr_set(1) && phr_get() == 1);
    uint32_t events = 0, held = 0, passed = 0; float last = 0;
    for (int a = 0; a < NA; a++) for (int p = 0; p < NP; p++) for (int s = 0; s < NS; s++) {
        int story = ACTIONS[a] == UP || ACTIONS[a] == DOWN;
        r = pass(POINTS[p], SCORES[s], ACTIONS[a]);
        events++;
        if (story) { passed++; assert(same(r.points, POINTS[p]) && r.score == POINTS[p] + SCORES[s]); }
        else {
            assert(r.points == 0 && same(r.score, SCORES[s]));
            if (POINTS[p] != 0) { held++; last = POINTS[p]; }
        }
        assert(BOX.events == events && BOX.held == held && BOX.passed == passed && BOX.last == last);
    }
    /* broken points never reach the score */
    r = pass(NAN, -5, ACTIONS[0]); assert(r.points == 0 && r.score == -5);
    r = pass(INFINITY, -5, ACTIONS[0]); assert(r.points == 0 && r.score == -5);
    /* off again: as before */
    events = BOX.events;
    assert(!phr_set(0) && !phr_get()); r = pass(-20, -5, ACTIONS[0]); assert(r.points == -20 && r.score == -25 && BOX.events == events);
    assert(!phr_set(1));

    /* ---- CHECK: nothing is read before he is in the game or with the row off */
    reads = 0; g_on[0] = 1; ph_tick(); assert(!reads && !text[0]);
    g_play_s = 1; g_on[0] = 0; ph_tick(); assert(!reads && !text[0]);
    g_on[0] = 1; BOX = (struct ph_box){ 9, 4, -20, 1 }; ph_tick();
    assert(verdict == CHECK_OK && !strcmp(text, "4 of 9 changes held back, the last one -20.0 points; 1 let through for the story"));
    /* its code is not in the game (another mod's bytes there), the block is not there, or not readable: no "ok" */
    live_set("Lock criminal profile", 0); ph_tick(); assert(!text[0] && verdict == -1);
    live_set("Lock criminal profile", 1); ph_tick(); assert(verdict == CHECK_OK && text[0]);
    unreadable = 1; ph_tick(); assert(!text[0] && verdict == -1); unreadable = 0;
    g_own = 0; ph_tick(); assert(phr_get() == -1 && !text[0]);
    puts("Lock Criminal Profile tests passed");
    return 0;
}
