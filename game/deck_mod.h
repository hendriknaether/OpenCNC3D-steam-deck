/* ====================================================================================
 *  deck_mod.h -- what the game does differently on a Steam Deck.
 *
 *  MEASURED on a Deck OLED (GDI mission 10, 1280x800, everything on, tests/deck/live.sh):
 *  20 ms a frame. The processor and the graphics share fifteen watts and are both held back
 *  by that, so the usual remedies do nothing: Mesa's own thread (mesa_glthread) made it
 *  0.4 ms slower, a 2048 shadow map with less occlusion saved 0.3 ms, within the noise, and
 *  with seven effects off it was still 17 ms. So the picture stays whole, and:
 *
 *    VERTICAL SYNC ON, on the first run (no settings file yet), for the lighter scenes that
 *    would otherwise draw frames nobody sees. It does not even out the 20 ms ones: that is
 *    what Steam's own frame limit is for (45 on the 90 Hz panel).
 *
 *    DITHER on the finished picture. Lighting is worked out in sixteen bits and shown in
 *    eight, and an OLED panel shows the steps in dark gradients that an LCD's glow hides.
 *
 *  OPENCNC3D_DECK=0 turns all of it off, =1 forces it on another machine.
 * ==================================================================================== */
#ifndef OPENCNC3D_DECK_MOD_H
#define OPENCNC3D_DECK_MOD_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Valve's names for the two models: Jupiter (LCD) and Galileo (OLED). */
static int deck_is_product(const char* name)
{
    return name && (!strncmp(name, "Jupiter", 7) || !strncmp(name, "Galileo", 7));
}

static int deck_running(void)
{
    static int known = -1;
    const char* v;
    if (known >= 0) return known;
    known = 0;
    v = getenv("OPENCNC3D_DECK");
    if (v && *v) return known = *v != '0';
    v = getenv("SteamDeck");               /* Steam sets this for every game, Proton's too */
    if (v && *v == '1') return known = 1;
#if defined(__linux__)
    {
        char name[32] = "";
        FILE* f = fopen("/sys/class/dmi/id/product_name", "r");
        if (f) {
            if (!fgets(name, sizeof name, f)) name[0] = 0;
            fclose(f);
        }
        known = deck_is_product(name);
    }
#endif
    return known;
}

#endif
