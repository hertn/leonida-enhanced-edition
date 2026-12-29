/* A row of a LEONIDA tab and its settings in settings.txt, which are all 0 or 1: which value of the row turns which of them on. Included by vipatch.c. */
#ifndef LEONIDA_ROW_CHOICES_H
#define LEONIDA_ROW_CHOICES_H
#define OR_CHOICES 13          /* the player's own hair, and LH_EACH other people */
struct orow {
    uint32_t title, val; const char *key, *name;
    const char *cfg[OR_CHOICES];   /* settings.txt names: one = on / off; more = choices, value v turns cfg[v - 1] on. "" among them: that value
                                      stands for no choice on, and the row begins at 1, not at 0 */
    const char *const *vals;   /* value names for the log and notifications (NULL: off / on) */
    int (*get)(void);          /* live row: the state in the game (-1 = not known); NULL = start row */
    int (*set)(int v);         /* live row: switch, 0 = done, -2 = refused and the player was told why */
};
static int or_choices(const struct orow *r) { int n = 0; while (n < OR_CHOICES && r->cfg[n]) n++; return n; }   /* also the highest value */
static int or_none(const struct orow *r) { for (int k = 0; k < or_choices(r); k++) if (!*r->cfg[k]) return k + 1; return 0; }   /* the value with no choice on */
static int or_low(const struct orow *r) { return or_none(r) != 0; }
static int or_stored(const struct orow *r) {   /* settings.txt's value: the first choice that is on wins, as at a start */
    int v = or_none(r);
    for (int k = or_choices(r); k; k--) {
        if (!*r->cfg[k - 1]) continue;
        int i = cfg_index(r->cfg[k - 1]);
        if (i < 0) return -1;
        if (g_cfg[i]) v = k;
    }
    return v;
}
static int or_store(const struct orow *r, int v, int live) {   /* 0 = settings.txt written */
    int bad = 0;
    for (int k = 0; k < or_choices(r); k++) {
        if (!*r->cfg[k]) continue;
        int i = cfg_index(r->cfg[k]), on = v == k + 1;
        if (i < 0) { bad = 1; continue; }
        if (live) g_on[i] = on;
        if (g_cfg[i] != on) { g_cfg[i] = on; bad |= cfg_set(r->cfg[k], on); }
    }
    return bad;
}
#endif
