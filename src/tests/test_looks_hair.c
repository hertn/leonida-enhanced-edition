/* needs: HAS_WORLD */
/* asm/looks_hair.asm run as the game runs it: its own call, a made-up job, and what the lookup behind it gets, for each choice of hair and beard. Every list ends at a page nobody may
   read. The game's whole dressing step was run with it outside of these tests (both versions, real piece file). */
#define _GNU_SOURCE
#include <assert.h>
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
#define BOX 0xE81E200u
#define HAIR 0x864B03AEu
#define BEARD 0x44D2709Fu
#define USUAL 0x44E21C90u
#define SLOTS 24
#define JASON 0x1FFA54DCu
#define LUCIA 0x144E6EE3u
struct piece { uint32_t number, a, form, kind, b, c; };
struct slot { uint64_t hair[4], beard[4]; uint32_t colour, skin[2], tint; };
struct box { struct { uint16_t hair, beard; } sel[2]; uint32_t done, brows; struct slot slot[SLOTS]; uint32_t dyed, none; };

static uint8_t *B; static uint64_t asked[2]; static int finds;
static void *find(uint64_t list, uint64_t number) { assert(!((uintptr_t)__builtin_frame_address(0) & 15)); asked[0] = list; asked[1] = number; finds++; return (void *)0x1234; }
static uint64_t kept[7];
__asm__(".text\nstep: push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15; push %r9; push %r9;\n"   /* site, job, piece, result, list, kept */
        "mov %rdi,%rax; mov %rsi,%r11; mov %rcx,%r15; mov %r8,%rdi; mov (%rdx),%esi;\n"
        "mov $0x1111,%ebx; mov $0x2222,%ebp; mov $0x3333,%r12d; mov $0x4444,%r13d; mov $0x5555,%r14d; call *%rax;\n"
        "pop %r9; pop %r9; mov %rbx,(%r9); mov %rbp,8(%r9); mov %r12,16(%r9); mov %r13,24(%r9); mov %r14,32(%r9); mov %r15,40(%r9); mov %rax,48(%r9);\n"
        "pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
void step(void *site, void *job, const void *piece, void *result, uint64_t list, uint64_t *kept);
static void put(uint32_t rva, const char *h, uint32_t n) { for (uint32_t i = 0; i < n; i++) { unsigned v; assert(sscanf(h + 2 * i, "%2x", &v) == 1); B[rva + i] = (uint8_t)v; } }

static uint8_t *g_edge[2];                 /* two rooms, each with a forbidden page behind it */
static void *room(int i, size_t n) { return g_edge[i] - n; }
static uint8_t job[0x400], was_job[sizeof job], res[0x80];
static struct box *box;
static uint64_t num(int slot, int i) { return (uint64_t)slot << 32 | 0xA000u | (uint32_t)i; }
static void slots(void) { memset(box, 0, sizeof *box); for (int s = 1; s <= SLOTS; s++) { for (int i = 0; i < 4; i++) { box->slot[s - 1].hair[i] = num(s, i); box->slot[s - 1].beard[i] = num(s, 4 + i); } box->slot[s - 1].colour = 0xC0000u + (uint32_t)s; for (int i = 0; i < 2; i++) box->slot[s - 1].skin[i] = 0xD0000u + (uint32_t)(i * 256 + s); box->slot[s - 1].tint = 0xE0000u + (uint32_t)s; } }
/* one result: which slot's numbers it has now (+ 100 = the beard's), 0 = nothing was put in */
static int run(struct piece *p, uint32_t n, uint32_t at, uint32_t *lines, uint32_t nlines) {
    memset(job, 0xEE, sizeof job); memset(res, 0, sizeof res); finds = 0;
    memcpy(job + 0x114, &n, 4); memcpy(job + 0x118, &p, 8); memcpy(job + 0x2AC, &nlines, 4); memcpy(job + 0x2B0, &lines, 8); memcpy(was_job, job, sizeof job);
    uint32_t done = box->done; struct piece one = p ? p[at] : (struct piece){ 7, 0, USUAL, HAIR, 0, 0 }, before = one;
    step(B + LH_SITE, job, &one, res, 0x99, kept);
    assert(finds == 1 && asked[0] == 0x99 && (uint32_t)asked[1] == one.number && kept[6] == 0x1234 && !memcmp(job, was_job, sizeof job) && !memcmp(&one, &before, sizeof one));
    assert(kept[0] == 0x1111 && kept[1] == 0x2222 && kept[2] == 0x3333 && kept[3] == 0x4444 && kept[4] == 0x5555 && kept[5] == (uintptr_t)res);
    uint64_t v[16]; memcpy(v, res, sizeof v);
    for (int i = 0; i < 16; i++) if (i < 2 || i > 5) assert(!v[i]);
    int s = (int)(v[2] >> 32), k = (int)(v[2] & 7);
    for (int i = 0; i < 4; i++) assert(v[2 + i] == (s ? num(s, k + i) : 0));
    assert(box->done == done + !!s);
    return s + (k ? 100 : 0);
}
/* the second call: the game's function files 15 entries of the record, the third is the picture on the skin. What stands there when it is done */
#define OWN 0x342187C9u
static struct { uint32_t room, count; struct { uint32_t key, pad; uint32_t *to; } e[15]; } list; static uint32_t answer[15], before[15];
static void entries(void *l, uint64_t lead, uint64_t record) { assert(!((uintptr_t)__builtin_frame_address(0) & 15) && l == &list && lead == 0x77 && record == 0x88); for (int i = 0; i < 15; i++) *list.e[i].to = before[i]; finds++;
    __asm__ volatile("mov $-1,%%rcx; mov %%rcx,%%rdx; mov %%rcx,%%r8; mov %%rcx,%%r9; mov %%rcx,%%r10; mov %%rcx,%%r11" ::: "rcx", "rdx", "r8", "r9", "r10", "r11"); }
__asm__(".text\nskin: push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15; push %rcx; push %rcx;\n"      /* site, frame, list, kept */
        "mov %rdi,%rax; mov %rsi,%rbx; mov %rdx,%rdi; mov $0x77,%esi; mov $0x88,%edx; mov $0x2222,%ebp; mov $0x3333,%r12d; mov $0x4444,%r13d; mov $0x5555,%r14d; mov $0x6666,%r15d; call *%rax;\n"
        "pop %r9; pop %r9; mov %rbx,(%r9); mov %rbp,8(%r9); mov %r12,16(%r9); mov %r13,24(%r9); mov %r14,32(%r9); mov %r15,40(%r9);\n"
        "pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
void skin(void *site, void *frame, void *list, uint64_t *kept);
static uint32_t tint;                     /* what the entry before it says after paint(): 0 = the game's own answer */
static uint32_t paint(struct piece *p, uint32_t n, uint32_t kind, uint32_t form) {
    static const uint32_t KEYS[15] = { 0x3938F375, 0xF7B14EB8, 0x023E5A2F, 0x19467D10, 0x03B751F2, 0xB68B3797, 0xD03B6AF7, 0x81E331B5, 0x1C114E61, 0x4BFD27DD, 0xFCB53480, 0xEFE31ADC, 0x2138FD87, 0x2CD31B46, 0x8617A3CF };
    memset(job, 0xEE, sizeof job); memset(res, 0xEE, sizeof res); memcpy(job + 0x114, &n, 4); memcpy(job + 0x118, &p, 8); memcpy(res + 0x3C, &form, 4); memcpy(res + 0x54, &kind, 4);
    uint8_t was[sizeof res]; memcpy(was, res, sizeof was); memcpy(was_job, job, sizeof job);
    list.room = 32; list.count = 15; for (int i = 0; i < 15; i++) { list.e[i].key = KEYS[i]; list.e[i].to = &answer[i]; before[i] = i == 2 ? OWN : 0x1000u + (uint32_t)i; }
    void *frame[4] = { job, (void *)0x5, res, (void *)0x6 }; uint32_t done = box->done; finds = 0;
    skin(B + LH_SKIN, frame, &list, kept);
    assert(finds == 1 && kept[0] == (uintptr_t)frame && kept[1] == 0x2222 && kept[2] == 0x3333 && kept[3] == 0x4444 && kept[4] == 0x5555 && kept[5] == 0x6666);
    assert(!memcmp(was, res, sizeof was) && !memcmp(was_job, job, sizeof job) && box->done == done && frame[0] == job && frame[2] == res);
    for (int i = 0; i < 15; i++) assert(i == 1 || i == 2 || answer[i] == before[i]);
    tint = answer[1] == before[1] ? 0 : answer[1];
    return answer[2];
}
static struct piece P(uint32_t number, uint32_t kind, uint32_t form) { return (struct piece){ number, 0, form, kind, 0, 0 }; }

int main(void) {
    B = mmap(NULL, 0xE820000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); assert(B != MAP_FAILED);
    for (int i = 0; i < 2; i++) { uint8_t *m = mmap(NULL, 0x4000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); assert(m != MAP_FAILED && !mprotect(m + 0x3000, 0x1000, PROT_NONE)); g_edge[i] = m + 0x3000; }
    for (int i = 0; i < N_LINES(gLH); i++) put(gLH[i].rva, gLH[i].new_, gLH[i].n);
    assert(gLH[1].rva == LH_SITE && gLH[2].rva == LH_SKIN && gLH[0].n <= 0x280 && gLH[0].rva + 0x280 == BOX);
    B[LH_SITE + 5] = B[LH_SKIN + 5] = 0xC3;
    uint8_t to[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 }; void *f = (void *)find; memcpy(to + 2, &f, 8); memcpy(B + LH_FIND, to, 12); f = (void *)entries; memcpy(to + 2, &f, 8); memcpy(B + LH_ENTRIES, to, 12);
    box = (struct box *)(B + BOX); slots();

    enum { N = 6, CUT = 2, STUBBLE = 3, CLOTHES = 4 }; const uint32_t HIDDEN = 0x612D31EA, HAT = 0x93BE327E, OWN_H = 0x111, OWN_B = 0x222;
    struct piece *p = room(0, N * sizeof *p); uint32_t *c = room(1, 6 * 4);
#define FILL(head) do { p[0] = P(1, 0x1D4C528A, USUAL); p[1] = P(2, 0xD7C6BADD, USUAL); p[CUT] = P(0xA187DEC1, HAIR, USUAL); p[STUBBLE] = P(0x6CE0DDAA, BEARD, USUAL); p[CLOTHES] = P(3, 0xB7174333, USUAL); p[5] = P(head, 0x378AD10C, USUAL); } while (0)
#define LINES3() do { c[0] = 5; c[1] = 6; c[2] = HAIR; c[3] = OWN_H; c[4] = BEARD; c[5] = OWN_B; } while (0)
#define CHOOSE(who, h, b) do { box->sel[who].hair = (uint16_t)(h); box->sel[who].beard = (uint16_t)(b); } while (0)
    /* every head, every choice of hair with every one of beard, the other player with something else chosen: one never brings the other along */
    static const uint32_t HEADS[] = { JASON, LUCIA, 0xA4EE28A8u, 0x32711341u, 0x4242u }; static const int WHO[] = { 0, 1, 1, -1, -1 };   /* Jason's other head is not his look's */
    for (int h = 0; h < 5; h++) for (uint32_t s = 0; s < SLOTS + 4; s++) for (uint32_t t = 0; t < SLOTS + 4; t++) for (uint32_t o = 0; o < SLOTS + 4; o += SLOTS + 3) {
        FILL(HEADS[h]); LINES3(); int who = WHO[h]; CHOOSE(0, s, t); CHOOSE(1, s, t); if (who >= 0) CHOOSE(!who, o, SLOTS + 3 - o);
        const int hair = who >= 0 && s <= SLOTS ? (int)s : 0, beard = who >= 0 && t <= SLOTS ? (int)t : 0; const uint32_t colour = hair ? 0xC0000u + s : OWN_H;
        assert(run(p, N, CLOTHES, c, 6) == 0 && c[3] == colour && c[5] == OWN_B);      /* the hair's colour is there with the first result, whatever piece it is */
        LINES3(); assert(run(p, N, CUT, c, 6) == hair && c[3] == colour && c[5] == OWN_B);
        LINES3(); assert(run(p, N, STUBBLE, c, 6) == (beard ? beard + 100 : 0) && c[3] == colour && c[5] == (beard ? 0 : OWN_B));   /* 0: the colour of the beard's model */
        assert(c[0] == 5 && c[1] == 6 && c[2] == HAIR && c[4] == BEARD);
        LINES3(); p[CUT].form = p[STUBBLE].form = HIDDEN; assert(!run(p, N, CUT, c, 6) && !run(p, N, STUBBLE, c, 6) && c[5] == (beard ? 0 : OWN_B));
        LINES3(); p[CUT].form = p[STUBBLE].form = HAT; assert(!run(p, N, CUT, c, 6) && !run(p, N, STUBBLE, c, 6) && c[5] == OWN_B);           /* the player's own, in its colour */
        for (int k = 0; k < 2; k++) {              /* the picture on the skin: also for a hidden cut, not for the player's own under a hat */
            const uint32_t kind = k ? BEARD : HAIR, slot = (uint32_t)(k ? beard : hair), theirs = slot ? 0xD0000u + (uint32_t)(k * 256) + slot : OWN, its = k && slot ? 0xE0000u + slot : 0;
            assert(paint(p, N, kind, USUAL) == theirs && tint == its); assert(paint(p, N, kind, HIDDEN) == theirs && tint == its); assert(paint(p, N, kind, HAT) == OWN && !tint);
        }
        assert(paint(p, N, 0x378AD10C, USUAL) == OWN && !tint && paint(p, N, 0, 0) == OWN && !tint);
    }
    /* Lucia's brows: with her hair, in her line alone; 0 = her own. A dyed beard gets its colour into the line it has, painted or not, and never takes the lashes' */
    { const uint32_t BROWS = 0x7C50AD43, LASH = 0x83A664E7;
      for (int who = 0; who < 2; who++) for (uint32_t its = 0; its < 2; its++) for (uint32_t s = 0; s <= SLOTS / 2; s++) {
        FILL(who ? LUCIA : JASON); LINES3(); c[0] = BROWS; box->brows = its * 0xB0BBu; CHOOSE(0, s, 0); CHOOSE(1, s ? SLOTS / 2 + s : 0, 0); run(p, N, CLOTHES, c, 6);
        assert(c[0] == BROWS && c[1] == (who && its && s ? 0xB0BBu : 6) && c[5] == OWN_B && c[3] == (s ? 0xC0000u + s + (who ? SLOTS / 2 : 0) : OWN_H)); }
      box->brows = 0;
      for (uint32_t t = 1; t <= SLOTS; t++) { FILL(JASON); CHOOSE(0, 0, t); box->dyed = 1u << t;
        LINES3(); c[0] = LASH; assert(run(p, N, STUBBLE, c, 6) == (int)t + 100 && c[5] == 0xE0000u + t && c[0] == LASH && c[1] == 6);
        LINES3(); c[4] = LASH; assert(run(p, N, STUBBLE, c, 6) == (int)t + 100 && c[4] == LASH && c[5] == OWN_B);
        LINES3(); box->dyed = ~(1u << t); assert(run(p, N, STUBBLE, c, 6) == (int)t + 100 && !c[5]); }
      box->dyed = 0; }
    /* numbers no payload writes, slots nobody has written, no beard */
    FILL(JASON); LINES3();
    static const uint16_t WILD[] = { SLOTS + 1, 0x7FFF, 0x8000, 0xFFFF };
    for (int i = 0; i < 4; i++) { CHOOSE(0, WILD[i], WILD[i]); CHOOSE(1, WILD[i], WILD[i]); assert(!run(p, N, CUT, c, 6) && !run(p, N, STUBBLE, c, 6) && c[3] == OWN_H && c[5] == OWN_B); }
    CHOOSE(0, 4, 4); memset(&box->slot[3], 0, sizeof box->slot[3]); assert(!run(p, N, CUT, c, 6) && !run(p, N, STUBBLE, c, 6) && c[3] == OWN_H && c[5] == OWN_B && paint(p, N, HAIR, USUAL) == OWN && paint(p, N, BEARD, USUAL) == OWN);
    slots(); CHOOSE(0, 3, 5);
    /* lists that are not as they should be: the game's own way, and nothing behind their end is read */
    assert(!run(p, 0, CUT, c, 6) && !run(p, 256, CUT, c, 6) && !run(p, 0xFFFFFFFF, CUT, c, 6) && !run(NULL, N, 0, c, 6) && c[3] == OWN_H);
    assert(run(p, N, CUT, NULL, 6) == 3 && run(p, N, CUT, c, 0) == 3 && run(p, N, CUT, c, 511) == 3 && run(p, N, CUT, c, 0xFFFFFFFE) == 3 && c[3] == OWN_H);
    assert(run(p, N, STUBBLE, NULL, 6) == 105 && run(p, N, STUBBLE, c, 4) == 105 && c[5] == OWN_B); LINES3();    /* no line for the beard */
    assert(paint(p, 0, HAIR, USUAL) == OWN && paint(p, 256, HAIR, USUAL) == OWN && paint(NULL, N, HAIR, USUAL) == OWN);
    box->slot[4].skin[1] = box->slot[4].tint = 0; assert(!paint(p, N, BEARD, USUAL) && !answer[1]);   /* clean-shaven */
    /* a beard with a colour of its own that paints nothing: its name goes into the player's line for the beard, or the line of the lashes is made that line; the picture stays away */
    slots(); box->slot[7].skin[1] = 0; const uint32_t LASHES = 0x83A664E7, THEIRS = 0xE0008; CHOOSE(0, 3, 8); FILL(JASON);
    LINES3(); assert(run(p, N, STUBBLE, c, 6) == 108 && c[4] == BEARD && c[5] == THEIRS && c[0] == 5 && c[1] == 6 && c[3] == 0xC0003); assert(!paint(p, N, BEARD, USUAL) && !paint(p, N, BEARD, HIDDEN));
    LINES3(); c[0] = LASHES; assert(run(p, N, STUBBLE, c, 6) == 108 && c[0] == LASHES && c[1] == 6 && c[5] == THEIRS);      /* he has both: the lashes keep theirs */
    for (int again = 0; again < 2; again++) { if (!again) { LINES3(); c[4] = LASHES; } assert(run(p, N, STUBBLE, c, 6) == 108 && c[4] == BEARD && c[5] == THEIRS && c[0] == 5 && c[1] == 6 && c[2] == HAIR); }
    LINES3(); c[4] = 7; assert(run(p, N, STUBBLE, c, 6) == 108 && c[4] == 7 && c[5] == OWN_B); assert(run(p, N, STUBBLE, NULL, 6) == 108 && run(p, N, STUBBLE, c, 0) == 108 && run(p, N, STUBBLE, c, 511) == 108 && c[4] == 7);   /* neither */
    LINES3(); c[4] = LASHES; assert(run(p, N, CUT, c, 6) == 3 && c[4] == LASHES && c[5] == OWN_B); p[STUBBLE].form = HAT; assert(!run(p, N, STUBBLE, c, 6) && c[4] == LASHES && c[5] == OWN_B); p[STUBBLE].form = HIDDEN; assert(!run(p, N, STUBBLE, c, 6) && c[4] == BEARD && c[5] == THEIRS);
    CHOOSE(0, 3, 5); LINES3(); c[4] = LASHES; p[STUBBLE].form = USUAL; assert(run(p, N, STUBBLE, c, 6) == 105 && c[4] == LASHES && c[5] == OWN_B);      /* all others: the lashes stay */
    LINES3(); c[2] = 9; assert(run(p, N, CUT, c, 6) == 3 && c[3] == OWN_H && run(p, N, CUT, c, 5) == 3 && c[5] == OWN_B);
    uint32_t *line = room(1, 510 * 4); memset(line, 0, 510 * 4); line[0] = HAIR; assert(run(p, N, CUT, line, 510) == 3 && line[1] == 0xC0003);
    struct piece *most = room(0, 255 * sizeof *most); memset(most, 0, 255 * sizeof *most); most[254] = P(JASON, 0, USUAL); most[0] = P(5, HAIR, USUAL); assert(run(most, 255, 0, line, 2) == 3);
    most[254].number = 6; assert(!run(most, 255, 0, line, 2));
    puts("The looks' own hair tests passed");
    return 0;
}
