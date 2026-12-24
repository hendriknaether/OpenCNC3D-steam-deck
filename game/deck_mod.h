/* ====================================================================================
 *  deck_mod.h -- what the game does differently on a Steam Deck.
 *
 *  The screen there is always 1280x800 on a small APU that shares its power and memory
 *  between the processor and the graphics, so three things are set for it:
 *
 *    THE DRIVER'S OWN THREAD. This renderer sends a very large number of small GL calls,
 *    and a frame waits mostly on the processor. Mesa can carry them out on a second core
 *    (mesa_glthread); it has to be asked before the first GL context exists.
 *
 *    FIRST-RUN SETTINGS, used only while the player has no settings file. Vertical sync
 *    on, because frames nobody sees cost battery and heat, and the shadow map and the
 *    occlusion at the size an 800-line picture can show.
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

/* Before SDL_Init. A value the player set in Steam's launch options is kept. */
static void deck_prepare(void)
{
    if (!deck_running()) return;
#if defined(__linux__)
    setenv("mesa_glthread", "true", 0);
#endif
    fprintf(stderr, "DECK|on|mesa_glthread=%s\n",
            getenv("mesa_glthread") ? getenv("mesa_glthread") : "-");
}
#endif
