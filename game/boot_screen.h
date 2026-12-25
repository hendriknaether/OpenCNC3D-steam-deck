/* ====================================================================================
 *  boot_screen.h -- what stands on the screen while a mission loads.
 *
 *  Loading takes seconds and used to leave the window black, which on a handheld reads as
 *  a crash. The mission's name and a bar take its place. The loader runs on the thread that
 *  draws, so the bar moves where it is told to: boot_screen(share) at the loader's own
 *  steps, the share of the loading that is behind it then. The shares are a Steam
 *  Deck's, measured (OPENCNC3D_BOOT_TIMES=1 prints the times), not counted.
 *
 *  A run no player looks at (confine_automated) never shows it. OPENCNC3D_BOOT_SCREEN=0
 *  leaves the window black as it was.
 * ==================================================================================== */

static struct BootScreen {
    SDL_Window* win;                /* NULL: not shown                                    */
    char   title[96];
    float  done;
    double began, shown;            /* ms                                                 */
} g_bs;

static double bs_now(void)
{
    return 1000.0 * (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
}

/* SCG10EA and its like: the campaigns' files name no mission, but the code says which. */
static void bs_number(const char* scen)
{
    const char* side = NULL;
    int n = 0;
    char who = 0;
    if (sscanf(scen, "SC%c%2d", &who, &n) != 2 || n < 1) return;
    if (g_raModule) side = who == 'G' ? "Allied" : who == 'U' ? "Soviet" : NULL;
    else            side = who == 'G' ? "GDI" : who == 'B' ? "Nod" : NULL;
    if (side && n <= (g_raModule ? 14 : who == 'G' ? 15 : 13))
        snprintf(g_bs.title, sizeof g_bs.title, "%s mission %d", side, n);
}

/* [Basic] Name= of the mission's own file, which is what its author called it. */
static void bs_title(const GameOpts* o)
{
    g_bs.title[0] = 0;
    if (!o->scen || !*o->scen) return;
    char path[1024], line[256];
    const char* dir = o->dir ? o->dir : "";
    const size_t n = strlen(dir);
    snprintf(path, sizeof path, "%s%s%s.INI", dir, n && dir[n - 1] != '/' ? "/" : "", o->scen);
    FILE* f = fopen(path, "rb");
    if (!f) return;
    bool basic = false;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == '[') { if (basic) break; basic = !SDL_strncasecmp(line, "[Basic]", 7); continue; }
        if (!basic || SDL_strncasecmp(line, "Name=", 5)) continue;
        snprintf(g_bs.title, sizeof g_bs.title, "%s", line + 5);
        break;
    }
    fclose(f);
    /* the panel font has plain letters only, and a name in another script none at all */
    for (const char* p = g_bs.title; *p; p++)
        if ((unsigned char)*p < 32 || (unsigned char)*p > 126) { g_bs.title[0] = 0; break; }
}

static void bs_rect(float x0, float y0, float x1, float y1)
{
    glBegin(GL_QUADS);
    glVertex2f(x0, y0); glVertex2f(x1, y0); glVertex2f(x1, y1); glVertex2f(x0, y1);
    glEnd();
}

static void bs_draw(void)
{
    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(g_bs.win, &w, &h);
    if (w < 64 || h < 64) return;
    const float u = std::max(1.0f, (float)h / 800.0f), scale = 2.0f * u;
    const float half = std::min((float)w * 0.4f, 260.0f * u), cx = floorf(w * 0.5f), cy = floorf(h * 0.5f);
    const char* t = g_bs.title[0] ? g_bs.title : "Loading";

    /* the loader is in the middle of its own work: every bit of state goes back */
    GLint prog = 0, fbo = 0, unit = 0;
    if (fx_glUseProgram)      glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    if (fx_glBindFramebuffer) glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    if (fx_glUseProgram)      fx_glUseProgram(0);
    if (fx_glBindFramebuffer) fx_glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    glViewport(0, 0, w, h);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_CULL_FACE); glDisable(GL_LIGHTING); glDisable(GL_FOG);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    begin_overlay(w, h);
    glDisable(GL_BLEND);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    const float tw = ef_textb_w(t, scale);
    if (tw < (float)w * 0.9f) ef_textb(floorf(cx - tw * 0.5f), cy - 34.0f * u, t, scale, 0.86f, 0.90f, 0.92f);
    glDisable(GL_TEXTURE_2D);
    glColor4f(0.16f, 0.18f, 0.18f, 1.0f);
    bs_rect(cx - half, cy, cx + half, cy + floorf(4.0f * u));
    glColor4f(0.36f, 1.00f, 0.42f, 1.0f);           /* the selection frame's green */
    bs_rect(cx - half, cy, cx - half + 2.0f * half * g_bs.done, cy + floorf(4.0f * u));
    end_overlay();
    glPopAttrib();
    glActiveTexture((GLenum)unit);
    if (fx_glBindFramebuffer) fx_glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fbo);
    if (fx_glUseProgram)      fx_glUseProgram((GLuint)prog);
    SDL_GL_SwapWindow(g_bs.win);
}

static void boot_screen(float share)
{
    static const bool times = getenv("OPENCNC3D_BOOT_TIMES") != NULL;
    const double now = bs_now();
    if (times && g_bs.began > 0.0) printf("BOOTTIME|%.0f ms|share=%.2f\n", now - g_bs.began, share);
    if (!g_bs.win) return;
    if (share > g_bs.done) g_bs.done = share > 1.0f ? 1.0f : share;
    if (now - g_bs.shown < 60.0) return;    /* a swap may wait for the screen */
    bs_draw();
    g_bs.shown = bs_now();
}

static void boot_screen_begin(SDL_Window* win, const GameOpts* o)
{
    const char* env = getenv("OPENCNC3D_BOOT_SCREEN");
    g_bs.began = bs_now();
    g_bs.shown = -1e9;
    g_bs.done = 0.0f;
    g_bs.win = NULL;
    if (!win || !o || g_bootAutomated || (env && !strcmp(env, "0"))) return;
    bs_title(o);
    if (!g_bs.title[0] && o->scen && !o->skirmish && !o->edit) bs_number(o->scen);
    g_bs.win = win;
    boot_screen(0.0f);
}

/* The mission draws from here on, or a refused start's reason does. */
static void boot_screen_end(void)
{
    boot_screen(0.86f);             /* the first picture takes the rest */
    g_bs.win = NULL;
    g_bs.began = 0.0;
}
