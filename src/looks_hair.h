/* The hair, beard and their colours of Jason's Look and Lucia's Look and of the three rows for hair and beard alone: the payload's side of
   asm/looks_hair.asm. Included by faces.h.
   A cut in a save is a piece number many people wear, so its record stays as it is. The hook gives the numbers of the drawing to Jason or Lucia
   alone, when the game dresses them. The save and the clothes keep their own piece numbers: with the rows off the next load or change of clothes
   brings their own hair back. A cut also paints short hair on the skin; that picture goes with it. Who wears no beard piece gets none, there is
   nothing to draw it for; a shaven Jason may wear one that draws nothing, and then he gets it. */
#ifndef LEONIDA_LOOKS_HAIR_H
#define LEONIDA_LOOKS_HAIR_H

#define LH_BOX   0xE81E200u
#define LH_EACH  12                        /* slots for each of the two */
struct lh_slot { uint64_t of[LH_PARTS][4]; uint32_t colour, skin[LH_PARTS], tint; };      /* model, picture, relief, material; the hair's colour; on the skin, and the beard's colour there */
struct lh_box { uint16_t sel[FACE_PLAYERS][LH_PARTS]; uint32_t done, brows; struct lh_slot slot[FACE_PLAYERS * LH_EACH]; uint32_t dyed, none; };   /* asm/looks_hair.asm. brows: the colour of Lucia's, 0 = her own; dyed: a bit for each slot, from 1 on: the beard has the colour `tint` too */
_Static_assert(sizeof(struct lh_slot) == 0x50 && offsetof(struct lh_box, slot) == 0x10 && offsetof(struct lh_box, dyed) == 0x790 && sizeof(struct lh_box) == 0x798, "layout of asm/looks_hair.asm");
_Static_assert(FACE_N(JASON_SETS) - 1 <= LH_EACH && FACE_N(LUCIA_SETS) - 1 <= LH_EACH, "looks_hair.h: more faces than slots");

static char g_hair_why[96];                /* why the last hair_put could not */
static int hair_no(const char *why) { snprintf(g_hair_why, sizeof g_hair_why, "%s", why); return -1; }
static int hair_same(uint32_t at, const void *want, size_t n) {      /* written, and there. The look at the face before it takes a while: is the game still open? */
    static uint8_t back[sizeof(struct lh_box)];
    return !own_gone(g_pid) && !phys_rw(g_base + LH_BOX + at, (void *)want, n, 1) && !phys_rw(g_base + LH_BOX + at, back, n, 0) && !memcmp(back, want, n);
}
static void hair_slots(struct lh_box *b) {
    struct lh_slot *slot = b->slot;
    memset(slot, 0, sizeof b->slot);
    b->dyed = 0;
    for (int p = 0; p < FACE_PLAYERS; p++) for (int k = 1; k < FACES[p].sets; k++) {
        const uint64_t *v = FACES[p].set[k].v + FACE_HAIR;
        struct lh_slot *s = &slot[p * LH_EACH + k - 1];
        memcpy(s->of, v, sizeof s->of);
        s->colour = (uint32_t)v[8];
        s->skin[LH_HAIR] = (uint32_t)v[9];
        s->skin[LH_BEARD] = (uint32_t)v[10];
        s->tint = (uint32_t)v[11];
        b->dyed |= (uint32_t)v[12] << (p * LH_EACH + k);
    }
}
static const char *hair_text(int who, const int set[LH_PARTS]) {
    static char b[64]; const struct face *f = &FACES[who];
    int beard = f->part[LH_BEARD].n;
    snprintf(b, sizeof b, "hair of %s%s%s", f->set[set[LH_HAIR]].name, beard ? ", beard of " : "", beard ? f->set[set[LH_BEARD]].name : "");
    return b;
}
/* Gives this player the hair of one set and the beard of another (0 = his or her own): 1 = so it is, 0 = not yet, the own
   memory block is not in the game, -1 = not (g_hair_why), -2 = not, and it will stay so in this game. The slots never change while the hook can choose one: they are written before anybody is
   chosen, and hair and beard of one player are chosen in one write. */
static int hair_put(int who, const int set[LH_PARTS]) {
    static struct lh_box b, w;
    uint16_t sel[LH_PARTS];
    if (!g_own || g_own_gone) return 0;
    int st = live_state(gLH, N_LINES(gLH));
    /* one call is somebody else's: nobody new is chosen. While our code is there the other call may still lead to it, so the own one goes in */
    if (st < 0 && (set[LH_HAIR] || set[LH_BEARD] || lines_state(&gLH[0], 1) != S_DONE))
        return hair_no("another mod or another Leonida version changed that part of the game") - 1;
    if (phys_rw(g_base + LH_BOX, &b, sizeof b, 0)) return hair_no("its memory could not be read");
    memset(&w, 0, sizeof w);
    hair_slots(&w);
    w.brows = (uint32_t)FACES[FACE_OF_LUCIA].set[g_face[FACE_OF_LUCIA].in].v[FACE_HAIR + 11];      /* of the look only, never with the hair alone */
    for (int p = 0; p < LH_PARTS; p++) sel[p] = set[p] ? (uint16_t)(who * LH_EACH + set[p]) : 0;
    if (sel[LH_HAIR] || sel[LH_BEARD]) {
        if (memcmp(b.slot, w.slot, sizeof w.slot + 4)) {      /* the slots and the word behind them */
            if (memcmp(b.sel, w.sel, sizeof w.sel) && !hair_same(0, w.sel, sizeof w.sel)) return hair_no("its memory could not be written");
            memset(b.sel, 0, sizeof b.sel);
            if (!hair_same(offsetof(struct lh_box, slot), w.slot, sizeof w.slot + 4)) return hair_no("its memory could not be written");
        }
        if (b.brows != w.brows && !hair_same(offsetof(struct lh_box, brows), &w.brows, sizeof w.brows)) return hair_no("its memory could not be written");
        if (!st && live_write(gLH, N_LINES(gLH), 1)) return hair_no("the game's code could not be changed");
    }
    if (memcmp(b.sel[who], sel, sizeof sel)) {
        if (!hair_same(sizeof sel * (uint32_t)who, sel, sizeof sel)) return hair_no("its memory could not be written");
        memcpy(b.sel[who], sel, sizeof sel);
        lg("%s: %s%s", FACES[who].who, hair_text(who, set), g_play_s ? FACE_WHEN : "");
    }
    if (st > 0 && !memcmp(b.sel, w.sel, sizeof w.sel) && !g_own_gone) live_write(gLH, N_LINES(gLH), 0);      /* no row needs it; not chosen it does nothing */
    return 1;
}
/* somebody else's hair or beard is chosen in the game for this player */
static int hair_chosen(int who) {
    uint32_t sel = 0;
    return g_own && !g_own_gone && !phys_rw(g_base + LH_BOX + sizeof sel * (uint32_t)who, &sel, sizeof sel, 0) && sel;
}
static uint32_t hair_done(void) { uint32_t n = 0; return g_own && !g_own_gone && !phys_rw(g_base + LH_BOX + offsetof(struct lh_box, done), &n, 4, 0) ? n : 0; }
#endif
