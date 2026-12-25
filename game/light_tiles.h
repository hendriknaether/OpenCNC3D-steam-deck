/* ====================================================================================
 *  light_tiles.h -- each part of the screen is given only the lights that reach it.
 *
 *  The light pass asks every pixel about every vehicle lamp (33 with a base in view), every
 *  fire and every flash, and walks sixteen steps through the tiberium's fog, on a map corner
 *  with none of them near as much as beside them. On a Steam Deck that was 4 of the pass's
 *  8.4 ms. A lamp and a fire have a radius past which the shader leaves them out, and the
 *  tiberium's field is zero away from the crystals, so which tiles can be touched is known
 *  here before anything is drawn.
 *
 *  So the pass is drawn once for each group of neighbouring tiles that can see the same
 *  lights, with only those in its lists. What is left out would have added zero. Every draw
 *  is the same full screen quad, cut down by the scissor: smaller quads gave each pixel its
 *  place on screen with a different last bit, and the normals rebuilt from depth showed it.
 *  Where a tile cannot be judged (a light at the eye, a ray that never comes down) it keeps
 *  everything. OPENCNC3D_LIGHT_TILES=0 draws the one quad.
 * ==================================================================================== */
#ifndef OPENCNC3D_LIGHT_TILES_H
#define OPENCNC3D_LIGHT_TILES_H

enum { LT_COLS = 10, LT_ROWS = 6, LT_FIELD = 128 };   /* 128x128 px at 1280x800; the field's side */

/* Where the tiberium's field (tibglow_mod.h) holds anything at all, and the ground's height
   range it was built for. Told by tibf_update each time it rebuilds the field. */
static unsigned char g_ltField[LT_FIELD * LT_FIELD];
static float g_ltFieldLo = 0.0f, g_ltFieldHi = 0.0f;
static bool  g_ltFieldOk = false;
static void light_tiles_field(const unsigned char* rgba, int side, float lo, float hi)
{
    g_ltFieldOk = side == LT_FIELD;
    if (!g_ltFieldOk) return;
    for (int i = 0; i < side * side; i++) g_ltField[i] = (rgba[i * 4] | rgba[i * 4 + 1]) != 0;
    g_ltFieldLo = lo; g_ltFieldHi = hi;
}

struct LtRect { float x0, y0, x1, y1; };   /* in 0..1 of the screen, from the bottom left */

/* The part of the screen a ball can cover: the bounds of its box's eight corners. All of it
   when a corner is beside or behind the eye. */
static LtRect lt_ball(const float vp[16], const float* c, float r)
{
    const LtRect all = { 0.0f, 0.0f, 1.0f, 1.0f };
    LtRect b = { 1e9f, 1e9f, -1e9f, -1e9f };
    for (int i = 0; i < 8; i++) {
        const float x = c[0] + ((i & 1) ? r : -r), y = c[1] + ((i & 2) ? r : -r),
                    z = c[2] + ((i & 4) ? r : -r);
        const float w = vp[3] * x + vp[7] * y + vp[11] * z + vp[15];
        if (!(w > 0.05f)) return all;
        const float sx = (vp[0] * x + vp[4] * y + vp[8] * z + vp[12]) / w * 0.5f + 0.5f;
        const float sy = (vp[1] * x + vp[5] * y + vp[9] * z + vp[13]) / w * 0.5f + 0.5f;
        if (sx < b.x0) b.x0 = sx;
        if (sx > b.x1) b.x1 = sx;
        if (sy < b.y0) b.y0 = sy;
        if (sy > b.y1) b.y1 = sy;
    }
    return b;
}
static bool lt_meets(const LtRect& a, const LtRect& t)
{
    const float m = 0.002f;    /* two pixels of the Deck's screen, for rounding */
    return a.x1 >= t.x0 - m && a.x0 <= t.x1 + m && a.y1 >= t.y0 - m && a.y0 <= t.y1 + m;
}

/* Can anything drawn in this tile stand over, or be seen through the air over, a part of
   the field that is not empty? The tile's four edge rays between a little under the lowest
   ground and six cells over the highest, where the glow has fallen below a thousandth. */
