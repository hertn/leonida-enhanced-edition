/* The whole skin of the person that Jason's Look or Lucia's Look shows: every layer on it (freckles, blush, scars, veins) with how strong it is, and every tattoo and
   make-up pattern. Included by faces.h, the numbers are in skin_numbers.h. Data only, nothing in the save.
   faces.h gives the lead's own pieces one layer or tattoo each, but most people have more than the lead has pieces. The game takes as many as an entry says there are, so one
   layer piece that Jason or Lucia wears gets the whole list, one tattoo piece the rest of the tattoos. The lists are in our own memory and the entry leads to them.
   The game puts all layers it finds into one list and all strengths into another, and drops every strength when the two are not equally long. So both lists come from here
   together, and every other layer piece has one layer and one strength: an empty one (NO_LAYER, NONE_HER).
   The entry as the game had it is kept in our memory too: faces.h goes on reading and writing the one number behind it (skin_under), and off is that entry again. */
#ifndef LEONIDA_LOOKS_SKIN_H
#define LEONIDA_LOOKS_SKIN_H
#include "skin_numbers.h"

#define SKIN_BOX      0xE829000u
#define SKIN_MOST     32                   /* so many patterns the game takes from one piece; layers could be 128 */
#define STRENGTH_KEY  0xAE947435u          /* percent, in a second table of the piece */
enum { SKIN_LAYERS, SKIN_STRENGTHS, SKIN_TATTOOS, SKIN_LISTS };
struct skin_entry { uint32_t room, n; uint64_t at; };                                    /* an entry of a record from +8 on */
struct skin_box { struct skin_entry own[SKIN_LISTS]; uint32_t list[SKIN_LISTS][SKIN_MOST]; };      /* one for each of the two */
_Static_assert(sizeof(struct skin_box) == 0x1B0 && FACE_PLAYERS * sizeof(struct skin_box) <= 0x400, "src/caves.map has room for 0x400");
struct skin_layer { uint32_t name, percent; };
static const struct skin { const char *name; struct skin_layer layer[SKIN_MOST], tattoo[SKIN_MOST]; } SKINS[] = {
#define SKIN_ONE(name, percent) { name, percent },
#define SKIN_LIST(...) { __VA_ARGS__ }
#define SKIN_LINE(name, layers, tattoos) { name, SKIN_LIST layers, SKIN_LIST tattoos },
    SKIN_JASON(SKIN_LINE, SKIN_ONE) SKIN_LUCIA(SKIN_LINE, SKIN_ONE)
};
/* the pieces with the layers' entry, with the strengths' and with the tattoos'. Jason wears the second one, which is based on the first and has the strength */
static const uint32_t SKIN_PIECE[FACE_PLAYERS][SKIN_LISTS] = { { 0x7222BF79u, 0x4763F298u, 0x32FE9E34u }, { 0x9DF06B83u, 0x9DF06B83u, 0x492EEE75u } };
static char g_skin_why[128];               /* why the last skin_put could not */

