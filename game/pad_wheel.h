/* ====================================================================================
 *  pad_wheel.h -- what is ON the controller's two wheels, and what choosing it does.
 *  Included by pad_mod.h. When a wheel opens and which slice the stick points at is
 *  pad_core.h's business.
 *
 *  NOTHING NEW CAN BE ORDERED HERE. Every slice ends in the function its key or its
 *  sidebar button already ends in, so the wheel cannot disagree with the mouse.
 * ==================================================================================== */

/* ---- orders ------------------------------------------------------------------------ */
enum { PWO_FIRE = 0, PWO_GUARD, PWO_STOP, PWO_SCATTER, PWO_DEPLOY, PWO_SELL, PWO_REPAIR, PWO_BASE };
static const char* const PWO_NAME[PAD_SLICES] =
    { "ATTACK HERE", "GUARD", "STOP", "SCATTER", "DEPLOY", "SELL", "REPAIR", "BASE" };
static const char* const PWO_HELP[PAD_SLICES] = {
    "FIRE AT THE POINTER EVEN AT BARE GROUND", "HOLD THIS PLACE", "DROP ALL ORDERS",
    "SPREAD OUT", "UNFOLD OR UNLOAD", "CHOOSE BUILDINGS TO SELL",
    "CHOOSE BUILDINGS TO REPAIR", "GO TO THE CONSTRUCTION YARD" };

/* DEPLOY is a click on the unit itself, which a stick finds hard and which the unit may
   not even be on screen for. The engine says whether it would: ACTION_SELF yes, 21 not
   here, anything else that this is no such unit. It answers for ONE selected object. */
static int pw_deploy_probe(int* cx, int* cy, int* px, int* py)
{
    if (g_selCount != 1 || !BrainProbe || !BrainInput) return -1;
    for (size_t i = 0; i < g_objects.size(); i++) {
        const SimObject& o = g_objects[i];
        if (!is_selected(o)) continue;
        if (o.kind == K_BUILDING || !engine_pixels_for_cell(o.tcx, o.tcy, px, py)) return -1;
        *cx = o.tcx; *cy = o.tcy;
        return BrainProbe(*px, *py);
    }
    return -1;
}

static void pw_deploy(void)
{
    int cx, cy, px, py;
    const int probe = pw_deploy_probe(&cx, &cy, &px, &py);
    printf("PADWHEEL|deploy|probe=%d\n", probe);
    if (probe == 21) { say_cannot_deploy(); return; }
    if (probe != CUR_ACTION_SELF) return;
    amq_reset_selection("deploy");
    BrainInput(INPUT_REQUEST_SPECIAL_KEYS, 0, 0, 0, 0, 0, 0);
    BrainInput(INPUT_REQUEST_COMMAND_AT_POSITION, 0, 0, px, py, 0, 0);
    if (g_orderMarksOn) add_order_mark(cx, cy, 0);
}

static bool pw_order_on(int slice, bool on_map, int deploy)
{
    const bool units = g_selCount > 0 && !selection_is_buildings();
    switch (slice) {
    case PWO_FIRE:   return units && on_map && !click_mode_active();
    case PWO_GUARD: case PWO_STOP: case PWO_SCATTER: return units;
    case PWO_DEPLOY: return deploy == CUR_ACTION_SELF || deploy == 21;
    case PWO_SELL:   return g_sbState.valid && g_sbState.sellEnabled && !g_sbSpectator;
    case PWO_REPAIR: return g_sbState.valid && g_sbState.repairEnabled && !g_sbSpectator;
    default:         return true;
    }
}

static void pw_order(int slice, float c, float r, bool add, int w, int h)
{
    const bool on_map = pad_on_map(c, r, w, h);
    if (slice < 0 || slice >= PAD_SLICES) return;
    printf("PADWHEEL|order|%s\n", PWO_NAME[slice]);
    if (slice == PWO_DEPLOY) { pw_deploy(); return; }
    if (!pw_order_on(slice, on_map, -1)) return;
    switch (slice) {
    case PWO_FIRE:    ui_click_action(c, r, w, h, add, true, false, false); break;
    case PWO_GUARD:   ui_guard(); break;
    case PWO_STOP:    ui_stop(); break;
    case PWO_SCATTER: ui_scatter(); break;
    case PWO_SELL:    sb_cancel_placement(); sb_toggle_sell(); break;
    case PWO_REPAIR:  sb_cancel_placement(); sb_toggle_repair(); break;
    case PWO_BASE:    ui_base_jump(w, h); break;
    }
}

