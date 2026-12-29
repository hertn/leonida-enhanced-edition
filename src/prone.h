/* Prone row: the payload's side of asm/prone.asm and asm/prone_aim.asm. Included by vipatch.c. */
#ifndef LEONIDA_PRONE_H
#define LEONIDA_PRONE_H

#define PR_BOX 0xE81D340u
struct pr_box { uint32_t done, first, from, until, calls, downs, ups, button, held, moved, when, again, last, kept, whole; };   /* asm/prone.asm */
_Static_assert(sizeof(struct pr_box) == 0x3C && offsetof(struct pr_box, calls) == 0x10, "layout of asm/prone.asm");
#define PR_AIM 0xE81D300u
struct pr_aim { uint32_t let, asked, empty, why, own, who; };                      /* asm/prone_aim.asm */
_Static_assert(sizeof(struct pr_aim) == 0x18, "layout of asm/prone_aim.asm");

/* Switched off while he lies: the game's own crouch gets him up, it needs none of our code for that. */
static int prr_get(void) { return g_own ? live_get("Prone") : -1; }
static int prr_set(int v) { return live_set("Prone", v); }
/* The button the game took for "crouch": it depends on the player's control scheme. */
static const char *pr_button(uint32_t b) { return b == 0x20 ? "Circle" : b == 0x200 ? "L3" : b == 0x400 ? "R3" : "another button"; }
/* Why he had to get up to a crouch when he aimed the last time. */
static const char *pr_why(uint32_t w) {
    return w == 1 ? "first person" : w == 2 ? "a scope" : w == 3 ? "nothing in his hands" : w ? "another weapon" : "never";
}
/* Once a second: how often it ran, and the button when it is another one, for the log. Reads only. */
static void pr_tick(void) {
    int i = cfg_index("Prone");
    struct pr_box b; struct pr_aim a;
    if (!g_own || i < 0 || !g_on[i] || phys_rw(g_base + PR_BOX, &b, sizeof b, 0) || phys_rw(g_base + PR_AIM, &a, sizeof a, 0)) return;
    static const char *button = "";
    if (b.button && strcmp(button, pr_button(b.button))) { button = pr_button(b.button); lg("Prone: crouch is on %s (held %08x)", button, b.button); }
    check_ran("Prone", b.calls);
    check_value("Prone", CHECK_OK, "double tap: %u times to lie down, %u times to get up (%u in one movement); aiming lying: %u frames, poses %u the game's, %u ours, %u none (%08x); last lifted for: %s (%08x)",
                b.downs, b.ups, b.whole, a.let, a.own, a.asked, a.empty, a.who, pr_why(a.why), a.why);
}
#endif
