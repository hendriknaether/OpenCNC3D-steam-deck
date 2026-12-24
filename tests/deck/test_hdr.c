/* On the Deck: a frame of known colours through hdr_present.c, read back out of the image
   Vulkan shows. test_hdr [seconds]; needs a display. Exit 0 pass, 1 fail, 2 no HDR here.
   NOVSYNC=1 measures what the extra step costs. Build, after tools/linux/build-deck.sh:
     R=~/.opencnc3d-linuxsdk/root/usr; ~/.opencnc3d-linuxsdk/bin/deck-cc -std=gnu99 -O1 \
       -idirafter $R/include -I$R/include/SDL2 tests/deck/test_hdr.c -L$R/lib \
       -Wl,--allow-shlib-undefined -lSDL2 -lGL -lm -ldl -o build/deck/test_hdr */
#include <math.h>
#include "../../game/hdr_present.c"
static double pq(double nits)
{
    const double y = pow(nits / 10000.0, 0.1593017578125);
    return pow((0.8359375 + 18.8515625 * y) / (1.0 + 18.6875 * y), 78.84375);
}
/* The chromaticity of a PQ-coded BT.2020 pixel, worked out from the standards and not from
   the shader's matrices. */
static double unpq(int code)
{
    const double e = pow(code / 1023.0, 1 / 78.84375), n = e - 0.8359375;
    return 10000 * pow((n > 0 ? n : 0) / (18.8515625 - 18.6875 * e), 1 / 0.1593017578125);
}
static void chroma(uint32_t p, double* x, double* y)
{
    const double r = unpq(p & 1023), g = unpq(p >> 10 & 1023), b = unpq(p >> 20 & 1023);
    const double X = 0.636958 * r + 0.144617 * g + 0.168881 * b, Y = 0.262700 * r + 0.677998 * g + 0.059302 * b, Z = 0.028073 * g + 1.060985 * b;
    *x = X / (X + Y + Z); *y = Y / (X + Y + Z);
}
static HDR_Dials dials = { 1, 203.0f, 1000.0f };
static void get_dials(HDR_Dials* d) { *d = dials; }
/* Vulkan's own view of the shared image, so this proves the two share it. */
static int read_vk(Slot* s, uint32_t* out)
{
    PFN_vkCreateBuffer cb = (PFN_vkCreateBuffer)vGetDeviceProcAddr(H.dev, "vkCreateBuffer");
    PFN_vkGetBufferMemoryRequirements br = (PFN_vkGetBufferMemoryRequirements)vGetDeviceProcAddr(H.dev, "vkGetBufferMemoryRequirements");
    PFN_vkBindBufferMemory bb = (PFN_vkBindBufferMemory)vGetDeviceProcAddr(H.dev, "vkBindBufferMemory");
    PFN_vkMapMemory mm = (PFN_vkMapMemory)vGetDeviceProcAddr(H.dev, "vkMapMemory");
    PFN_vkCmdCopyImageToBuffer ci = (PFN_vkCmdCopyImageToBuffer)vGetDeviceProcAddr(H.dev, "vkCmdCopyImageToBuffer");
    VkBufferCreateInfo b; VkMemoryRequirements mr; VkMemoryAllocateInfo ai; VkPhysicalDeviceMemoryProperties mp;
    VkBuffer buf; VkDeviceMemory mem; VkCommandBufferBeginInfo bi; VkBufferImageCopy c; VkSubmitInfo su; uint32_t t; void* p;
    const VkFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    memset(&b, 0, sizeof b); b.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO; b.size = H.w * H.h * 4; b.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if (cb(H.dev, &b, NULL, &buf)) return 0;
    br(H.dev, buf, &mr); vGetPhysicalDeviceMemoryProperties(H.phys, &mp);
    for (t = 0; t < mp.memoryTypeCount; t++) if ((mr.memoryTypeBits >> t & 1) && (mp.memoryTypes[t].propertyFlags & host) == host) break;
    memset(&ai, 0, sizeof ai); ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ai.allocationSize = mr.size; ai.memoryTypeIndex = t;
    if (vAllocateMemory(H.dev, &ai, NULL, &mem) || bb(H.dev, buf, mem, 0)) return 0;
    vDeviceWaitIdle(H.dev);
    memset(&bi, 0, sizeof bi); bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO; vBeginCommandBuffer(s->cmd, &bi);
    memset(&c, 0, sizeof c); c.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; c.imageSubresource.layerCount = 1;
    c.imageExtent.width = H.w; c.imageExtent.height = H.h; c.imageExtent.depth = 1;
    ci(s->cmd, s->image, VK_IMAGE_LAYOUT_GENERAL, buf, 1, &c); vEndCommandBuffer(s->cmd);
    memset(&su, 0, sizeof su); su.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO; su.commandBufferCount = 1; su.pCommandBuffers = &s->cmd;
    if (vQueueSubmit(H.queue, 1, &su, VK_NULL_HANDLE)) return 0;
    vDeviceWaitIdle(H.dev);
    if (mm(H.dev, mem, 0, VK_WHOLE_SIZE, 0, &p)) return 0;
    memcpy(out, p, H.w * H.h * 4);
    return 1;
}
static void box(int x, int y, int w, int h, float v) { glEnable(GL_SCISSOR_TEST); glScissor(x, y, w, h); glClearColor(v, v, v, 1); glClear(GL_COLOR_BUFFER_BIT); glDisable(GL_SCISSOR_TEST); }
int main(int argc, char** argv)
{
    const double secs = argc > 1 ? atof(argv[1]) : 1.0;
    SDL_Window* win; GLuint tex[2]; int w, h, n = 0, k, fails = 0; float* g; uint32_t* px; Uint32 t0; Uint64 c0 = 0, spent = 0;
    if (SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "%s\n", SDL_GetError()); return 2; }
    win = SDL_CreateWindow("OpenCNC3D HDR test", 0, 0, 1280, 800, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win || !SDL_GL_CreateContext(win)) { fprintf(stderr, "%s\n", SDL_GetError()); return 2; }
    SDL_GL_SetSwapInterval(getenv("NOVSYNC") ? 0 : 1);
    SDL_PumpEvents();
    hdr_setup(1, get_dials); hdr_swap(win);
    if (!H.on) return 2;
    SDL_GL_GetDrawableSize(win, &w, &h);
    g = (float*)malloc(w * h * 4); px = (uint32_t*)malloc(w * h * 4);
    for (k = 0; k < w * h; k++) g[k] = k % w < w / 2 ? 1.0f : 4.0f;       /* right half: four times */
    glGenTextures(2, tex);
    for (k = 0; k < 2; k++) {
        glBindTexture(GL_TEXTURE_2D, tex[k]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        if (k) glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, w, h, 0, GL_RED, GL_FLOAT, g);
        else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    for (t0 = SDL_GetTicks(); n < 4 || SDL_GetTicks() - t0 < secs * 1000; n++) {
        SDL_PumpEvents();
        box(0, 0, w, h, 0); box(0, h / 2, w, h - h / 2, 1);               /* top half white, bottom black */
        box(0, 0, w, h / 4, 128 / 255.0f);                                /* lowest quarter grey */
        glBindTexture(GL_TEXTURE_2D, tex[0]); glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w, h); glBindTexture(GL_TEXTURE_2D, 0);
        box(w * 3 / 4, h * 3 / 4, w / 8, h / 8, 0.8f);                    /* a panel drawn afterwards */
        hdr_battlefield(tex[0], tex[1], w, h);
        c0 = SDL_GetPerformanceCounter(); hdr_swap(win); spent += SDL_GetPerformanceCounter() - c0;
        if (!H.on) { printf("HDRTEST|FAIL|lost after %d frames\n", n); return 1; }
    }
    printf("HDRTEST|frames=%d|%.1f per second|%.2f ms in the swap\n", n, n * 1000.0 / (SDL_GetTicks() - t0), spent * 1000.0 / SDL_GetPerformanceFrequency() / n);
    if (!read_vk(&H.slot[(H.cur + SLOTS - 1) % SLOTS], px)) { printf("HDRTEST|FAIL|read back\n"); return 1; }
    {
        const double grey = 203 * pow(128 / 255.0, 2.2);
        const struct { const char* n; int x, y; double nits; } c[] = {    /* y from the TOP, as Vulkan has it */
            { "white", w / 4, h / 4, 203 }, { "highlight x4", w * 5 / 8, h / 4, 812 }, { "panel over it", w * 13 / 16, h * 3 / 16, 203 * pow(204 / 255.0, 2.2) },
            { "black", w / 4, h * 5 / 8, 0 }, { "grey", w / 4, h * 7 / 8, grey }, { "grey x4", w * 3 / 4, h * 7 / 8, 4 * grey } };
        for (k = 0; k < 6; k++) {
            const uint32_t p = px[c[k].y * w + c[k].x]; const double want = 1023 * (c[k].nits > 0 ? pq(c[k].nits) : pq(0));
            const int r = p & 1023, gg = p >> 10 & 1023, b = p >> 20 & 1023;
            const int ok = fabs(r - want) <= 2 && fabs(gg - want) <= 2 && fabs(b - want) <= 2;
            printf("HDRTEST|%s|%-14s|%6.1f nits|want %.0f|got %d %d %d\n", ok ? "ok" : "FAIL", c[k].n, c[k].nits, want, r, gg, b); fails += !ok;
        }
    }
    /* the colour looks: saturated colours take the panel's own primaries, and a soft one
       moves only in vivid. A grey never moves. */
    for (k = 0; k < 4; k++) {
        static const float col[5][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0.5f, 0.5f, 0.5f }, { 0.60f, 0.52f, 0.45f } };
        static const double srgb[4][2] = { { .640, .330 }, { .300, .600 }, { .150, .060 }, { .3127, .3290 } };
        static const double oled[4][2] = { { .6797, .3193 }, { .2373, .7227 }, { .1377, .0498 }, { .3127, .3290 } };
        static const char* name[] = { "off", "accurate", "wide", "vivid" };
        static double soft[4][2]; int c, bad = 0; double x, y;
        dials.look = k;
        for (n = 0; n < 2; n++) {
            glEnable(GL_SCISSOR_TEST);
            for (c = 0; c < 5; c++) { glScissor(c * 100, 0, 100, h); glClearColor(col[c][0], col[c][1], col[c][2], 1); glClear(GL_COLOR_BUFFER_BIT); }
            glDisable(GL_SCISSOR_TEST);
            hdr_swap(win);
        }
        if (!read_vk(&H.slot[(H.cur + SLOTS - 1) % SLOTS], px)) { printf("HDRTEST|FAIL|read back\n"); return 1; }
        printf("HDRTEST|%-8s|", name[k]);
        for (c = 0; c < 5; c++) {
            const double* want = c < 4 ? (k >= 2 ? oled[c] : srgb[c]) : soft[1];
            chroma(px[h / 2 * w + c * 100 + 50], &x, &y); printf(" %.3f %.3f |", x, y);
            if (c < 4) bad |= hypot(x - want[0], y - want[1]) > 0.006;
            else { soft[k][0] = x; soft[k][1] = y;
                if (k == 2) bad |= hypot(x - want[0], y - want[1]) > 0.004;
                if (k == 3) bad |= hypot(x - want[0], y - want[1]) < 0.004; }
        }
        printf(" %s\n", bad ? "FAIL" : "ok"); fails += bad;
    }
    dials.look = 0; if (hdr_headroom() != 0) { hdr_swap(win); } if (hdr_headroom() != 0) { printf("HDRTEST|FAIL|off leaves highlights\n"); fails++; }
    shut(); printf("HDRTEST|%s\n", fails ? "FAIL" : "PASS");
    return fails != 0;
}