static int skin_no(const char *why) { snprintf(g_skin_why, sizeof g_skin_why, "%s", why); return -1; }
static const struct skin *skin_of(int who, int set) {
    for (size_t i = 0; set && i < sizeof SKINS / sizeof *SKINS; i++) if (!strcmp(SKINS[i].name, FACES[who].set[set].name)) return &SKINS[i];
    return NULL;
}
static int skin_count(const struct skin_layer *l) { int n = 0; while (n < SKIN_MOST && l[n].name) n++; return n; }
static uint64_t skin_at(int who, size_t off) { return g_base + SKIN_BOX + sizeof(struct skin_box) * (size_t)who + off; }
static uint64_t skin_list(int who, int i) { return skin_at(who, offsetof(struct skin_box, list) + sizeof(uint32_t[SKIN_MOST]) * (size_t)i); }
/* The entry as the game had it, when it leads to one of our lists. 0 = it is the game's own, or that is in it now; -1 = ours, but what was kept is gone. */
static int skin_under(struct skin_entry *e) {
    for (int who = 0; who < FACE_PLAYERS; who++) for (int i = 0; i < SKIN_LISTS; i++) if (e->at == skin_list(who, i))
        return phys_rw(skin_at(who, sizeof *e * (size_t)i), e, sizeof *e, 0) || e->n != 1 || e->at < 0x10000 || e->at >> 47 || e->at & 3 ? -1 : 0;
    return 0;
}
struct skin_seen { uint64_t entry[SKIN_LISTS]; struct skin_entry now[SKIN_LISTS], own[SKIN_LISTS]; };
/* Where the three entries are, what is in them, and what the game had there. Looked up at every call, as in face_look. */
static int skin_look(int who, struct skin_seen *s) {
    const uint32_t key[SKIN_LISTS] = { MARK_KEY, STRENGTH_KEY, TATTOO_KEY };      /* Jason's tattoo piece has the other one, PEDTYPE_KEY, beside it, Lucia's only one of them (faces.h) */
    uint64_t lists, list = 0, record = 0;
    uint32_t n = 0;
    if (phys_rw(g_base + FACE_LISTS - 4, &n, 4, 0) || !n || n > 16 || face_ptr(g_base + FACE_LISTS, &lists)) return skin_no("the game has no piece list yet");
    for (uint32_t i = 0; i < n && !record; i++) record = face_record(list = lists + i * 0x30, SKIN_PIECE[who][0], 0x58);
    for (int i = 0; i < SKIN_LISTS; i++) {
        if (!(record = face_record(list, SKIN_PIECE[who][i], 0x58))) return skin_no("a piece with the skin's layers is not in the game's list");
        uint64_t e = i == SKIN_STRENGTHS ? face_entry(record + 0x18, 0x18, key[i]) : i == SKIN_TATTOOS && who == FACE_OF_LUCIA ? face_either(record, key[i], PEDTYPE_KEY) : face_entry(record, 0x18, key[i]);
        if (!e || e & 7 || phys_rw(e + 8, &s->now[i], sizeof s->now[i], 0)) { snprintf(g_skin_why, sizeof g_skin_why, "piece %08X has no entry %08X for the skin", SKIN_PIECE[who][i], key[i]); return -1; }
        s->entry[i] = e + 8;
        s->own[i] = s->now[i];
        if (skin_under(&s->own[i])) return skin_no("the game's own entry for the skin's layers was not kept");
        if (s->own[i].n != 1) return skin_no("an entry for the skin's layers is not as it should be: another mod or another version of the game");
    }
    return 0;
}
/* What has to stand in the entries and in our memory for this skin. The second tattoo has the second tattoo piece (faces.h), so up to two need no list. */
static void skin_image(int who, const struct skin *k, const struct skin_seen *s, struct skin_entry *want, struct skin_box *b) {
    memset(b, 0, sizeof *b);
    memcpy(b->own, s->own, sizeof b->own);
    memcpy(want, s->own, sizeof b->own);
    if (!k) return;
    int layers = skin_count(k->layer), tattoos = skin_count(k->tattoo);
    for (int i = 0; i < layers; i++) { b->list[SKIN_LAYERS][i] = k->layer[i].name; b->list[SKIN_STRENGTHS][i] = k->layer[i].percent; }
    for (int i = 0; i < tattoos; i++) if (i != 1) b->list[SKIN_TATTOOS][i ? i - 1 : 0] = k->tattoo[i].name;
    const int n[SKIN_LISTS] = { layers, layers, tattoos > 2 ? tattoos - 1 : 0 };
    for (int i = 0; i < SKIN_LISTS; i++) if (n[i]) want[i] = (struct skin_entry){ (uint32_t)n[i], (uint32_t)n[i], skin_list(who, i) };
}
static int skin_8(uint64_t at, const void *v) { uint64_t back; return phys_rw(at, (void *)v, 8, 1) || phys_rw(at, &back, 8, 0) || memcmp(&back, v, 8) ? -1 : 0; }
/* The list is longer than any count, the game's own is one number: so the longer count never stands with the game's own place. */
static int skin_write(uint64_t at, const struct skin_entry *v) {
    return v->n > 1 ? skin_8(at + 8, &v->at) || skin_8(at, v) : skin_8(at, v) || skin_8(at + 8, &v->at);
}
/* Gives Jason or Lucia the skin of this set: 0 = it is there already, 1 = written, -1 = not (g_skin_why), FACE_REFUSED = not this time. As face_put. */
static int skin_put(int who, int set) {
    const struct skin *k = skin_of(who, set);
    static struct skin_box b, is;
    struct skin_entry want[SKIN_LISTS];
    struct skin_seen s;
    int r, wrote = 0;
    if (own_gone(g_pid)) { skin_no("the game has closed"); return FACE_REFUSED; }
    if (skin_look(who, &s)) return -1;
    skin_image(who, k, &s, want, &b);
    const int same = !memcmp(s.now, want, sizeof want);
    if (same && !memcmp(want, s.own, sizeof want)) return 0;
    if (!g_own) return skin_no("Leonida's memory block is not in the game");
    if (same && !phys_rw(skin_at(who, 0), &is, sizeof is, 0) && !memcmp(&is, &b, sizeof b)) return 0;
    if (game_stop()) { skin_no("the game could not be stopped for the write"); return FACE_REFUSED; }
    if (!(r = skin_look(who, &s))) {
        skin_image(who, k, &s, want, &b);
        if (own_gone(g_pid)) { skin_no("the game has closed"); r = FACE_REFUSED; }
        else if (k && (phys_rw(skin_at(who, 0), &b, sizeof b, 1) || phys_rw(skin_at(who, 0), &is, sizeof is, 0) || memcmp(&is, &b, sizeof b))) { skin_no("the list of the skin's layers could not be written"); r = FACE_REFUSED; }
        for (; !r && wrote < SKIN_LISTS; wrote++) if (memcmp(&s.now[wrote], &want[wrote], sizeof *want) && skin_write(s.entry[wrote], &want[wrote])) { skin_no("an entry for the skin's layers could not be written"); r = FACE_REFUSED; }
        /* not all of it: the game's own entries again, and the next look tries it once more */
        if (r && !own_gone(g_pid)) for (int i = 0, bad = 0; i < SKIN_LISTS; i++) if (skin_write(s.entry[i], &s.own[i]) && !bad++) lg("%s's skin: the game's own entry NOT put back", FACES[who].who);
    }
    game_cont();
    if (r) return r;
    lg("%s: skin of %s, %d layers and %d tattoos or make-up%s", FACES[who].who, k ? k->name : FACES[who].who, k ? skin_count(k->layer) : 0, k ? skin_count(k->tattoo) : 0, g_play_s ? FACE_WHEN : "");
    return 1;
}
#endif
