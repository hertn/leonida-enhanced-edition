/* needs: gPRN */
/* The Prone row's code, run for real: its patch lines go into a block laid out like the game. Behind the call, and at the
   three other places the code may leave to, are stand-ins that say where it came out; what the game does there is played in C.
   x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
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
static uint8_t *at(uint32_t rva) { return (uint8_t *)(uintptr_t)(g_base + rva); }
#define U32(rva) (*(uint32_t *)at(rva))

/* ------------------------------------------------ vipatch.c, live_code.h and log_check.h on this block */
static int g_own = 1, g_on[1], reads, dead;
static int phys_rw(uint64_t a, void *b, size_t n, int w) { assert(!w); reads++; if (dead) return -1; memcpy(b, (void *)(uintptr_t)a, n); return 0; }
static int cfg_index(const char *k) { assert(!strcmp(k, "Prone")); return 0; }
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); at(l->rva)[i] = (uint8_t)v; } }
static int is_on(void) { unsigned v; assert(sscanf(gPRN[1].orig + 2, "%2x", &v) == 1); return at(PR_SITE)[1] != (uint8_t)v; }
static int live_get(const char *name) { cfg_index(name); return is_on(); }
static int live_set(const char *name, int on) {
    cfg_index(name);
    if (on) line(&gPRN[0], gPRN[0].new_);
    line(&gPRN[1], on ? gPRN[1].new_ : gPRN[1].orig);
    return 0;
}
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static uint32_t ran; static char text[192]; static int text_n;   /* as long as log_check.h's */
static void check_ran(const char *name, uint32_t n) { cfg_index(name); ran = n; }
static void check_value(const char *name, int ok, const char *f, ...) { cfg_index(name); assert(ok == CHECK_OK); va_list a; va_start(a, f); text_n = vsnprintf(text, sizeof text, f, a); va_end(a); }
static int lines; static char said[96];
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(said, sizeof said, f, a); va_end(a); lines++; }
#include "prone.h"
#define AIM_BOX (*(struct pr_aim *)at(PR_AIM))
#define BOX (*(struct pr_box *)at(PR_BOX))

