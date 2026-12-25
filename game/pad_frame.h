/* ====================================================================================
 *  pad_frame.h -- the controller's selection frame. Included by pad_mod.h.
 *
 *  AN ARROW IS A MOUSE'S POINTER: its tip is one pixel, which a stick cannot hold on a
 *  rifleman. While the controller has the battlefield a frame stands where the arrow did.
 *  SMALL, it closes round what A would act on, in the colour of what A would do. LARGE, it
 *  lights up the units A would take. Its size lives in pad_core.h; after a selection it is
 *  small again, so a large frame only ever selects and an order always goes to one spot,
 *  which the dot in the middle marks.
 *
 *  The game keeps its own pointer wherever that says more than the frame can (sell, repair,
 *  enter, deploy, a superweapon), in the menus, over the sidebar, and for a hand on the
 *  mouse or the trackpad.
 * ==================================================================================== */

enum { PF_IDLE = 0, PF_SELECT, PF_MOVE, PF_ATTACK, PF_NO, PF_KEEP /* the game's own */ };

static struct PadFrame {
    bool  live;                     /* the controller has the battlefield                 */
    bool  ground;                   /* the pointer is over it: at the screen's edge too,
                                       where the game puts its scroll arrow               */
    bool  aimed;                    /* pad_aim found something beside the pointer         */
    bool  own;                      /* and it is the player's                             */
    int   kind, id;                 /* that object                                        */
    float half;                     /* the large frame's half height in pixels, 0: small  */
    float swell;                    /* what a held A has added to a small one, in pixels  */
    float edge[4];                  /* where its sides are drawn, from the pointer        */
    Uint32 at;                      /* when they were last moved                          */
    int   lit;                      /* the units lit up last, for padframe                */
} g_pf;

static int pf_state(void)
{
    if (g_pf.aimed) return g_pf.own ? PF_SELECT : PF_ATTACK;
    switch (cur_type()) {
    case MOUSE_NORMAL:     return PF_IDLE;
    case MOUSE_CAN_SELECT: return PF_SELECT;
    case MOUSE_CAN_MOVE:   return PF_MOVE;
    case MOUSE_CAN_ATTACK: return PF_ATTACK;
    case MOUSE_NO_MOVE:    return PF_NO;
    default:               return PF_KEEP;
    }
}

/* Is the frame up, and the game's pointer therefore not? Asked by both pointers' draws. */
static bool pad_frame_on(void)
{
    return g_pf.live && g_cursorOn && (g_cursorOnMap || (g_pf.half > 0.0f && g_pf.ground)) && g_mouseScrC >= 0.0f && !g_optOpen
        && !sb_placing() && !sb_super_armed() && !eh_power_glyph_is_pointer()
        && (g_pf.half > 0.0f || pf_state() != PF_KEEP);
}

/* A box this far from its middle, wider than high as the battlefield is. */
static void pad_box_corners(float c, float r, float half, int w, int h, float out[4])
{
    out[0] = c - half * 1.5f; out[1] = r - half;
    out[2] = c + half * 1.5f; out[3] = r + half;
    band_clamp_pointer(&out[0], &out[1], w, h);
    band_clamp_pointer(&out[2], &out[3], w, h);
}

static void pf_quad(float x0, float y0, float x1, float y1)
{
    glVertex2f(x0, y0); glVertex2f(x1, y0); glVertex2f(x1, y1); glVertex2f(x0, y1);
}

/* Four corners round a box, `arm` long and `t` thick, over a dark edge of the same shape:
   the ground is snow in one mission and night in the next. */
static void pf_corners(const float b[4], float arm, float t, const float* rgb)
{
    for (int pass = 0; pass < 2; pass++) {
        const float g = pass ? 0.0f : t * 0.6f;
        if (pass) glColor4f(rgb[0], rgb[1], rgb[2], 1.0f); else glColor4f(0.0f, 0.0f, 0.0f, 0.55f);
        glBegin(GL_QUADS);
        for (int k = 0; k < 4; k++) {
            const float x = k & 1 ? b[2] : b[0], y = k & 2 ? b[3] : b[1];
            const float sx = k & 1 ? -1.0f : 1.0f, sy = k & 2 ? -1.0f : 1.0f;
            const float ax = x + sx * arm, ay = y + sy * arm, tx = x + sx * t, ty = y + sy * t;
            pf_quad(std::min(x, ax) - g, std::min(y, ty) - g, std::max(x, ax) + g, std::max(y, ty) + g);
            pf_quad(std::min(x, tx) - g, std::min(y, ay) - g, std::max(x, tx) + g, std::max(y, ay) + g);
        }
        glEnd();
    }
}

/* The units a press would take: what the band would (band_catches and the brain's own
   word), and of those what Band_Selection_Tidy leaves: of a mix with other houses' units
   only the player's, and of the player's no harvester or MCV unless they are all it caught. */
static void pf_inside(const float b[4], int w, int h, bool add, std::vector<ScreenPoly>& out)
{
    std::vector<ScreenPoly> slow, others;
    out.clear();
    for (size_t i = 0; i < g_objects.size(); i++) {
        const SimObject& o = g_objects[i];
        ScreenPoly s;
        if (!band_catches(o, b[0], b[1], b[2], b[3], w, h, &s)) continue;
        if (BrainBandWouldTake && !BrainBandWouldTake(0, dll_type_of(o.kind), o.id)) continue;
        if (!is_players(o)) others.push_back(s);
        else if (!add && (!strcmp(o.type, "HARV") || !strcmp(o.type, "MCV"))) slow.push_back(s);
        else out.push_back(s);
    }
    if (out.empty()) out.swap(slow);
    if (out.empty()) out.swap(others);
}