static bool lt_over_field(const float inv[16], const float eye[3], const LtRect& t)
{
    if (!g_ltFieldOk) return true;
    float hi = g_ltFieldHi + 6.0f, lo = g_ltFieldLo - 3.0f;
    if (hi > eye[1] - 0.05f) hi = eye[1] - 0.05f;
    if (hi <= lo) return true;
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for (int i = 0; i < 4; i++) {
        const float nx = ((i & 1) ? t.x1 : t.x0) * 2.0f - 1.0f, ny = ((i & 2) ? t.y1 : t.y0) * 2.0f - 1.0f;
        float p[2][3];
        for (int k = 0; k < 2; k++) {
            const float nz = k ? 1.0f : -1.0f;
            const float w = inv[3] * nx + inv[7] * ny + inv[11] * nz + inv[15];
            if (w == 0.0f) return true;
            for (int a = 0; a < 3; a++)
                p[k][a] = (inv[a] * nx + inv[4 + a] * ny + inv[8 + a] * nz + inv[12 + a]) / w;
        }
        const float dy = p[1][1] - p[0][1];
        if (dy > -0.05f || p[0][1] < hi) return true;     /* does not come down to the ground */
        for (int k = 0; k < 2; k++) {
            const float s = ((k ? lo : hi) - p[0][1]) / dy;
            const float x = p[0][0] + (p[1][0] - p[0][0]) * s, z = p[0][2] + (p[1][2] - p[0][2]) * s;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (z < z0) z0 = z;
            if (z > z1) z1 = z;
        }
    }
    /* two texels a cell, and one more each way for the filter; past the edge the edge counts */
    int a0 = (int)floorf(x0 * 2.0f) - 1, a1 = (int)floorf(x1 * 2.0f) + 1;
    int b0 = (int)floorf(z0 * 2.0f) - 1, b1 = (int)floorf(z1 * 2.0f) + 1;
    const int top = LT_FIELD - 1;
    a0 = a0 < 0 ? 0 : a0 > top ? top : a0;  a1 = a1 < 0 ? 0 : a1 > top ? top : a1;
    b0 = b0 < 0 ? 0 : b0 > top ? top : b0;  b1 = b1 < 0 ? 0 : b1 > top ? top : b1;
    for (int z = b0; z <= b1; z++)
        for (int x = a0; x <= a1; x++)
            if (g_ltField[z * LT_FIELD + x]) return true;
    return false;
}

/* The lists a pass was given, as it set them for the whole screen. Any may be empty. */
struct LtLists {
    int nl; const float *lp, *lc, *gp;         /* fires and flashes, and the flashes' flames */
    int ns; const float *sa, *sb, *sc;         /* vehicle lamps */
    float tibLight, tibFog;                    /* the field's two strengths */
};
struct LtTile { unsigned long long lamps; unsigned lights; int tib; };

/* fx_fullscreen_quad for a pass that has these lists. The program is bound, its other
   uniforms set and the target bound, as for the quad. */