/* ---------------------------------------------------------------- the game */
enum { GAME = 1, LIE, STAND, END, CROUCH };
static int asked, answer;                                       /* the call the site was: made how often, what it says */
/* leaves nothing in the registers a function may use, but for its answer */
static uint32_t forbids(void *who, uint32_t what) {
    assert(!((uintptr_t)__builtin_frame_address(0) & 15) && who == (void *)0x1234 && what == 0x1C1855E);
    asked++;
    __asm__ volatile("mov $-1, %%rcx; mov %%rcx, %%rdx; mov %%rcx, %%rsi; mov %%rcx, %%rdi; mov %%rcx, %%r8; mov %%rcx, %%r9; mov %%rcx, %%r10; mov %%rcx, %%r11"
                     ::: "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11");
    return 0xABCD00u | (uint32_t)answer;
}
/* the game's own question before he stands up from lying */
static int may = 1, mays;
static uint32_t may_he(void *who, uint32_t what) { assert(!((uintptr_t)__builtin_frame_address(0) & 15) && who == (void *)0x5555 && !what); mays++; return 0xABCD00u | (uint32_t)may; }
__attribute__((visibility("hidden"))) uint64_t g_site, g_out[8];
/* the stance function around the site: r15 his stance, bl what it keeps in it, the others known; out: rax, way, rbx, rbp, r12 to r15 */
__asm__(".text\n.globl run_site\nrun_site:\n"
        "push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"
        "mov %edi, %r15d; mov $0x5511, %ebx; mov $0x5522, %ebp; mov $0x5533, %r12d; mov $0x5544, %r13d; mov $0x5555, %r14d\n"
        "sub $8, %rsp; lea 1f(%rip), %rax; mov %rax, (%rsp); mov $0x1234, %edi; mov $0x1C1855E, %esi; jmp *g_site(%rip)\n"
        "1: mov %rax, g_out(%rip); mov %rdx, 8+g_out(%rip); mov %rbx, 16+g_out(%rip); mov %rbp, 24+g_out(%rip)\n"
        "mov %r12, 32+g_out(%rip); mov %r13, 40+g_out(%rip); mov %r14, 48+g_out(%rip); mov %r15, 56+g_out(%rip)\n"
        "pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
extern void run_site(uint32_t stance);

static uint32_t stance;
static int here, still, late;                                   /* crouch works here; he stands still; frames until the game answers a tap */
static uint32_t button, no_crouch;                              /* the button the control scheme has crouch on; 1 = it means something else now */
static struct { uint8_t to_id[0x24]; uint32_t id; } acts[3] = { { .id = 0xE6454F59 }, { .id = 0x4830A7C7 }, { .id = 0x58A4AD48 } };
static struct { uint8_t to_count[0xE94]; uint32_t count; void **list; } prompts;
static void *done[3];
static uint32_t pad_at;                                         /* which of the four pads he plays with, 0x5C0 apart */
static int was, due, frames = 1;                                 /* frames a press stays in the list */
/* one frame, ms after the last: the game's list of actions done in it, the site, then what the game does where it came out */
static int frame(uint32_t ms, int press) {
    U32(PR_CLOCK) += ms;
    U32(PAD0 + 0x30) = press ? 0x100001 | button : 0x100001;    /* other buttons too */
    was = press ? was + 1 : 0;
    int crouch = press && was <= frames && !no_crouch;
    prompts.count = 0; prompts.list = done;
    if (stance & 1) done[prompts.count++] = &acts[0];
    if (crouch) done[prompts.count++] = &acts[1];
    if (stance & 2) done[prompts.count++] = &acts[2];
    if (crouch && was == 1) due = late + 1;
    int before = asked, tap = due && !--due && here && !answer;
    run_site(stance);
    int way = (int)g_out[1];
    assert(asked == before + 1 && g_out[3] == 0x5522 && g_out[4] == 0x5533 && g_out[5] == 0x5544 && g_out[6] == 0x5555 && g_out[7] == stance);
    assert(g_out[2] == (way == LIE ? 0x5500u : 0x5511u));       /* bl 0 = he may lie down */
    if (way == GAME || way == LIE) assert(g_out[0] == (0xABCD00u | (uint32_t)answer));
    if (way == STAND) stance = 0;
    else if (way == CROUCH) stance = here ? 1 : stance;
    else if (way == LIE && still) stance = stance == 2 ? 0 : 2;
    else if (way != END && tap && stance <= 2) stance = stance == 1 ? 0 : 1;
    assert(!(way == GAME && crouch && BOX.kept));               /* while the first tap is kept back the game must not see it, in no frame */
    if (way == END && crouch) due = 0;                          /* the game never saw this one */
    return way;
}
/* the console's game: the action comes with the button let go, and when he stood at the last one not before 776 ms after it */
static uint32_t act_at, stood_at, second; static int acted;
static int console(uint32_t ms, int press, uint32_t held) {
    uint32_t now = U32(PR_CLOCK) += ms;
    U32(PAD0 + pad_at + 0x30) = held | (press ? button : 0);
    if (was && !press) { act_at = now; if (second && now - stood_at < 776) act_at = stood_at + 776; acted = 1; }
    was = press;
    int crouch = acted && (int32_t)(now - act_at) >= 0; if (crouch) { acted = 0; second = stance == 0; stood_at = now; }
    prompts.list = done; prompts.count = 0; if (crouch) done[prompts.count++] = &acts[1];
    int before = asked; run_site(stance); int way = (int)g_out[1]; assert(asked == before + 1);
    if (crouch) due = late + 1;
    if (way == STAND) stance = 0, due = 0;
    else if (way == CROUCH) stance = 1, due = 0;
    else if (way == LIE) stance = 2, due = 0;
    else if (way == END) due = 0;
    else if (due && !--due && here && !answer) stance = stance == 1 ? 0 : 1;
    return way;
}
static int tap(uint32_t gap) { int w = frame(gap, 1); frame(16, 1); frame(16, 0); return w; }
static void fresh(uint32_t s) {
    memset(at(PR_BOX), 0, sizeof(struct pr_box)); stance = s; here = still = may = 1; late = was = due = answer = 0; no_crouch = 0; button = 0x20; act_at = stood_at = second = pad_at = 0; acted = 0; memset(at(PAD0), 0, 4 * 0x5C0); U32(PR_CLOCK) = 5000000;
}
static uint8_t views[0x800000], view[0x100];                    /* the camera registry and the player's view in it */
#define VIEW_AT (views + (uint64_t)(0x7FFF & 0x00572bd4) * 0x110 + 0x10 + 0x30)
static void first_person(int is) { U32(FOV_REG_CNT) = 0x8000; *(void **)at(FOV_REG_TBL) = views; *(uint32_t *)VIEW_AT = 0x2b95ea5e; *(void **)(VIEW_AT + 8) = view; *(uint32_t *)(view + 0x98) = is ? 2 : 1; }
static void wait_up(void) { uint32_t t = 0; while (stance == 2) { int w = frame(5, 0); t += 5; assert(w == (stance == 2 ? GAME : CROUCH) && t <= 250); } assert(stance == 1 && t >= 200 && !BOX.kept); }   /* the first tap comes through */
static void quiet(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 25) { uint32_t s = stance; frame(25, 0); assert(stance == s); } }

