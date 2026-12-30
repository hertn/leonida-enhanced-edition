/* The LEONIDA tabs are off in settings.txt, so nothing in the game says how to get them back: the message that counts the patches
   does. Not while Custom radio, a safe start or the game that runs already has them on. Included by vipatch.c. */
#ifndef LEONIDA_TABS_OFF_H
#define LEONIDA_TABS_OFF_H
static const char *tabs_off(void) {
    int i = cfg_index("Unlock hidden settings");
    if (i < 0 || g_cfg[i] || g_on[i] || !supported_setting(&GROUPS[i])) return "";
    return ". LEONIDA tabs off: Unlock hidden settings=1 in " CFG " brings them back from the next start";
}
#endif
