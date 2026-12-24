/* ====================================================================================
 *  pad_mod.h -- the mission's side of the controller. Included by cnc_eyes.cpp just above
 *  game_loop, so it can use the picker, the selection and the camera as they are.
 *
 *  pad_input.c turns A and B into ordinary clicks, which take the ordinary path. What is
 *  here is what a mouse has no word for: help with aiming, the growing selection box, and
 *  the buttons that are commands.
 * ==================================================================================== */

/* Does the pointer stand on open battlefield, with no mode waiting for its click? */
static bool pad_on_map(float c, float r, int w, int h)
{
    float wx, wz;
    return c >= 0.0f && r >= 0.0f && !sb_over_panel(c, r, w, h) && !uc_over(c, r, w, h)
        && !minimap_hit(c, r, w, h, &wx, &wz);
}

/* AIM HELP, from the iPad build's finger-sized acquisition. A stick cannot stop on a
   rifleman eight pixels wide, so a press beside one counts as a press on it.
   ONLY WHAT THE PRESS WOULD BE FOR: with nothing selected, or adding with L1, the player's
   own mobile units; with something selected, what it can attack. Never both, or a move
   order given beside a friendly tank would select the tank. An exact hit is never
   overruled, and the picker itself has to agree with the target, so this cannot reach
   under the fog, through the sidebar or behind another object.
   True when there is something to aim at; *snap when the aim point differs. */
static bool pad_aim(float c, float r, int w, int h, bool add, float* ac, float* ar, bool* snap)
{
    const float radius = (float)h * 0.033f;
    const bool own = g_selCount == 0 || add;
    const auto wanted = [&](const SimObject& o) {
        if (o.id < 0 || o.limbo || o.str <= 0 || o.dying || o.kind == K_TERRAIN || !visible(o)) return false;
        if (own) return o.kind != K_BUILDING && selectable_by_player(o);
        int px, py;
        return !is_players(o) && cell_is_visible(o.tcx, o.tcy) && BrainProbe
            && engine_pixels_for_object(&o, o.tcx, o.tcy, &px, &py)
            && BrainProbe(px, py) == CUR_ACTION_ATTACK;
    };
    *snap = false;
    const PickInfo exact = pick_at(c, r, w, h);
    if (exact.index >= 0 && exact.index < (int)g_objects.size()
        && g_objects[exact.index].kind != K_TERRAIN && visible(g_objects[exact.index]))
        return wanted(g_objects[exact.index]);

    float best = radius * radius;
    for (size_t i = 0; i < g_objects.size(); i++) {
        const SimObject& o = g_objects[i];
        float sc, sr;
        /* the cheap test first: this runs every frame, over every object there is */
        world_to_screen(o.ex, terrain_y(o.ex, o.ez), o.ez, w, h, &sc, &sr);
        if (!(fabsf(sc - c) < radius * 6.0f && fabsf(sr - r) < radius * 6.0f)) continue;
        const ScreenPoly s = object_screen_poly(o, w, h, false);
        if (!s.ok) continue;
        poly_centre(s, &sc, &sr);
        const float d = (sc - c) * (sc - c) + (sr - r) * (sr - r);
        if (d >= best || !pad_on_map(sc, sr, w, h) || !wanted(o)) continue;
        if (pick_at(sc, sr, w, h).index != (int)i) continue;
        best = d;
        *ac = sc; *ar = sr;
        *snap = true;
    }
    return *snap;
}

#include "pad_wheel.h"

/* Before the mission reads its events. `live` is false while a dialog, the editor or a
   mini-game has the input: the controller then behaves as it does in a menu. */
static void pad_before_events(bool live, int w, int h, float sx, float sy)
{
    if (!live) return;
    PadMission m;
    memset(&m, 0, sizeof m);
    m.slow = 1.0f;
    int x = 0, y = 0;
    pad_get_mouse_state(&x, &y);
    const float c = (float)x * sx, r = (float)y * sy;
    m.field = pad_on_map(c, r, w, h) && !click_mode_active();
    /* a hand on the mouse gets no help and pays for none */
    if (pad_active() && (m.field || g_amArmed) && pad_on_map(c, r, w, h)) {
        float ac = c, ar = r;
        bool snap = false;
        if (pad_aim(c, r, w, h, (pad_get_mod_state() & KMOD_SHIFT) != 0, &ac, &ar, &snap))
            m.slow = 0.5f;
        if (snap && sx > 0.0f && sy > 0.0f) {
            m.snap = 1;
            m.snap_x = ac / sx;
            m.snap_y = ar / sy;
        }
    }
    pad_mission_begin(&m);
}