int main(void) {
    uint8_t *m = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(m != MAP_FAILED);
    g_base = (uint64_t)(uintptr_t)m; g_site = g_base + PR_SITE;
    assert(gPRN[1].rva == PR_SITE && gPRN[1].n == 5 && gPRN[0].rva >= PR_BOX + sizeof(struct pr_box) && gPRN[0].rva + gPRN[0].n <= 0xE81D700 && gPRN[2].rva + gPRN[2].n <= PR_AIM);
    uint8_t to_m[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 }; uint64_t q = (uint64_t)(uintptr_t)(void *)&may_he;
    memcpy(to_m + 2, &q, 8); memcpy(at(PR_MAY), to_m, sizeof to_m);
    uint8_t to_c[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 }; uint64_t f = (uint64_t)(uintptr_t)(void *)&forbids;
    memcpy(to_c + 2, &f, 8); memcpy(at(PR_WAS), to_c, sizeof to_c);
    const uint32_t places[] = { PR_SITE + 5, PR_LIE, PR_STAND, PR_END, PR_CROUCH };
    for (uint32_t i = 0; i < 5; i++) { uint8_t c[6] = { 0xBA, (uint8_t)(i + 1), 0, 0, 0, 0xC3 }; memcpy(at(places[i]), c, 6); }

    /* off: the game's own call, and none of our code */
    *(void **)at(SI_PROMPTS) = &prompts;
    live_set("Prone", 0); assert(prr_get() == 0);
    fresh(0); assert(tap(500) == GAME && stance == 1 && tap(100) == GAME && stance == 0 && !BOX.calls);
    assert(!prr_set(1) && prr_get() == 1);
    /* on, no tap or one tap: always the game's way, whatever he does; lying he crouches too, a quarter second later. Where the call's answer
       forbids the button nothing happens, lying too */
    for (uint32_t s = 0; s < 6; s++) for (int a = 0; a < 2; a++) {
        fresh(s); answer = a; quiet(1000);
        if (a) assert(tap(33) == GAME && stance == s && !BOX.kept);
        else if (s == 2) { assert(tap(33) == END && stance == 2); wait_up(); }
        else assert(tap(33) == GAME && stance == (s > 2 ? s : s == 1 ? 0 : 1));
        quiet(1000); assert(BOX.calls > 80 && !BOX.downs && !BOX.ups);
    }
    /* twice from standing and from crouching, with crouch on Circle, L3 or R3, the game answering in the same frame or up to two later: he
       lies, stays, and nothing changes his stance for 700 ms, not even more taps */
    for (uint32_t s = 0; s < 2; s++) for (uint32_t p = 0x20; p <= 0x400; p = p == 0x20 ? 0x200 : p * 2) for (late = 0; late < 3; late++) {
        int l = late; fresh(s); button = p; late = l;
        assert(tap(33) == GAME && stance == 1 - s); assert(tap(100) == LIE && stance == 2 && BOX.downs == 1);
        int n = 0; for (uint32_t t = 32; t + 40 < 700; t += 40, n++) assert(frame(40, n % 5 < 2) == END && stance == 2);
        was = 0; due = 0; quiet(1000);
        /* one tap: he crouches, and stays so */
        assert(tap(33) == END); wait_up(); quiet(1500); assert(stance == 1 && BOX.downs == 1 && !BOX.ups);
    }
    /* twice while he lies: to his feet in one movement, he never crouches in between, and not down again with a third and a fourth tap */
    for (late = 0; late < 3; late++) for (int same = 0; same < 2; same++) {
        int l = late; fresh(2); late = l; frames = 1 + same; mays = 0;
        frame(500, 0); assert(tap(33) == END && stance == 2 && !mays);
        quiet(50); assert(stance == 2 && tap(33) == STAND && stance == 0 && BOX.ups == 1 && BOX.whole == 1 && !BOX.downs && !BOX.kept && mays == 1);
        assert(tap(60) == END && tap(60) == END && stance == 0); due = 0; quiet(1000); assert(stance == 0);
    }
    frames = 1;
    /* a quick one: nothing changes his stance until 900 ms after the first tap */
    fresh(2); frame(33, 1); frame(16, 0); assert(frame(44, 1) == STAND); { int t = 60; for (; frame(10, 0) == END; t += 10) ; assert(t >= 890 && t <= 900); }
    /* the button is not known (no pad moved): the game's action alone makes the second tap too */
    fresh(2); button = 0; frame(33, 0); quiet(500); tap(33); assert(BOX.kept && !BOX.button && tap(100) == STAND && stance == 0 && BOX.whole == 1);
    /* no room to stand (under a car): to a crouch, as one tap does */
    fresh(2); may = 0; tap(33); assert(tap(33) == CROUCH && stance == 1 && BOX.ups == 1 && !BOX.whole); assert(tap(60) == END && stance == 1); due = 0; quiet(1000);
    /* something else gets him up while the tap is kept back: nothing is left of it, and the second tap still makes him stand */
    for (uint32_t to = 0; to < 6; to++) if (to != 2) { fresh(2); tap(33); stance = to; assert(frame(16, 0) == GAME && !BOX.kept); quiet(1500); assert(stance == to); }
    fresh(2); tap(33); stance = 1; assert(tap(33) == STAND && stance == 0 && BOX.ups == 1 && !BOX.whole);
    fresh(2); tap(33); stance = 0; assert(tap(33) == END && stance == 0 && BOX.ups == 1); quiet(1000); assert(stance == 0);
    /* he aims before the time is over: the function does not run then. Soon again: he crouches; much later: that tap is forgotten */
    fresh(2); tap(33); assert(frame(900, 0) == CROUCH && stance == 1);
    fresh(2); tap(33); assert(frame(2000, 0) == GAME && stance == 2 && !BOX.kept); quiet(1000); assert(stance == 2);
    /* the same, and the first picture after it has the button newly down: up to 1100 ms after the first tap it is the second one, later a new first one */
    for (uint32_t away = 100; away <= 24000; away += 100) {
        fresh(2); console(33, 1, 0); assert(console(60, 0, 0) == END && BOX.kept);
        int w = console(away, 1, 0); assert(away <= 1100 ? w == STAND && !stance && BOX.whole == 1 : w == GAME && stance == 2 && !BOX.kept && !BOX.ups);
        if (away > 1100) { assert(console(60, 0, 0) == END && stance == 2 && BOX.kept); assert(console(260, 0, 0) == CROUCH && stance == 1); }
    }
    /* the game forbids the button while he lies: however often it is pressed, he lies, nothing is kept and nothing counted */
    static const int bans[] = { 1, 2, 0x80, 0xFF };
    for (int b = 0; b < 4; b++) for (uint32_t gap = 60; gap <= 1500; gap += 60) {
        fresh(2); answer = bans[b]; for (int i = 0; i < 5; i++) assert(tap(gap) == GAME && stance == 2 && !BOX.kept);
        fresh(2); answer = bans[b]; for (uint32_t t = 0; t < 6000; t += 20) assert(console(20, t % (gap + 60) < 60, 0) == GAME && stance == 2 && !BOX.kept);
        assert(!BOX.ups && !BOX.whole);
        /* allowed again: the next one is a first one, and works */
        answer = 0; quiet(1000); assert(tap(33) == END && BOX.kept && stance == 2); wait_up();
    }
    /* allowed again between two taps: the second one is the first */
    fresh(2); answer = 1; tap(33); answer = 0; assert(tap(100) == END && BOX.kept && stance == 2); wait_up(); quiet(1000);
    /* it begins while a tap is kept back: that tap was allowed, so he crouches, and a second one gets him up, as when he had crouched at once */
    fresh(2); assert(tap(33) == END); answer = 1; wait_up(); quiet(1000); assert(stance == 1);
    fresh(2); assert(tap(33) == END); answer = 1; assert(tap(100) == STAND && stance == 0 && BOX.whole == 1);
    /* it begins while a tap is kept back and the function is away, and the first picture after it has another tap's action: that one is forbidden, and
       the old one is gone too. Only an action within 900 ms whose button nobody saw move is taken for a late one: then the old tap still counts */
    for (int known = 0; known < 2; known++) for (uint32_t away = 420; away <= 1080; away += 60) {
        fresh(2); button = known ? 0x20 : 0; console(33, 1, 0); assert(console(60, 0, 0) == END && console(16, 0, 0) == GAME && BOX.kept);
        int gone = !known || away + 16 >= 900; answer = 1; was = 1; assert(console(away, 0, 0) == GAME && (BOX.kept == 0) == gone);
        if (gone) quiet(1500); else console(16, 0, 0);
        assert(stance == (gone ? 2u : 1u));
    }
    answer = 0;
    /* a second tap that comes when he crouches already, up to 400 ms after the first: he stands, as before; a slower one is the game's: 401 ms from tap to tap */
    for (uint32_t gap = 200; gap <= 400; gap++) {
        fresh(2); assert(frame(33, 1) == END); frame(16, 0); for (uint32_t t = 16; t + 5 < gap; t += 5) frame(5, 0);
        uint32_t w = stance; assert(frame(gap - 16 - (gap - 17) / 5 * 5, 1) == STAND && stance == 0 && BOX.ups == 1 && BOX.whole == (w == 2)); assert(w == (gap < 250 ? 2u : 1u) || gap - 250 < 5);
    }
    fresh(2); frame(33, 1); frame(16, 0); frame(240, 0); assert(stance == 1); assert(frame(145, 1) == GAME && stance == 0 && !BOX.ups);
    fresh(0); frame(33, 1); frame(16, 0); assert(frame(385, 1) == GAME && stance == 0 && !BOX.downs);
    fresh(0); frame(33, 1); frame(16, 0); assert(frame(384, 1) == LIE && stance == 2);
    /* he may not crouch here (his flat), or the button means something else (a menu, a dodge, Circle in Classic): nothing, however often it is tapped */
    for (uint32_t s = 0; s < 6; s++) for (no_crouch = 0; no_crouch < 2; no_crouch++) {
        uint32_t n = no_crouch; fresh(s); no_crouch = n; here = 0;
        if (s == 2 && !no_crouch) { may = 0; for (int i = 0; i < 12; i++) { tap(80); assert(stance == 2); } continue; }   /* lying, no room at all: he stays */
        for (int i = 0; i < 12; i++) assert(tap(80) == GAME && stance == s);
        assert(!BOX.downs && !BOX.ups);
    }
    /* the first tap did nothing, only the next ones do: the first of those does not count as the second */
    fresh(0); here = 0; tap(33); here = 1; assert(tap(100) == GAME && stance == 1 && tap(100) == LIE);
    /* something else before or now (swimming, ...): never */
    for (uint32_t s = 3; s < 6; s++) for (uint32_t to = 0; to < 6; to++) { fresh(s); tap(33); stance = to; assert(tap(100) == GAME); fresh(to); here = 0; tap(33); stance = s; assert(tap(100) == GAME); }
    /* he moves too fast: the game decides, he does not lie, and the next try works */
    fresh(0); still = 0; tap(33); assert(tap(100) == LIE && stance == 0); quiet(1000); still = 1; tap(33); assert(tap(100) == LIE && stance == 2);
    /* the action in the list for a second frame is one tap too */
    fresh(0); frames = 2; assert(tap(33) == GAME && stance == 1); quiet(500); assert(stance == 1 && tap(33) == GAME && stance == 0); assert(tap(100) == LIE && BOX.downs == 1); frames = 1;
    /* a held button is one tap, also over the end of the 700 ms */
    fresh(0); for (int i = 0; i < 60; i++) assert(frame(33, 1) == GAME); assert(stance == 1 && !BOX.downs);
    fresh(0); tap(33); tap(100); for (int i = 0; i < 60; i++) frame(33, 1); assert(stance == 2 && BOX.downs == 1);
    /* the clock's first moments and its wrap */
    fresh(0); U32(PR_CLOCK) = 0; assert(frame(0, 0) == GAME); tap(33); assert(tap(100) == LIE); quiet(1000);
    fresh(0); BOX.until = 0xF0000000u; U32(PR_CLOCK) = 0xFFFFFF60u; tap(33); assert(tap(100) == LIE && stance == 2); int n = 0; while (frame(25, 0) == END) n++; assert(n == 29 && U32(PR_CLOCK) < 1000); quiet(1000);
    /* the console's game, 25 and 40 pictures a second and 60: taps 150 to 400 ms apart, each button held 60 to 120 ms, every scheme, every pad,
       other buttons held or let go in between, from standing, crouching and lying: down (or up) with the second press, and he stays */
    static const uint32_t crouches[] = { 0x20, 0x200, 0x400, 0x4000, 0x100 };
    for (int b = 0; b < 5; b++) for (uint32_t from = 0; from < 3; from++) for (uint32_t gap = 150; gap <= 400; gap += 50) for (uint32_t hold = 60; hold <= 120; hold += 30)
        for (uint32_t ms = 16; ms <= 40; ms += 8) for (int l = 0; l < 3; l++) for (uint32_t more = 0; more < 3; more++) for (uint32_t pad = 0; pad < 4; pad += 3) {
            fresh(from); button = crouches[b]; late = l; pad_at = pad * 0x5C0; uint32_t when = 0;
            for (uint32_t t = 0; t < 300; t += ms) console(ms, 0, more == 1 ? 0x100001 : 0);
            for (uint32_t t = 0; t < 2500; t += ms) {
                int w = console(ms, t < hold || (t >= gap && t < gap + hold), more == 1 ? 0x100001 : more == 2 && t > 100 && t < 130 + gap / 2 ? 1 : 0);
                if (w == LIE || w == STAND) { assert(!when); when = t; assert(t >= gap && t < gap + 3 * ms); }
            }
            assert(when && stance == (from == 2 ? 0u : 2u) && BOX.downs == (from != 2) && BOX.ups == (from == 2) && BOX.button == crouches[b]);
            assert(BOX.whole == (from == 2 && gap - hold < 250) || (from == 2 && gap - hold - 250 + ms < 3 * ms));   /* the first tap counts from the button let go */
        }
    /* the second press held long: down (or up) with the press, and he stays when it is let go; one more tap after it is the game's again */
    for (uint32_t from = 0; from < 3; from++) for (uint32_t hold = 100; hold <= 3000; hold += 100) for (uint32_t ms = 16; ms <= 40; ms += 8) for (int l = 0; l < 3; l++) {
        fresh(from); late = l; uint32_t end = 250 + hold;
        for (uint32_t t = 0; t < end + 1500; t += ms) console(ms, t < 80 || (t >= 250 && t < end), t % 700 < 100 ? 0x100001 : 0);
        assert(stance == (from == 2 ? 0u : 2u) && BOX.downs == (from != 2) && BOX.ups == (from == 2) && BOX.button == 0x20);
        for (uint32_t t = 0; t < 1500; t += ms) { int w = console(ms, t < 80, 0); assert(w == GAME || (from != 2 && (w == END || w == CROUCH))); }
        assert(stance == 1);
    }
    /* two and three slow taps from standing with another button tapped all the time: the game's late second action teaches nothing and is no tap */
    for (uint32_t gap = 480; gap <= 760; gap += 20) for (uint32_t taps = 2; taps <= 3; taps++) for (uint32_t other = 0; other <= 240; other += 20) for (uint32_t at0 = 0; at0 < other + 20; at0 += 20)
        for (uint32_t ms = 16; ms <= 32; ms += 8) {
            fresh(0); late = (int)ms / 8 - 2; for (uint32_t t = 0; t < 1500; t += ms) console(ms, t < 60, 0);
            for (uint32_t t = 0; t < 1500; t += ms) console(ms, t < 60, 0);
            assert(!stance && BOX.button == 0x20);
            for (uint32_t t = 0; t < 4000; t += ms) assert(console(ms, t % gap < 60 && t / gap < taps, t > 200 && other && (t + at0) % other < 60 ? 0x4000 : 0) == GAME);
            assert(stance == (taps & 1) && !BOX.downs && !BOX.ups && BOX.button == 0x20);
        }
    /* another control scheme: the first crouch with it teaches the new button, a double tap works at once */
    fresh(0); for (uint32_t t = 0; t < 1500; t += 25) console(25, t < 75, 0);
    button = 0x200; for (uint32_t t = 0; t < 2500; t += 25) console(25, t < 75 || (t >= 200 && t < 275), 0);
    assert(stance == 2 && BOX.downs == 1 && BOX.button == 0x200);
    /* one tap, short or long; two that are slow; another button second: the game's */
    for (uint32_t from = 0; from < 3; from++) for (uint32_t hold = 40; hold < 1500; hold += 200) {
        #define GAMES(w) (w == GAME || (from == 2 && (w == END || w == CROUCH)))
        int w; fresh(from); for (uint32_t t = 0; t < 4000; t += 25) { w = console(25, t < hold, 1); assert(GAMES(w)); } assert(stance == (from == 1 ? 0u : 1u) && !BOX.downs && !BOX.ups);
        fresh(from); for (uint32_t t = 0; t < 4000; t += 25) { w = console(25, t < 75 || (t >= 575 + hold && t < 650 + hold), 0); assert(GAMES(w)); } assert(!BOX.downs && !BOX.ups && stance == (from == 1 ? 1u : 0u));
        fresh(from); for (uint32_t t = 0; t < 4000; t += 25) { w = console(25, t < 75, t >= 200 && t < 275 ? 0x4000 : 0); assert(GAMES(w)); } assert(!BOX.downs && !BOX.ups);
    }
    /* where he may not crouch: nothing, however often */
    fresh(0); here = 0; for (uint32_t t = 0; t < 6000; t += 25) assert(console(25, t % 200 < 75, 0) == GAME); assert(stance == 0 && !BOX.downs);
    /* first person and lying do not go together. Switched on while he lies he crouches in that frame, whatever else happens in it, and stays so;
       in third person again he can lie down as ever */
    for (int press = 0; press < 2; press++) for (int l = 0; l < 2; l++) for (int soon = 0; soon < 2; soon++) {
        first_person(0); fresh(0); tap(33); assert(tap(100) == LIE && stance == 2); if (!soon) quiet(1000);
        first_person(1); late = l; assert(frame(16, press) == CROUCH && stance == 1); due = 0;
        for (uint32_t t = 0; t < 1500; t += 25) { int w = frame(25, 0); assert((w == GAME || w == END) && stance == 1); }
        first_person(0); late = 0; assert(tap(33) == GAME && stance == 0 && tap(100) == LIE && stance == 2);
    }
    /* two taps while it is on are two of the game's, from standing and crouching, with the console's timing too */
    first_person(1); int lay = 0;
    for (uint32_t s = 0; s < 2; s++) { fresh(s); assert(tap(33) == GAME && stance == 1 - s && tap(100) == GAME && stance == s); quiet(1000); assert(!BOX.downs && !BOX.ups); }
    for (uint32_t from = 0; from < 2; from++) for (uint32_t gap = 150; gap <= 400; gap += 50) { fresh(from); for (uint32_t t = 0; t < 2500; t += 25) { int w = console(25, t < 75 || (t >= gap && t < gap + 75), 0); lay |= w != GAME || stance == 2; } assert(!lay && stance == from); }
    /* no other stance of his is touched; no list of views, or the view is not in it: not first person */
    for (uint32_t s = 0; s < 6; s++) if (s != 2) { fresh(s); for (int i = 0; i < 40; i++) assert(frame(25, 0) == GAME && stance == s); }
    for (int bad = 0; bad < 4; bad++) {
        first_person(1); fresh(2); if (!bad) U32(FOV_REG_CNT) = 0; if (bad == 1) *(void **)at(FOV_REG_TBL) = NULL; if (bad == 2) *(uint32_t *)VIEW_AT = 1; if (bad == 3) *(void **)(VIEW_AT + 8) = NULL;
        quiet(500); assert(stance == 2);
    }
    first_person(0);
    /* off while he lies: the game's own crouch still gets him up; on again: as new */
    fresh(0); tap(33); tap(100); assert(stance == 2 && !prr_set(0)); uint32_t calls = BOX.calls;
    assert(tap(30) == GAME && stance == 1 && tap(100) == GAME && stance == 0 && BOX.calls == calls);
    assert(!prr_set(1)); quiet(1000); tap(33); assert(tap(100) == LIE && stance == 2);

    /* the log's numbers: only with the option on, the block there and readable */
    reads = 0; pr_tick(); g_on[0] = 1; g_own = 0; pr_tick(); assert(!reads && prr_get() == -1); g_own = 1;
    dead = 1; pr_tick(); assert(!text[0]); dead = 0;
    pr_tick(); assert(ran == BOX.calls && !strcmp(text, "double tap: down 2, up 0 (0 whole); aiming lying: 0 frames, poses 0 the game's, 0 ours, 0 none (00000000); last lifted for: never (00000000)"));
    AIM_BOX = (struct pr_aim){ 7, 5, 1, 2, 3, 0x72b3ff4 }; pr_tick(); assert(strstr(text, "7 frames, poses 3 the game's, 5 ours, 1 none (072b3ff4); last lifted for: a scope (00000002)"));
    /* the longest line that is likely fits the log's notes to its end */
    struct pr_box keep = BOX; BOX.downs = BOX.ups = BOX.whole = 9999;
    for (uint32_t w = 0; w < 5; w++) { AIM_BOX = (struct pr_aim){ 99999999, 999999, 999999, w, 999999, 0xFFFFFFFF }; pr_tick(); assert(text_n < (int)sizeof text && text[text_n - 1] == ')'); }
    BOX = keep;
    /* the button crouch is on: said once, and again when the player changes his control scheme */
    pr_tick(); assert(lines == 1 && !strcmp(said, "Prone: crouch is on Circle (held 00000020)"));
    button = 0x200; tap(1000); pr_tick(); pr_tick(); assert(lines == 2 && !strcmp(said, "Prone: crouch is on L3 (held 00000200)"));
    puts("Prone tests passed");
    return 0;
}
