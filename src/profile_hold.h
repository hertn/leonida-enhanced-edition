/* Lock Criminal Profile row: the payload's side of asm/profile_hold.asm. The score itself is in the log for everybody (look.h score_tick).
   Included by vipatch.c. */
#ifndef LEONIDA_PROFILE_HOLD_H
#define LEONIDA_PROFILE_HOLD_H

#define PH_BOX 0xE81B9E0u
struct ph_box { uint32_t events, held; float last; uint32_t passed, trophy; };   /* asm/profile_hold.asm */
_Static_assert(sizeof(struct ph_box) == 0x14 && offsetof(struct ph_box, trophy) == 16, "layout of asm/profile_hold.asm");

static int phr_get(void) { return g_own ? live_get("Lock criminal profile") : -1; }
static int phr_set(int v) { return live_set("Lock criminal profile", v); }
/* Once a second in the game. Reads only. */
static void ph_tick(void) {
    int i = cfg_index("Lock criminal profile");
    struct ph_box b;
    if (!g_play_s || i < 0 || !g_on[i]) return;
    if (phr_get() != 1 || phys_rw(g_base + PH_BOX, &b, sizeof b, 0)) { check_none("Lock criminal profile"); return; }   /* its code is not in: no "ok" from here */
    check_value("Lock criminal profile", CHECK_OK, "%u of %u changes held back, the last one %.1f points; %u let through for the story, %u counted for the trophy",
                b.held, b.events, (double)b.last, b.passed, b.trophy);
}
#endif