/* ---- building ---------------------------------------------------------------------- *
 * PAGES OF EIGHT, one or more per category, in the order the sidebar shows them. They are
 * taken down when the wheel opens and stand still until it closes: an item that appears
 * or goes meanwhile must not slide another one under the thumb. Kept by identity, never by
 * place in the strip, for the reason the build queue gives (cnc_sidebar.h). */
struct PwItem { std::pair<int,int> key; char name[16]; };
struct PwPage { int cat, part, parts; std::vector<PwItem> item; };
static std::vector<PwPage> g_pwPages;
static int g_pwPage = 0;
static int g_pwCat = 0, g_pwPart = 0;       /* the page last looked at, to open there again */
enum { PW_SPECIALS = SB_QCATS };
static const char* const PW_TITLE[SB_QCATS + 1] =
    { "STRUCTURES", "INFANTRY", "VEHICLES", "AIRCRAFT", "SHIPS", "SPECIAL WEAPONS" };

static void pw_order_of(int cat, std::vector<int>* out)
{
    const int was = g_ehCategory;
    out->clear();
    if (cat != PW_SPECIALS && eh_enabled()) {
        g_ehCategory = cat;
        eh_refresh();
        for (size_t i = 0; i < g_ehItems.size(); i++)
            if (g_ehItems[i].engine >= 0) out->push_back(g_ehItems[i].engine);
        g_ehCategory = was;
        eh_refresh();
    } else for (size_t i = 0; i < g_sbState.entry.size(); i++) out->push_back((int)i);
    for (size_t i = 0; i < out->size(); ) {
        const SbEntry& e = g_sbState.entry[(*out)[i]];
        if ((e.type == SPECIAL ? (int)PW_SPECIALS : sb_qcat(e)) == cat) i++;
        else out->erase(out->begin() + i);
    }
}

static void pw_open(void)
{
    std::vector<int> idx;
    int ready = -1, last = -1;
    g_pwPages.clear();
    g_pwPage = 0;
    if (!g_sbState.valid || g_sbSpectator || g_sb.GunPlayers) return;
    for (int cat = 0; cat <= PW_SPECIALS; cat++) {
        pw_order_of(cat, &idx);
        const int parts = ((int)idx.size() + PAD_SLICES - 1) / PAD_SLICES;
        for (int part = 0; part < parts; part++) {
            PwPage p;
            p.cat = cat; p.part = part; p.parts = parts;
            for (int k = part * PAD_SLICES; k < (int)idx.size() && k < (part + 1) * PAD_SLICES; k++) {
                const SbEntry& e = g_sbState.entry[idx[k]];
                PwItem it;
                it.key = std::make_pair(e.btype, e.bid);
                snprintf(it.name, sizeof it.name, "%s", e.name);
                p.item.push_back(it);
                if (e.completed && e.type == BUILDING_TYPE) ready = (int)g_pwPages.size();
            }
            if (cat == g_pwCat && (last < 0 || part == g_pwPart)) last = (int)g_pwPages.size();
            g_pwPages.push_back(p);
        }
    }
    /* a building waiting to be put down is what R1 is for right now */
    g_pwPage = ready >= 0 ? ready : last >= 0 ? last : 0;
}

static void pw_turn(int by)
{
    const int n = (int)g_pwPages.size();
    if (n < 1) return;
    g_pwPage = ((g_pwPage + by) % n + n) % n;
    g_pwCat = g_pwPages[g_pwPage].cat;
    g_pwPart = g_pwPages[g_pwPage].part;
}

static const PwItem* pw_item(int slice)
{
    if (g_pwPage < 0 || g_pwPage >= (int)g_pwPages.size() || slice < 0) return NULL;
    const PwPage& p = g_pwPages[g_pwPage];
    return slice < (int)p.item.size() ? &p.item[slice] : NULL;
}

