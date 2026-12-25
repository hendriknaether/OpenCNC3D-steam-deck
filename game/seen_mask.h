/* ====================================================================================
 *  seen_mask.h -- no light is worked out for pixels nobody sees.
 *
 *  The resolve multiplies the picture by one minus the shroud, so where the shroud is whole
 *  the result is black whatever the passes before it did. They did it all the same: early in
 *  a mission most of the screen is unexplored, and it was lit, occluded, fogged and made to
 *  reflect like the rest.
 *
 *  Once a frame the mask the resolve will use is looked at in blocks of 8x8 pixels. A block
 *  is left out when it and every block round it are wholly covered: the margin is for what
 *  is still seen and looks round itself (the occlusion's blur). The answer is written as a
 *  depth buffer, zero where nothing is to be drawn, and the full screen passes borrow it and
 *  draw at a half with the depth test on. A graphics chip turns down whole blocks that way
 *  before a shader starts, which testing the mask inside each shader would not do.
 *
 *  Only a shroud that ends in black counts (fow_final 1). OPENCNC3D_SEEN_MASK=0 turns it off.
 *
 *  THE SIDEBAR COVERS THE PICTURE TOO, an eighth of it on a Steam Deck, all through a mission.
 *  Where its own texture is opaque the same is done, once it has stopped sliding
 *  (eh_bar_covers, cnc_sidebar_enhanced.h). The margin is wider there: what bloom carries out
 *  from under it is to stay, and so is the strip the drawer's first step uncovers.
 *  OPENCNC3D_SEEN_BAR=0 leaves the sidebar out.
 * ==================================================================================== */
#ifndef OPENCNC3D_SEEN_MASK_H
#define OPENCNC3D_SEEN_MASK_H

enum { SEEN_BLOCK = 8 };
static FxRT g_seenBlocks, g_seenDepth[2];        /* the blocks; the depth, whole size and half */
static GLuint g_seenPBlocks = 0, g_seenPDepth = 0;
struct SeenBar { GLuint tex; float x0, y0, x1, y1, u, v; };   /* in the picture, 0..1 from its lower left */
static SeenBar g_seenBar = {};
static bool g_seenTried = false, g_seenOn = false, g_seenDrawing = false;

static const char* SEEN_BLOCKS_FS =
    "#version 120\n"
    "uniform sampler2D uMask;\n"
    "uniform vec2 uSize;\n"
    "uniform sampler2D uBar;\n"
    "uniform vec4 uBarAt;\n"       /* where a place in the picture is in the bar: scale, shift */
    "uniform vec2 uBarEnd;\n"
    "uniform float uMasked;\n"
    "float bar(vec2 p){\n"
    " vec2 t=p*uBarAt.xy+uBarAt.zw;\n"
    " return t.x>0.0&&t.y>0.0&&t.x<uBarEnd.x&&t.y<uBarEnd.y?texture2D(uBar,t).a:0.0;\n"
    "}\n"
    "void main(){\n"
    /* each tap is the mean of four pixels: 144 of them are the block and the eight round it */
    " vec2 at=floor(gl_FragCoord.xy)*8.0-7.0;\n"
    " float least=uMasked;\n"
    /* its middle first: where that is in sight there is nothing to ask */
    " vec2 mid=(at+11.0)/uSize;\n"
    " if(least>0.0)least=texture2D(uMask,mid).r;\n"
    " if(least>0.9999)for(int y=0;y<12;y++)for(int x=0;x<12;x++)\n"
    "  least=min(least,texture2D(uMask,(at+2.0*vec2(float(x),float(y)))/uSize).r);\n"
    " if(uBarEnd.x>0.0&&least<=0.9999&&bar(mid)>0.9999){\n"
    "  float whole=1.0;\n"
    "  for(int y=0;y<12;y++)for(int x=0;x<12;x++)\n"
    "   whole=min(whole,bar((at+2.0*vec2(float(x),float(y)))/uSize));\n"
    /* and to the left, where the picture goes on, in wider steps (past the edge counts as covered) */
    "  for(int y=-3;y<=3;y++)for(int x=1;x<=4;x++)\n"
    "   whole=min(whole,bar(clamp((at+12.0+vec2(-10.0*float(x),10.0*float(y)))/uSize,0.5/uSize,1.0-0.5/uSize)));\n"
    "  least=max(least,whole);\n"
    " }\n"
    " gl_FragColor=vec4(least>0.9999?1.0:0.0);\n"
    "}\n";
static const char* SEEN_DEPTH_FS =
    "#version 120\n"
    "uniform sampler2D uBlocks;\n"
    "uniform vec2 uCount;\n"
    "uniform float uPerBlock;\n"
    "void main(){\n"
    " gl_FragDepth=texture2D(uBlocks,(floor(gl_FragCoord.xy/uPerBlock)+0.5)/uCount).r>0.5?0.0:1.0;\n"
    "}\n";