static void light_tiles_draw(GLuint prog, int w, int h, const float vp[16], const float inv[16],
                             const float eye[3], const LtLists& L)
{
    static int on = -1;
    if (on < 0) { const char* e = getenv("OPENCNC3D_LIGHT_TILES"); on = !(e && *e == '0'); }
    const bool tib = L.tibLight > 0.0f || L.tibFog > 0.0f;
    if (!on || (!L.nl && !L.ns && !tib) || L.nl > 32 || L.ns > 64) { fx_fullscreen_quad(); return; }

    LtRect light[32], lamp[64];
    for (int i = 0; i < L.nl; i++) light[i] = lt_ball(vp, L.lp + i * 4, fabsf(L.lp[i * 4 + 3]));
    for (int i = 0; i < L.ns; i++) lamp[i] = lt_ball(vp, L.sa + i * 4, fabsf(L.sa[i * 4 + 3]));

    /* Edges on even pixels, so no two-by-two block the shader takes a slope over is split. */
    int ex[LT_COLS + 1], ey[LT_ROWS + 1];
    for (int x = 0; x <= LT_COLS; x++) ex[x] = x == LT_COLS ? w : w * x / LT_COLS & ~1;
    for (int y = 0; y <= LT_ROWS; y++) ey[y] = y == LT_ROWS ? h : h * y / LT_ROWS & ~1;
    LtTile tile[LT_ROWS][LT_COLS];
    memset(tile, 0, sizeof tile);
    for (int y = 0; y < LT_ROWS; y++)
        for (int x = 0; x < LT_COLS; x++) {
            LtTile& t = tile[y][x];
            const LtRect r = { (float)ex[x] / w, (float)ey[y] / h, (float)ex[x + 1] / w, (float)ey[y + 1] / h };
            for (int i = 0; i < L.nl; i++) if (lt_meets(light[i], r)) t.lights |= 1u << i;
            for (int i = 0; i < L.ns; i++) if (lt_meets(lamp[i], r)) t.lamps |= 1ull << i;
            t.tib = tib && lt_over_field(inv, eye, r) ? 1 : 0;
        }

    bool done[LT_ROWS][LT_COLS] = { { false } };
    LtTile now = { 0, 0, 1 };   /* what the program holds; the lists are sent by the first draw */
    bool first = true;
    glEnable(GL_SCISSOR_TEST);
    for (int y = 0; y < LT_ROWS; y++)
        for (int x = 0; x < LT_COLS; x++) {
            if (done[y][x]) continue;
            const LtTile t = tile[y][x];
            #define LT_SAME(yy, xx) (!done[yy][xx] && tile[yy][xx].lamps == t.lamps \
                                     && tile[yy][xx].lights == t.lights && tile[yy][xx].tib == t.tib)
            int x1 = x + 1, y1 = y + 1;
            while (x1 < LT_COLS && LT_SAME(y, x1)) x1++;
            for (; y1 < LT_ROWS; y1++) {
                int k = x;
                while (k < x1 && LT_SAME(y1, k)) k++;
                if (k < x1) break;
            }
            #undef LT_SAME
            for (int yy = y; yy < y1; yy++) for (int xx = x; xx < x1; xx++) done[yy][xx] = true;

            float a[64 * 4], b[64 * 4], c[64 * 4];
            if (L.nl && (first || t.lights != now.lights)) {
                int k = 0;
                for (int j = 0; j < L.nl; j++) {
                    if (!(t.lights >> j & 1u)) continue;
                    memcpy(a + k * 4, L.lp + j * 4, 16); memcpy(b + k * 4, L.lc + j * 4, 16);
                    if (L.gp) memcpy(c + k * 4, L.gp + j * 4, 16);
                    k++;
                }
                fx_set1i(prog, "uNLights", k);
                if (k) {
                    fx_set4fv(prog, "uLightPos", k, a); fx_set4fv(prog, "uLightCol", k, b);
                    if (L.gp) fx_set4fv(prog, "uGlintPos", k, c);
                }
            }
            if (L.ns && (first || t.lamps != now.lamps)) {
                int k = 0;
                for (int j = 0; j < L.ns; j++) {
                    if (!(t.lamps >> j & 1ull)) continue;
                    memcpy(a + k * 4, L.sa + j * 4, 16); memcpy(b + k * 4, L.sb + j * 4, 16);
                    memcpy(c + k * 4, L.sc + j * 4, 16);
                    k++;
                }
                fx_set1i(prog, "uNSpots", k);
                if (k) {
                    fx_set4fv(prog, "uSpotA", k, a); fx_set4fv(prog, "uSpotB", k, b);
                    fx_set4fv(prog, "uSpotC", k, c);
                }
            }
            if (tib && t.tib != now.tib) {
                fx_set1f(prog, "uTibLight", t.tib ? L.tibLight : 0.0f);
                fx_set1f(prog, "uTibFog", t.tib ? L.tibFog : 0.0f);
            }
            now = t; first = false;
            glScissor(ex[x], ey[y], ex[x1] - ex[x], ey[y1] - ey[y]);
            fx_fullscreen_quad();
        }
    glDisable(GL_SCISSOR_TEST);
}
#endif