/* A box this far from its middle, wider than high as the battlefield is. */
static void pad_box_corners(float c, float r, float half, int w, int h, float out[4])
{
    out[0] = c - half * 1.5f; out[1] = r - half;
    out[2] = c + half * 1.5f; out[3] = r + half;
    band_clamp_pointer(&out[0], &out[1], w, h);
    band_clamp_pointer(&out[2], &out[3], w, h);
}

/* And after it has read them. */
static void pad_after_events(bool sim_over, int w, int h, float sx, float sy)
{
    static bool s_boxDrawn = false;
    static int s_wheelWas = 0;
    PadCommand k;
    const int wheel = sim_over ? 0 : pad_wheel(NULL);
    if (wheel && wheel != s_wheelWas) {
        int px = 0, py = 0;
        pad_get_mouse_state(&px, &py);
        pw_opened(wheel, (float)px * sx, (float)py * sy, w, h);
    }
    s_wheelWas = wheel;
    while (pad_take(&k)) {
        const float c = k.x * sx, r = k.y * sy;
        const bool add = k.add != 0;
        float b[4];
        if (sim_over) continue;
        switch (k.what) {
        case PADA_SELECT_VIEW:
            if (add) ui_band_select(0.0f, 0.0f, sb_tactical_right(w, h), (float)h, w, h, true);
            else     ui_select_view(w, h);
            break;
        case PADA_ATTACK_MOVE:
            /* ONE PRESS IS THE WHOLE ORDER, to where the pointer is. Off the map there is
               no "where", so it arms the verb as the A key does and A then places it. */
            if (g_selCount > 0 && !click_mode_active() && pad_on_map(c, r, w, h)) {
                am_set(true, "controller");
                ui_click_action(c, r, w, h, add, false, false, false);
            } else am_toggle();
            break;
        case PADA_CENTRE:       ui_centre_selection(w, h); break;
        case PADA_ZOOM:
            if (g_camMode == CAM_N64)
                set_dist(g_dist > (dist_min_now() + DIST_MAX_OURS) * 0.5f ? dist_min_now() : DIST_MAX_OURS);
            else
                set_zoom(g_zoom < (ZOOM_MIN + zoom_max_now()) * 0.5f ? zoom_max_now() : ZOOM_MIN);
            clamp_camera(w, h);
            break;
        case PADA_GROUP_RECALL: ui_group(k.arg, add ? 1 : 0, w, h); break;
        case PADA_GROUP_JUMP:   ui_group(k.arg, 3, w, h); break;
        case PADA_GROUP_SAVE:
            /* saving nothing would empty the group, which no hold ever means */
            if (g_selCount > 0) ui_group(k.arg, 2, w, h);
            break;
        case PADA_BOX_DONE:
            pad_box_corners(c, r, k.size * sy, w, h, b);
            ui_band_select(b[0], b[1], b[2], b[3], w, h, add);
            break;
        case PADA_ORDER_PICK:   pw_order(k.arg, c, r, add, w, h); break;
        case PADA_BUILD_PICK:   pw_build(k.arg, false); break;
        case PADA_BUILD_UNDO:   pw_build(k.arg, true); break;
        case PADA_BUILD_PAGE:   pw_turn(k.arg); break;
        default: break;
        }
    }
    /* The box is drawn as the mouse's band is, but pinned to the pointer, not the ground. */
    float x, y, half;
    if (!sim_over && pad_box(&x, &y, &half)) {
        float b[4];
        pad_box_corners(x * sx, y * sy, half * sy, w, h, b);
        g_bandAnchored = false;
        g_bandOn = g_bandHeld = s_boxDrawn = true;
        g_bandC0 = b[0]; g_bandR0 = b[1]; g_bandC1 = b[2]; g_bandR1 = b[3];
    } else if (s_boxDrawn) {
        g_bandOn = g_bandHeld = s_boxDrawn = false;
    }
}