static void pad_draw_frame(int w, int h)
{
    static const float RGB[5][3] = {
        { 0.86f, 0.90f, 0.92f }, { 0.36f, 1.00f, 0.42f }, { 1.00f, 1.00f, 1.00f },
        { 1.00f, 0.25f, 0.18f }, { 0.62f, 0.62f, 0.62f }
    };
    if (!pad_frame_on()) { g_pf.at = 0; return; }
    const float c = g_mouseScrC, r = g_mouseScrR, u = std::max(1.0f, (float)h / 800.0f);
    const float t = floorf(2.6f * u + 0.5f);      /* three pixels on a Deck */
    const bool large = g_pf.half > 0.0f;
    int state = large ? PF_IDLE : pf_state();
    std::vector<ScreenPoly> in;
    float b[4];
    bool onto = false;
    if (large) {
        pad_box_corners(c, r, g_pf.half, w, h, b);
        pf_inside(b, w, h, (pad_get_mod_state() & KMOD_SHIFT) != 0, in);
        if (!in.empty()) state = PF_SELECT;
        g_pf.lit = (int)in.size();
    } else {
        const float half = 17.0f * u;             /* PadTune.box_from */
        b[0] = c - half; b[1] = r - half; b[2] = c + half; b[3] = r + half;
        int at = -1;
        if (g_pf.aimed) {
            for (size_t i = 0; i < g_objects.size() && at < 0; i++)
                if ((int)g_objects[i].kind == g_pf.kind && g_objects[i].id == g_pf.id) at = (int)i;
        } else if (state == PF_SELECT || state == PF_ATTACK) at = pick_at(c, r, w, h).index;
        if (at >= 0 && at < (int)g_objects.size() && visible(g_objects[at])) {
            const ScreenPoly s = object_screen_poly(g_objects[at], w, h, false);
            if (s.ok) {
                const float m = 5.0f * u;
                const float mc = (s.c0 + s.c1) * 0.5f, mr = (s.r0 + s.r1) * 0.5f;
                b[0] = std::min(s.c0 - m, mc - half); b[1] = std::min(s.r0 - m, mr - half);
                b[2] = std::max(s.c1 + m, mc + half); b[3] = std::max(s.r1 + m, mr + half);
                onto = true;
            }
        }
        b[0] -= g_pf.swell; b[1] -= g_pf.swell; b[2] += g_pf.swell; b[3] += g_pf.swell;
        g_pf.lit = 0;
    }

    /* the sides glide to a new shape and never lag behind the stick: they are kept as
       distances from the pointer */
    const Uint32 now = SDL_GetTicks();
    const float k = g_pf.at && now - g_pf.at < 250 ? 1.0f - expf(-(float)(now - g_pf.at) / 38.0f) : 1.0f;
    g_pf.at = now ? now : 1;
    for (int i = 0; i < 4; i++) {
        const float want = b[i] - (i & 1 ? r : c);
        g_pf.edge[i] += (want - g_pf.edge[i]) * k;
        b[i] = floorf(g_pf.edge[i] + (i & 1 ? r : c) + 0.5f);
    }

    begin_overlay(w, h);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (large) {
        const float* q = RGB[state];
        glColor4f(q[0], q[1], q[2], 0.07f);
        glBegin(GL_QUADS); pf_quad(b[0], b[1], b[2], b[3]); glEnd();
        for (size_t i = 0; i < in.size(); i++) {
            const float m = 3.0f * u, e[4] = { in[i].c0 - m, in[i].r0 - m, in[i].c1 + m, in[i].r1 + m };
            pf_corners(e, std::min(e[2] - e[0], e[3] - e[1]) * 0.28f, std::max(1.0f, t - 1.0f), RGB[PF_SELECT]);
        }
    }
    const float side = std::min(b[2] - b[0], b[3] - b[1]);
    pf_corners(b, large ? 26.0f * u : side * 0.3f, t, RGB[state]);

    /* the exact spot: a dot, a cross where the order cannot go. Closed round a target the
       frame is the aim, so the spot is not shown. */
    if (!onto) {
        for (int pass = 0; pass < 2; pass++) {
            const float g = pass ? 0.0f : t * 0.5f, d = t * 0.9f;
            if (pass) glColor4f(RGB[state][0], RGB[state][1], RGB[state][2], 1.0f);
            else      glColor4f(0.0f, 0.0f, 0.0f, 0.55f);
            glBegin(GL_QUADS);
            if (state == PF_NO) {
                const float a = 5.0f * u, z = d + g;
                for (int s = -1; s <= 1; s += 2) {
                    const float x = a * (float)s;
                    glVertex2f(c - x - z * 0.7f, r - a + z * 0.7f * (float)s);
                    glVertex2f(c - x + z * 0.7f, r - a - z * 0.7f * (float)s);
                    glVertex2f(c + x + z * 0.7f, r + a - z * 0.7f * (float)s);
                    glVertex2f(c + x - z * 0.7f, r + a + z * 0.7f * (float)s);
                }
            } else pf_quad(c - d - g, r - d - g, c + d + g, r + d + g);
            glEnd();
        }
    } else if (state == PF_ATTACK) {                /* a sight's four ticks */
        const float mx = (b[0] + b[2]) * 0.5f, my = (b[1] + b[3]) * 0.5f, a = side * 0.2f, d = t * 0.5f;
        glColor4f(RGB[state][0], RGB[state][1], RGB[state][2], 1.0f);
        glBegin(GL_QUADS);
        pf_quad(mx - d, b[1], mx + d, b[1] + a); pf_quad(mx - d, b[3] - a, mx + d, b[3]);
        pf_quad(b[0], my - d, b[0] + a, my + d); pf_quad(b[2] - a, my - d, b[2], my + d);
        glEnd();
    }
    glDisable(GL_BLEND);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    end_overlay();
}