static void seen_shutdown(void)
{
    fx_rt_free(&g_seenBlocks);
    for (int i = 0; i < 2; i++) fx_rt_free(&g_seenDepth[i]);
    if (g_seenPBlocks) fx_glDeleteProgram(g_seenPBlocks);
    if (g_seenPDepth) fx_glDeleteProgram(g_seenPDepth);
    g_seenPBlocks = g_seenPDepth = 0; g_seenTried = g_seenOn = g_seenDrawing = false;
}

/* The mask of this frame, for targets of w by h and of half that. Texture unit 0 is current. */
static void seen_build(int w, int h, bool masked, GLuint mask)
{
    static int wanted = -1;
    g_seenOn = false;
    if (wanted < 0) { const char* e = getenv("OPENCNC3D_SEEN_MASK"); wanted = !(e && *e == '0'); }
    static int barWanted = -1;
    if (barWanted < 0) { const char* e = getenv("OPENCNC3D_SEEN_BAR"); barWanted = !(e && *e == '0'); }
    const SeenBar bar = g_seenBar;
    g_seenBar.tex = 0;                           /* good for one frame */
    const bool barOn = barWanted && bar.tex && bar.x1 > bar.x0 && bar.y1 > bar.y0;
    if (!wanted || (!masked && !barOn)) return;
    if (!g_seenTried) {
        g_seenTried = true;
        g_seenPBlocks = fx_program(SEEN_BLOCKS_FS, "seen-blocks");
        g_seenPDepth = fx_program(SEEN_DEPTH_FS, "seen-depth");
    }
    if (!g_seenPBlocks || !g_seenPDepth) return;
    const int bw = (w + SEEN_BLOCK - 1) / SEEN_BLOCK, bh = (h + SEEN_BLOCK - 1) / SEEN_BLOCK;
    if (!fx_rt_init(&g_seenBlocks, bw, bh, FX_RT_COLOUR, GL_NEAREST)
        || !fx_rt_init(&g_seenDepth[0], w, h, FX_RT_DEPTH, GL_NEAREST)
        || !fx_rt_init(&g_seenDepth[1], (w + 1) / 2, (h + 1) / 2, FX_RT_DEPTH, GL_NEAREST)) return;

    fx_glUseProgram(g_seenPBlocks);
    fx_set1i(g_seenPBlocks, "uMask", 0);
    fx_set2f(g_seenPBlocks, "uSize", (float)w, (float)h);
    fx_set1i(g_seenPBlocks, "uBar", 1);
    fx_set1f(g_seenPBlocks, "uMasked", masked ? 1.0f : 0.0f);
    if (barOn) {
        const float sx = bar.u / (bar.x1 - bar.x0), sy = -bar.v / (bar.y1 - bar.y0);
        const float at[4] = { sx, sy, -bar.x0 * sx, -bar.y1 * sy };
        fx_set4fv(g_seenPBlocks, "uBarAt", 1, at);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, bar.tex);
        glActiveTexture(GL_TEXTURE0);
    }
    fx_set2f(g_seenPBlocks, "uBarEnd", barOn ? bar.u : 0.0f, barOn ? bar.v : 0.0f);
    glBindTexture(GL_TEXTURE_2D, masked ? mask : 0);
    fx_rt_bind(&g_seenBlocks);
    fx_fullscreen_quad();
    if (barOn) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
    }

    fx_glUseProgram(g_seenPDepth);
    fx_set1i(g_seenPDepth, "uBlocks", 0);
    fx_set2f(g_seenPDepth, "uCount", (float)bw, (float)bh);
    glBindTexture(GL_TEXTURE_2D, g_seenBlocks.tex);
    for (int i = 0; i < 2; i++) {
        fx_set1f(g_seenPDepth, "uPerBlock", i ? (float)SEEN_BLOCK / 2 : (float)SEEN_BLOCK);
        fx_rt_bind(&g_seenDepth[i]);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE);
        glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE);
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
        glRectf(-1.0f, -1.0f, 1.0f, 1.0f);
        glMatrixMode(GL_PROJECTION); glPopMatrix();
        glMatrixMode(GL_MODELVIEW);  glPopMatrix();
        glDisable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL);
    }
    fx_glUseProgram(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    g_seenOn = true;
}

/* Between these two, fx_fullscreen_quad leaves the unseen blocks of the bound target alone.
   They hold `grey` in every channel of every colour attachment. */
static void seen_begin(const FxRT* target, float grey)
{
    if (!g_seenOn || target->depth) return;
    const FxRT* d = target->w == g_seenDepth[0].w && target->h == g_seenDepth[0].h ? &g_seenDepth[0]
                  : target->w == g_seenDepth[1].w && target->h == g_seenDepth[1].h ? &g_seenDepth[1] : NULL;
    if (!d) return;
    fx_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, d->depth, 0);
    float was[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, was);
    glClearColor(grey, grey, grey, grey);
    glClear(GL_COLOR_BUFFER_BIT);
    glClearColor(was[0], was[1], was[2], was[3]);
    g_seenDrawing = true;
    g_fxQuadDepthTest = 1;
}
static void seen_end(void)
{
    if (!g_seenDrawing) return;
    g_seenDrawing = false;
    g_fxQuadDepthTest = 0;
    glDisable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    fx_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
}
#endif