/* A press on the item's picture in the sidebar, left or right. */
static void pw_build(int slice, bool undo)
{
    const PwItem* it = pw_item(slice);
    const int i = it ? sb_find_key(it->key) : -1;
    printf("PADWHEEL|build|%s|%s\n", it ? it->name : "-", i < 0 ? "gone" : undo ? "undo" : "do");
    if (i < 0) return;
    const bool aims = !undo && g_sbState.entry[i].completed
                   && (g_sbState.entry[i].type == BUILDING_TYPE || g_sbState.entry[i].type == SPECIAL);
    g_pwCat = g_pwPages[g_pwPage].cat;
    g_pwPart = g_pwPages[g_pwPage].part;
    if (aims) {                         /* the pointer has a job now: out of its way */
        if (g_sbRepairOn) sb_toggle_repair();
        if (g_sbSellOn) sb_toggle_sell();
        if (g_amArmed) am_set(false, "building");
        pad_wheel_close();
    }
    sb_item_press(i, undo);
}

/* ---- drawing ------------------------------------------------------------------------ */
static int g_pwForce = 0, g_pwForceSlice = -1;  /* the script's: a wheel held open to be seen */
static int g_pwDeploy = -1;                     /* pw_deploy_probe, asked when it opened */
static bool g_pwOnMap = false;

static void pw_text(float cx, float y, const char* s, float k, float r, float g, float b)
{
    sb_text(cx - sb_text_w(s, k) * 0.5f, y, s, k, r, g, b);
}

/* Words onto lines no wider than `max` letters; answers the y below the last one. */
static float pw_lines(float cx, float y, const char* s, int max, float k, float r, float g, float b)
{
    char line[48] = "";
    if (max > (int)sizeof line - 1) max = (int)sizeof line - 1;
    while (*s) {
        const int n = (int)strcspn(s, " "), have = (int)strlen(line);
        if (have && have + 1 + n > max) {
            pw_text(cx, y, line, k, r, g, b);
            y += 11.0f * k;
            line[0] = 0;
        }
        snprintf(line + strlen(line), sizeof line - strlen(line), "%s%.*s", line[0] ? " " : "", n, s);
        s += n;
        while (*s == ' ') s++;
    }
    if (line[0]) { pw_text(cx, y, line, k, r, g, b); y += 11.0f * k; }
    return y;
}

static void pw_tile(float x0, float y0, float x1, float y1, float t, bool on, bool lit)
{
    if (lit) sb_rect(x0 - t * 2, y0 - t * 2, x1 + t * 2, y1 + t * 2, 1.0f, 0.86f, 0.35f, 1.0f);
    else     sb_rect(x0 - t, y0 - t, x1 + t, y1 + t, 0.63f, 0.53f, 0.32f, on ? 0.9f : 0.35f);
    sb_rect(x0, y0, x1, y1, lit ? 0.24f : 0.085f, lit ? 0.20f : 0.08f, lit ? 0.10f : 0.075f, 0.95f);
}

