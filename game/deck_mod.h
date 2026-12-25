/* ====================================================================================
 *  deck_mod.h -- what the game does differently on a Steam Deck.
 *
 *  MEASURED on a Deck OLED (GDI mission 10, 1280x800, everything on, no frame limit): 13 ms
 *  a frame at the start of the mission and 24 with a full base on screen. It was 22 and 27
 *  before seen_mask.h, gtao_fast.h, the shorter ground shader (clear_blend.h), the trees'
 *  wind in AVX2 (mesh_wind_avx.h) and the arrays below, and 37 with the base before
 *  light_tiles.h and the marking pass of screen_reflections_post.h. Those are for every
 *  machine; only the arrays, the wind and the threads that load (ebld_ahead.h) are the Deck's.
 *
 *  With a base the drawing thread and the graphics chip are both busy nearly all the time,
 *  and they share fifteen watts, so work moved to an idle core is not free and the usual
 *  remedies do little: Mesa's own thread (mesa_glthread) is already on, a 2048 shadow map
 *  with less occlusion saved 0.3 ms, -O3 nothing, and posing soldiers on the card nothing.
 *  Posing trees there (OPENCNC3D_MESH_WIND_GPU=1) must stay off: this driver draws the tree
 *  shadows wrong unless every pose is flushed, and flushed it is no faster. So the picture
 *  stays whole, and:
 *
 *    VERTICAL SYNC ON, on the first run (no settings file yet), for the lighter scenes that
 *    would otherwise draw frames nobody sees. It does not even out the slower ones: that is
 *    what Steam's own frame limit is for (45 on the 90 Hz panel).
 *
 *    DITHER on the finished picture. Lighting is worked out in sixteen bits and shown in
 *    eight, and an OLED panel shows the steps in dark gradients that an LCD's glow hides.
 *
 *    MORE ROOM FOR TEXTURES MADE READY AHEAD (deck_prepare_room, below).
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

/* How many times the ordinary room the buildings' textures may take when they are made
   ready ahead of need (ebld_prepare.h). A full Tiberian Dawn base wants more than the
   ordinary 256 MB, and what did not fit was unpacked in the frame of the first hit on that
   kind of building: a refinery's six damage textures stopped the game for 240 ms. The Deck
   has 16 GB for the processor and the graphics together. */
static unsigned deck_prepare_room(void)
{
    return deck_running() ? 4u : 1u;
}

/* The shroud, the ground's mottling and the tiberium's cracks handed over as arrays and not
   vertex by vertex (overlay_arrays.h, where it made no odds on the machines it was tried on).
   Here the thread that draws is slow enough for the calls to count: 24.6 ms a frame became
   23.8 with a full base, in each of three alternating pairs. OPENCNC3D_DECK_ARRAYS=0: off. */
static int deck_overlay_arrays(void)
{
    static int on = -1;
    if (on < 0) { const char* v = getenv("OPENCNC3D_DECK_ARRAYS"); on = deck_running() && !(v && *v == '0'); }
    return on;
}

#endif
