/* The copies of the first start after VI-Patch: a file as it is, and vipatch.txt as settings.txt. Included by main.c. */
#ifndef LEONIDA_TAKE_OVER_H
#define LEONIDA_TAKE_OVER_H
static int copy_file(const char *from, const char *to) {
    char tmp[160]; FILE *a, *b; char buf[4096]; size_t n; int r = 0;
    snprintf(tmp, sizeof tmp, "%s.tmp", to);
    if (!(a = fopen(from, "rb"))) return -1;
    if (!(b = fopen(tmp, "wb"))) { fclose(a); return -1; }
    while ((n = fread(buf, 1, sizeof buf, a)) > 0) if (fwrite(buf, 1, n, b) != n) { r = -1; break; }
    if (ferror(a)) r = -1;
    fclose(a);
    if (fclose(b)) r = -1;
    if (!r && rename(tmp, to)) r = -1;
    if (r) unlink(tmp);
    return r;
}
/* vipatch.txt -> settings.txt: our comment lines in place of VI-Patch's leading ones, two lines left out when they are 0 so
   that our defaults count ("Close game fix", which VI-Patch wrote into every 1.9.x file, and "Unlock hidden settings", which here
   would take away the only menu), and the dropped features that were on collected for the player */
static int copy_settings(const char *from, const char *to, char *dropped, size_t dsz) {
    char tmp[160], b[512]; FILE *a, *o; int r = 0, head = 1; size_t dn = 0;
    snprintf(tmp, sizeof tmp, "%s.tmp", to);
    dropped[0] = 0;
    if (!(a = fopen(from, "rb"))) return -1;
    if (!(o = fopen(tmp, "wb"))) { fclose(a); return -1; }
    if (fputs(CFG_HEAD, o) < 0) r = -1;
    while (!r && fgets(b, sizeof b, a)) {
        char *k = b; while (*k == ' ' || *k == '\t') k++;
        if (head && (*k == '#' || *k == '\n' || *k == '\r' || !*k)) continue;   /* VI-Patch's header */
        head = 0;
        char *eq = strchr(k, '='), key[128];
        if (*k != '#' && eq && (size_t)(eq - k) < sizeof key) {
            size_t kl = (size_t)(eq - k); memcpy(key, k, kl); key[kl] = 0;
            while (kl && (key[kl - 1] == ' ' || key[kl - 1] == '\t')) key[--kl] = 0;
            if (!strcasecmp(key, "Close game fix") && atoi(eq + 1) == 0) {
                lg("  settings.txt: Close game fix=0 left out (VI-Patch wrote it as its default; ours depends on the version of GTA VI)");
                continue;
            }
            if (!strcasecmp(key, "Unlock hidden settings") && atoi(eq + 1) == 0) {
                lg("  settings.txt: Unlock hidden settings=0 left out (it would hide the LEONIDA tabs too, where everything is set)");
                continue;
            }
            if (dropped_key(key) && atoi(eq + 1) != 0) {
                dn += (size_t)snprintf(dropped + dn, dn < dsz ? dsz - dn : 0, "%s%s", dn ? ", " : "", key);
                if (dn >= dsz) dn = dsz - 1;
                lg("  settings.txt: '%s' was on; Leonida Enhanced does not have it", key);
            }
        }
        if (fputs(b, o) < 0) r = -1;
    }
    if (ferror(a)) r = -1;
    fclose(a);
    if (fclose(o)) r = -1;
    if (!r && rename(tmp, to)) r = -1;
    if (r) unlink(tmp);
    return r;
}
#endif