/* The picture of slot `s`, composed again only when something it shows has changed. */
static GLuint pw_picture(int s, const char* name, const SbEntry* e)
{
    static GLuint tex[PAD_SLICES];
    static std::vector<unsigned char> had[PAD_SLICES];
    static unsigned gen = 0;
    static HudKey key;
    static unsigned char px[64 * 48 * 4];
    if (gen != g_hudGen) { for (int i = 0; i < PAD_SLICES; i++) had[i].clear(); gen = g_hudGen; }
    key.clear();
    eh_cameo_key(key, name, e);
    if (tex[s] && had[s] == key.b) return tex[s];
    eh_cameo(px, name, e);
    if (!tex[s]) glGenTextures(1, &tex[s]);
    glBindTexture(GL_TEXTURE_2D, tex[s]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 48, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    had[s] = key.b;
    return tex[s];
}

/* What the hub says under an item's name. */
static void pw_status(const SbEntry& e, char* out, size_t n)
{
    const int queued = sb_queued(e);
    if (e.type == SPECIAL)
        snprintf(out, n, e.completed ? "READY" : "%d%% CHARGED", (int)(e.progress * 100.0f));
    else if (e.completed) snprintf(out, n, "READY");
    else if (e.onHold) snprintf(out, n, "ON HOLD %d%%", (int)(e.progress * 100.0f));
    else if (e.constructing) snprintf(out, n, queued ? "%d%%  +%d" : "%d%%", (int)(e.progress * 100.0f), queued);
    else if (queued) snprintf(out, n, "$%d  +%d", e.cost, queued);
    else snprintf(out, n, "$%d", e.cost);
}

static void pad_draw_wheel(int w, int h)
{
    int slice = -1, wheel = pad_wheel(&slice);
    if (g_pwForce) { wheel = g_pwForce; slice = g_pwForceSlice; }
    if (!wheel) return;
    /* All of it in 1/400ths of the height: at the Deck's 800 every picture is exactly
       doubled and the letters stand 22 pixels high. */
    const float s = (float)h / 400.0f;
    const float k = s < 1.5f ? 1.0f : floorf(s + 0.5f), t = s < 2.0f ? 1.0f : floorf(s * 0.5f + 0.5f);
    const float R = 108.0f * s, hw = 32.0f * s, hh = (wheel == PADW_BUILD ? 24.0f : 18.0f) * s;
    const float cx = floorf(sb_tactical_right(w, h) * 0.5f), cy = floorf((float)h * 0.48f);
    const bool build = wheel == PADW_BUILD;
    begin_overlay(w, h);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_TEXTURE_2D);
    glColor4f(0.0f, 0.0f, 0.0f, 0.55f);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= 64; i++) {
        const float a = (float)i * 6.2831853f / 64.0f;
        glVertex2f(cx + cosf(a) * R * 1.55f, cy + sinf(a) * R * 1.55f);
    }
    glEnd();

    for (int i = 0; i < PAD_SLICES; i++) {
        const float a = (float)i * 6.2831853f / (float)PAD_SLICES;
        const float x = floorf(cx + sinf(a) * R), y = floorf(cy - cosf(a) * R);
        const bool lit = i == slice;
        if (!build) {
            const bool on = pw_order_on(i, g_pwOnMap, g_pwDeploy);
            const bool two = strchr(PWO_NAME[i], ' ') != NULL;
            const bool held = (i == PWO_SELL && g_sbSellOn) || (i == PWO_REPAIR && g_sbRepairOn);
            pw_tile(x - hw, y - hh, x + hw, y + hh, t, on, lit);
            pw_lines(x, y - (two ? 11.0f : 5.5f) * k, PWO_NAME[i], 8, k,
                     on ? 1.0f : 0.42f, on ? 0.93f : 0.40f, on ? (held ? 0.2f : 0.78f) : 0.38f);
            continue;
        }
        const PwItem* it = pw_item(i);
        if (!it) continue;
        const int at = sb_find_key(it->key);
        const SbEntry* e = at >= 0 ? &g_sbState.entry[at] : NULL;
        pw_tile(x - hw, y - hh, x + hw, y + hh, t, e != NULL, lit);
        const GLuint tex = pw_picture(i, it->name, e);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0); glVertex2f(x - hw, y - hh);
        glTexCoord2f(1, 0); glVertex2f(x + hw, y - hh);
        glTexCoord2f(1, 1); glVertex2f(x + hw, y + hh);
        glTexCoord2f(0, 1); glVertex2f(x - hw, y + hh);
        glEnd();
        glDisable(GL_TEXTURE_2D);
        const int queued = e ? sb_queued(*e) : 0;
        if (queued > 0) {
            char n[8];
            snprintf(n, sizeof n, "+%d", queued);
            const float nw = sb_text_w(n, k);
            sb_rect(x + hw - nw - 2 * k, y - hh, x + hw, y - hh + 11.0f * k, 0, 0, 0, 0.8f);
            sb_text(x + hw - nw - k, y - hh, n, k, 1.0f, 0.93f, 0.4f);
        }
    }

    /* the hub: what is pointed at, and below the ring what the buttons do */
    const int wide = (int)(2.0f * (R - hw) / (8.0f * k)) - 1;
    char line[72];
    float y = cy - 28.0f * k;
    if (build) {
        if (g_pwPages.empty()) pw_lines(cx, cy - 11.0f * k, "NOTHING TO BUILD", wide, k, 0.8f, 0.75f, 0.6f);
        else {
            const PwPage& p = g_pwPages[g_pwPage];
            if (p.parts > 1) snprintf(line, sizeof line, "%s %d/%d", PW_TITLE[p.cat], p.part + 1, p.parts);
            else snprintf(line, sizeof line, "%s", PW_TITLE[p.cat]);
            pw_lines(cx, cy - 46.0f * k, line, wide, k, 0.95f, 0.80f, 0.42f);
            const PwItem* it = pw_item(slice);
            if (it) {
                const int at = sb_find_key(it->key);
                const char* title = sb_title_for(sb_art_name(it->name));
                y = pw_lines(cx, cy - 16.0f * k, title ? title : it->name, wide, k, 1.0f, 1.0f, 1.0f);
                if (at >= 0) pw_status(g_sbState.entry[at], line, sizeof line);
                else snprintf(line, sizeof line, "NOT AVAILABLE");
                pw_lines(cx, y + 2.0f * k, line, wide, k, 0.55f, 0.95f, 0.5f);
            }
        }
        const PwItem* it = pw_item(slice);
        const int at = it ? sb_find_key(it->key) : -1;
        const bool ready = at >= 0 && g_sbState.entry[at].completed;
        snprintf(line, sizeof line, "%s  X CANCEL  B CLOSE%s", ready ? "A PLACE" : "A BUILD",
                 g_pwPages.size() > 1 ? "  D-PAD PAGE" : "");
    } else {
        if (slice >= 0 && slice < PAD_SLICES) {
            y = pw_lines(cx, y, PWO_NAME[slice], wide, k, 1.0f, 1.0f, 1.0f);
            pw_lines(cx, y + 2.0f * k, PWO_HELP[slice], wide, k, 0.75f, 0.72f, 0.62f);
        }
        snprintf(line, sizeof line, "LET GO TO ORDER   B CLOSE");
    }
    const float lw = sb_text_w(line, k) * 0.5f + 6.0f * k, ly = floorf(cy + R + 24.0f * s + 10.0f * k);
    sb_rect(cx - lw, ly - 3.0f * k, cx + lw, ly + 14.0f * k, 0, 0, 0, 0.75f);
    pw_text(cx, ly, line, k, 0.85f, 0.80f, 0.65f);
    glDisable(GL_BLEND);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    end_overlay();
}

