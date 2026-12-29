/* A row of a LEONIDA tab and its settings in settings.txt, which are all 0 or 1: which value of the row turns which of them on. Included by vipatch.c. */
#ifndef LEONIDA_ROW_CHOICES_H
#define LEONIDA_ROW_CHOICES_H
#define OR_CHOICES 13          /* the player's own hair, and LH_EACH other people */
struct orow {
    uint32_t title, val; const char *key, *name;
    const char *cfg[OR_CHOICES];   /* settings.txt names: one = on / off; more = choices, value v turns cfg[v - 1] on (or_value) */
    const char *const *vals;   /* value names for the log and notifications (NULL: off / on) */
    int (*get)(void);          /* live row: the state in the game (-1 = not known); NULL = start row */
    int (*set)(int v);         /* live row: switch, 0 = done, -2 = refused and the player was told why */
    int none;                  /* the value with no choice on. Not 0: the row begins at 1, and the choices are the values around this one */
};
static int or_choices(const struct orow *r) { int n = 0; while (n < OR_CHOICES && r->cfg[n]) n++; return n; }
static int or_value(const struct orow *r, int k) { return k + 1 + (r->none && k + 1 >= r->none); }   /* the value that turns choice k on */
static int or_low(const struct orow *r) { return r->none != 0; }
static int or_high(const struct orow *r) { return or_choices(r) + or_low(r); }
static int or_stored(const struct orow *r) {   /* settings.txt's value: the first choice that is on wins, as at a start */
    int v = r->none;
    for (int k = or_choices(r) - 1; k >= 0; k--) { int i = cfg_index(r->cfg[k]); if (i < 0) return -1; if (g_cfg[i]) v = or_value(r, k); }
    return v;
}
static int or_store(const struct orow *r, int v, int live) {   /* 0 = settings.txt written */
    int bad = 0;
    for (int k = 0; k < or_choices(r); k++) {
        int i = cfg_index(r->cfg[k]), on = v == or_value(r, k);
        if (i < 0) { bad = 1; continue; }
        if (live) g_on[i] = on;
        if (g_cfg[i] != on) { g_cfg[i] = on; bad |= cfg_set(r->cfg[k], on); }
    }
    return bad;
}
#endif