/* When a wheel has just opened: what is on it, and what of it can be had. */
static void pw_opened(int wheel, float c, float r, int w, int h)
{
    int a, b, x, y;
    if (wheel == PADW_BUILD) { pw_open(); return; }
    g_pwOnMap = pad_on_map(c, r, w, h);
    g_pwDeploy = pw_deploy_probe(&a, &b, &x, &y);
}

/* padwheel order SLICE [do] | padwheel build PAGE SLICE [do|undo] | padwheel off
   A script has no sticks: this holds a wheel open to be photographed, and chooses. The
   order wheel's pointer is the cursor's last place. */
static void pad_script(const char* arg, int w, int h)
{
    char what[8] = "", act[8] = "";
    int a = -1, b = -1;
    if (sscanf(arg, "%7s", what) == 1 && !strcmp(what, "order") && sscanf(arg, "%*s %d %7s", &a, act) >= 1) {
        pw_opened(g_pwForce = PADW_ORDER, g_mouseScrC, g_mouseScrR, w, h);
        g_pwForceSlice = a;
        printf("PADWHEEL|show|order|on=");
        for (int i = 0; i < PAD_SLICES; i++) printf("%d", pw_order_on(i, g_pwOnMap, g_pwDeploy) ? 1 : 0);
        printf("\n");
        if (!strcmp(act, "do")) { g_pwForce = 0; pw_order(a, g_mouseScrC, g_mouseScrR, false, w, h); }
    } else if (!strcmp(what, "build") && sscanf(arg, "%*s %d %d %7s", &a, &b, act) >= 2) {
        sb_poll();
        pw_open();
        g_pwForce = PADW_BUILD;
        g_pwForceSlice = b;
        if (a >= 0 && a < (int)g_pwPages.size()) g_pwPage = a;
        for (size_t p = 0; p < g_pwPages.size(); p++) {
            printf("PADWHEEL|page|%d%s|%s|%d/%d|", (int)p, (int)p == g_pwPage ? "*" : "",
                   PW_TITLE[g_pwPages[p].cat], g_pwPages[p].part + 1, g_pwPages[p].parts);
            for (size_t i = 0; i < g_pwPages[p].item.size(); i++)
                printf("%s%s", i ? "," : "", g_pwPages[p].item[i].name);
            printf("\n");
        }
        if (act[0]) pw_build(b, !strcmp(act, "undo"));
    } else g_pwForce = 0;
    fflush(stdout);
}
