/* hdr_present.c -- see hdr_present.h. Built by tools/linux/build-linux.sh only. */
#undef SDL_GL_SwapWindow           /* the real one is wanted here */
#include <SDL.h>
#include "hdr_present.h"
#if defined(__linux__)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__has_include)
#if __has_include(<vulkan/vulkan.h>) && __has_include(<X11/Xlib.h>)
#define HDR_BUILD 1
#endif
#endif

#ifndef HDR_BUILD
void  hdr_setup(int allowed, void (*dials)(HDR_Dials*)) { (void)allowed; (void)dials; }
int   hdr_offered(void) { return 0; }
float hdr_headroom(void) { return 0.0f; }
void  hdr_battlefield(unsigned s, unsigned g, int w, int h) { (void)s; (void)g; (void)w; (void)h; }
void  hdr_swap(SDL_Window* win) { SDL_GL_SwapWindow(win); }
#else

#include <dlfcn.h>
#include <unistd.h>
#include <SDL_syswm.h>
#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_XLIB_KHR
#include <vulkan/vulkan.h>
#include <GL/gl.h>
#include <GL/glext.h>

/* ---- OpenGL, by name ---- */
#define GL_LIST(X) \
    X(PFNGLCREATESHADERPROC, CreateShader) X(PFNGLSHADERSOURCEPROC, ShaderSource) \
    X(PFNGLCOMPILESHADERPROC, CompileShader) X(PFNGLGETSHADERIVPROC, GetShaderiv) \
    X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, CreateProgram) \
    X(PFNGLATTACHSHADERPROC, AttachShader) X(PFNGLLINKPROGRAMPROC, LinkProgram) \
    X(PFNGLGETPROGRAMIVPROC, GetProgramiv) X(PFNGLUSEPROGRAMPROC, UseProgram) \
    X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) X(PFNGLUNIFORM1IPROC, Uniform1i) \
    X(PFNGLUNIFORM1FPROC, Uniform1f) X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) \
    X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) X(PFNGLDELETEFRAMEBUFFERSPROC, DeleteFramebuffers) \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus) \
    X(PFNGLFENCESYNCPROC, FenceSync) X(PFNGLCLIENTWAITSYNCPROC, ClientWaitSync) \
    X(PFNGLDELETESYNCPROC, DeleteSync) X(PFNGLGETUNSIGNEDBYTEI_VEXTPROC, GetUnsignedBytei_vEXT) \
    X(PFNGLCREATEMEMORYOBJECTSEXTPROC, CreateMemoryObjectsEXT) \
    X(PFNGLDELETEMEMORYOBJECTSEXTPROC, DeleteMemoryObjectsEXT) \
    X(PFNGLMEMORYOBJECTPARAMETERIVEXTPROC, MemoryObjectParameterivEXT) \
    X(PFNGLIMPORTMEMORYFDEXTPROC, ImportMemoryFdEXT) \
    X(PFNGLTEXSTORAGEMEM2DEXTPROC, TexStorageMem2DEXT) \
    X(PFNGLGENSEMAPHORESEXTPROC, GenSemaphoresEXT) \
    X(PFNGLDELETESEMAPHORESEXTPROC, DeleteSemaphoresEXT) \
    X(PFNGLIMPORTSEMAPHOREFDEXTPROC, ImportSemaphoreFdEXT) \
    X(PFNGLSIGNALSEMAPHOREEXTPROC, SignalSemaphoreEXT)
#define X(T, n) static T g##n;
GL_LIST(X)
#undef X

/* ---- Vulkan, by name ---- */
#define VK_GLOBAL(X) X(CreateInstance) X(EnumerateInstanceExtensionProperties)
#define VK_INST(X) \
    X(DestroyInstance) X(EnumeratePhysicalDevices) X(GetPhysicalDeviceProperties2) \
    X(GetPhysicalDeviceQueueFamilyProperties) X(GetPhysicalDeviceMemoryProperties) \
    X(EnumerateDeviceExtensionProperties) X(CreateDevice) X(GetDeviceProcAddr) \
    X(CreateXlibSurfaceKHR) X(DestroySurfaceKHR) X(GetPhysicalDeviceSurfaceSupportKHR) \
    X(GetPhysicalDeviceSurfaceFormatsKHR) X(GetPhysicalDeviceSurfaceCapabilitiesKHR) \
    X(GetPhysicalDeviceSurfacePresentModesKHR)
#define VK_DEV(X) \
    X(DestroyDevice) X(GetDeviceQueue) X(DeviceWaitIdle) X(CreateSwapchainKHR) \
    X(DestroySwapchainKHR) X(GetSwapchainImagesKHR) X(AcquireNextImageKHR) X(QueuePresentKHR) \
    X(QueueSubmit) X(CreateImage) X(DestroyImage) X(GetImageMemoryRequirements) \
    X(AllocateMemory) X(FreeMemory) X(BindImageMemory) X(GetMemoryFdKHR) X(CreateSemaphore) \
    X(DestroySemaphore) X(GetSemaphoreFdKHR) X(CreateFence) X(DestroyFence) X(WaitForFences) \
    X(ResetFences) X(CreateCommandPool) X(DestroyCommandPool) X(AllocateCommandBuffers) \
    X(BeginCommandBuffer) X(EndCommandBuffer) X(CmdPipelineBarrier) X(CmdBlitImage)
#define X(n) static PFN_vk##n v##n;
VK_GLOBAL(X) VK_INST(X) VK_DEV(X)
#undef X
static PFN_vkSetHdrMetadataEXT vSetHdrMetadataEXT;

#define SLOTS 3
#define MAXIMG 8
typedef struct {
    VkImage image; VkDeviceMemory mem; VkSemaphore drawn, acquired; VkFence done;
    VkCommandBuffer cmd;
    GLuint glMem, tex, fbo, glDrawn;
    int used;
} Slot;

static struct {
    int on;
    float white, peak;
    VkInstance inst; VkPhysicalDevice phys; VkDevice dev; VkQueue queue; uint32_t family;
    VkSurfaceKHR surf; VkSurfaceFormatKHR fmt;
    VkSwapchainKHR chain; VkImage img[MAXIMG]; VkSemaphore ready[MAXIMG]; uint32_t nimg;
    int w, h, interval;
    VkCommandPool pool;
    Slot slot[SLOTS]; int cur;
    GLuint prog, frameTex;
    GLint uField, uWhite, uDither, uLook;
    int look;
    GLuint snap, gain; int fw, fh;
} H;
static void (*ask)(HDR_Dials*);
static int allowed, failed;

static int say(const char* what) { fprintf(stderr, "HDR|off|%s\n", what); return 0; }

static float within(float f, float lo, float hi) { return f < lo ? lo : f > hi ? hi : f; }

static void read_dials(void)
{
    HDR_Dials d; d.look = 1; d.white = 203.0f; d.peak = 1000.0f;
    if (ask) ask(&d);
    H.look = d.look < 0 ? 0 : d.look > 3 ? 3 : d.look;
    H.white = within(d.white, 80.0f, 500.0f);
    H.peak = within(d.peak, H.white, 4000.0f);
}

static const char* VS =
    "#version 120\n"
    "varying vec2 uv;\n"
    "void main() { uv = gl_MultiTexCoord0.xy; gl_Position = gl_Vertex; }\n";
static const char* FS =
    "#version 120\n"
    "varying vec2 uv;\n"
    "uniform sampler2D uFrame, uSnap, uGain;\n"
    "uniform int uField, uDither, uLook;\n"
    "uniform float uWhite;\n"
    "void main() {\n"
    "    vec3 c = texture2D(uFrame, uv).rgb;\n"
    "    vec3 l = pow(c, vec3(2.2));\n"
    "    if (uField == 1) {\n"
    "        vec3 d = abs(c - texture2D(uSnap, uv).rgb);\n"
    "        float same = 1.0 - smoothstep(1.0 / 255.0, 6.0 / 255.0, max(d.r, max(d.g, d.b)));\n"
    "        l *= mix(1.0, max(texture2D(uGain, uv).r, 1.0), same);\n"
    "    }\n"
    /* To BT.2020 primaries, from BT.709's or from the Deck OLED panel's (its EDID: red
       0.680 0.319, green 0.237 0.723, blue 0.138 0.050), then the ST 2084 (PQ) code. */
    "    vec3 exact = mat3(0.627404, 0.069097, 0.016391, 0.329283, 0.919540, 0.088013,\n"
    "                      0.043313, 0.011362, 0.895595) * l;\n"
    "    if (uLook >= 2) {\n"
    "        float hi = max(l.r, max(l.g, l.b)), sat = hi > 0.0 ? 1.0 - min(l.r, min(l.g, l.b)) / hi : 0.0;\n"
    "        l = mix(exact, mat3(0.852071, 0.050990, -0.000586, 0.131362, 0.947057, 0.010270,\n"
    "                            0.016567, 0.001953, 0.990316) * l, uLook == 3 ? 1.0 : smoothstep(0.5, 1.0, sat));\n"
    "    } else l = exact;\n"
    "    vec3 y = pow(clamp(l * uWhite / 10000.0, 0.0, 1.0), vec3(0.1593017578125));\n"
    "    vec3 p = pow((0.8359375 + 18.8515625 * y) / (1.0 + 18.6875 * y), vec3(78.84375));\n"
    "    if (uDither == 1) {\n"
    "        float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));\n"
    "        p += (n - 0.5) / 1023.0 * step(1e-6, max(l.r, max(l.g, l.b)));\n"
    "    }\n"
    "    gl_FragColor = vec4(p, 1.0);\n"
    "}\n";

static GLuint program(void)
{
    const char* src[2]; GLuint p = gCreateProgram(); GLint ok = 0; int k;
    src[0] = VS; src[1] = FS;
    for (k = 0; k < 2; k++) {
        GLuint s = gCreateShader(k ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        gShaderSource(s, 1, &src[k], NULL); gCompileShader(s);
        gGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char log[512] = ""; gGetShaderInfoLog(s, sizeof log, NULL, log); fprintf(stderr, "HDR|shader|%s\n", log); return 0; }
        gAttachShader(p, s);
    }
    gLinkProgram(p); gGetProgramiv(p, GL_LINK_STATUS, &ok);
    return ok ? p : 0;
}

static int has_ext(const VkExtensionProperties* e, uint32_t n, const char* name)
{
    uint32_t i;
    for (i = 0; i < n; i++) if (!strcmp(e[i].extensionName, name)) return 1;
    return 0;
}

static int load(void)
{
    void* lib; PFN_vkGetInstanceProcAddr gipa;
    if (!SDL_GL_ExtensionSupported("GL_EXT_memory_object_fd") || !SDL_GL_ExtensionSupported("GL_EXT_semaphore_fd"))
        return say("the OpenGL driver cannot share memory with Vulkan");
#define X(T, n) if (!(g##n = (T)SDL_GL_GetProcAddress("gl" #n))) return say("no gl" #n);
    GL_LIST(X)
#undef X
    if (!(lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL))) return say("no libvulkan");
    if (!(gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr"))) return say("no vkGetInstanceProcAddr");
#define X(n) if (!(v##n = (PFN_vk##n)gipa(NULL, "vk" #n))) return say("no vk" #n);
    VK_GLOBAL(X)
#undef X
    {
        static const char* want[] = { "VK_KHR_surface", "VK_KHR_xlib_surface", "VK_EXT_swapchain_colorspace" };
        VkExtensionProperties e[128]; uint32_t n = 128, i;
        VkApplicationInfo app; VkInstanceCreateInfo ci;
        vEnumerateInstanceExtensionProperties(NULL, &n, e);
        for (i = 0; i < 3; i++) if (!has_ext(e, n, want[i])) return say(want[i]);
        memset(&app, 0, sizeof app); memset(&ci, 0, sizeof ci);
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO; app.pApplicationName = "OpenCNC3D";
        app.apiVersion = VK_API_VERSION_1_1;
        ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO; ci.pApplicationInfo = &app;
        ci.enabledExtensionCount = 3; ci.ppEnabledExtensionNames = want;
        if (vCreateInstance(&ci, NULL, &H.inst) != VK_SUCCESS) return say("vkCreateInstance");
    }
#define X(n) if (!(v##n = (PFN_vk##n)gipa(H.inst, "vk" #n))) return say("no vk" #n);
    VK_INST(X)
#undef X
    return 1;
}

/* The Vulkan device that is the one OpenGL draws with. */
static int pick_device(void)
{
    VkPhysicalDevice d[8]; uint32_t n = 8, i; GLubyte uuid[GL_UUID_SIZE_EXT];
    memset(uuid, 0, sizeof uuid);
    gGetUnsignedBytei_vEXT(GL_DEVICE_UUID_EXT, 0, uuid);
    vEnumeratePhysicalDevices(H.inst, &n, d);
    for (i = 0; i < n; i++) {
        VkPhysicalDeviceIDProperties id; VkPhysicalDeviceProperties2 p;
        memset(&id, 0, sizeof id); memset(&p, 0, sizeof p);
        id.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES;
        p.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2; p.pNext = &id;
        vGetPhysicalDeviceProperties2(d[i], &p);
        if (!memcmp(id.deviceUUID, uuid, VK_UUID_SIZE)) { H.phys = d[i]; return 1; }
    }
    return say("no Vulkan device is the OpenGL one");
}

static int open_device(SDL_Window* win)
{
    static const char* want[] = { "VK_KHR_swapchain", "VK_KHR_external_memory_fd", "VK_KHR_external_semaphore_fd", "VK_EXT_hdr_metadata" };
    SDL_SysWMinfo wm; VkXlibSurfaceCreateInfoKHR xi; VkExtensionProperties* e; uint32_t n = 0, i; int meta;
    VkSurfaceFormatKHR f[64]; VkQueueFamilyProperties q[8];
    SDL_VERSION(&wm.version);
    if (!SDL_GetWindowWMInfo(win, &wm) || wm.subsystem != SDL_SYSWM_X11) return say("not an X11 window");
    memset(&xi, 0, sizeof xi);
    xi.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
    xi.dpy = wm.info.x11.display; xi.window = wm.info.x11.window;
    if (vCreateXlibSurfaceKHR(H.inst, &xi, NULL, &H.surf) != VK_SUCCESS) return say("vkCreateXlibSurfaceKHR");

    n = 64; vGetPhysicalDeviceSurfaceFormatsKHR(H.phys, H.surf, &n, f);
    for (i = 0; i < n; i++)
        if (f[i].colorSpace == VK_COLOR_SPACE_HDR10_ST2084_EXT &&
            (f[i].format == VK_FORMAT_A2B10G10R10_UNORM_PACK32 || f[i].format == VK_FORMAT_A2R10G10B10_UNORM_PACK32)) break;
    if (i == n) return say("the screen is not offering HDR10");
    H.fmt = f[i];

    n = 8; vGetPhysicalDeviceQueueFamilyProperties(H.phys, &n, q);
    for (i = 0; i < n; i++) {
        VkBool32 ok = 0;
        vGetPhysicalDeviceSurfaceSupportKHR(H.phys, i, H.surf, &ok);
        if (ok && (q[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) break;
    }
    if (i == n) return say("no queue can present");
    H.family = i;

    vEnumerateDeviceExtensionProperties(H.phys, NULL, &n, NULL);
    if (!(e = (VkExtensionProperties*)malloc(n * sizeof *e))) return say("memory");
    vEnumerateDeviceExtensionProperties(H.phys, NULL, &n, e);
    meta = has_ext(e, n, want[3]);
    for (i = 0; i < 3; i++) if (!has_ext(e, n, want[i])) { free(e); return say(want[i]); }
    free(e);
    {
        const float pri = 1.0f; VkDeviceQueueCreateInfo qi; VkDeviceCreateInfo di; VkCommandPoolCreateInfo pi;
        memset(&qi, 0, sizeof qi); memset(&di, 0, sizeof di); memset(&pi, 0, sizeof pi);
        qi.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        qi.queueFamilyIndex = H.family; qi.queueCount = 1; qi.pQueuePriorities = &pri;
        di.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO; di.queueCreateInfoCount = 1; di.pQueueCreateInfos = &qi;
        di.enabledExtensionCount = meta ? 4 : 3; di.ppEnabledExtensionNames = want;
        if (vCreateDevice(H.phys, &di, NULL, &H.dev) != VK_SUCCESS) return say("vkCreateDevice");
#define X(n) if (!(v##n = (PFN_vk##n)vGetDeviceProcAddr(H.dev, "vk" #n))) return say("no vk" #n);
        VK_DEV(X)
#undef X
        vSetHdrMetadataEXT = meta ? (PFN_vkSetHdrMetadataEXT)vGetDeviceProcAddr(H.dev, "vkSetHdrMetadataEXT") : NULL;
        vGetDeviceQueue(H.dev, H.family, 0, &H.queue);
        pi.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO; pi.queueFamilyIndex = H.family;
        pi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        if (vCreateCommandPool(H.dev, &pi, NULL, &H.pool) != VK_SUCCESS) return say("vkCreateCommandPool");
    }
    return 1;
}

static VkSemaphore semaphore(int shared)
{
    VkExportSemaphoreCreateInfo x; VkSemaphoreCreateInfo s; VkSemaphore out = VK_NULL_HANDLE;
    memset(&x, 0, sizeof x); memset(&s, 0, sizeof s);
    x.sType = VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO; x.handleTypes = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;
    s.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO; if (shared) s.pNext = &x;
    vCreateSemaphore(H.dev, &s, NULL, &out);
    return out;
}

static int make_slot(Slot* s, int w, int h)
{
    VkExternalMemoryImageCreateInfo xi; VkImageCreateInfo ii; VkMemoryRequirements mr;
    VkPhysicalDeviceMemoryProperties mp; VkExportMemoryAllocateInfo xa; VkMemoryDedicatedAllocateInfo da;
    VkMemoryAllocateInfo ai; VkMemoryGetFdInfoKHR gi; VkSemaphoreGetFdInfoKHR si; VkFenceCreateInfo fi;
    VkCommandBufferAllocateInfo ci; uint32_t t; int fd = -1; GLint one = 1;

    memset(&xi, 0, sizeof xi); memset(&ii, 0, sizeof ii);
    xi.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO; xi.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
    ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO; ii.pNext = &xi; ii.imageType = VK_IMAGE_TYPE_2D;
    ii.format = VK_FORMAT_A2B10G10R10_UNORM_PACK32;      /* OpenGL's GL_RGB10_A2 */
    ii.extent.width = w; ii.extent.height = h; ii.extent.depth = 1; ii.mipLevels = 1; ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT; ii.tiling = VK_IMAGE_TILING_OPTIMAL;
    ii.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    if (vCreateImage(H.dev, &ii, NULL, &s->image) != VK_SUCCESS) return say("vkCreateImage");
    vGetImageMemoryRequirements(H.dev, s->image, &mr);
    vGetPhysicalDeviceMemoryProperties(H.phys, &mp);
    for (t = 0; t < mp.memoryTypeCount; t++)
        if ((mr.memoryTypeBits >> t & 1) && (mp.memoryTypes[t].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) break;
    if (t == mp.memoryTypeCount) return say("no memory type");
    memset(&xa, 0, sizeof xa); memset(&da, 0, sizeof da); memset(&ai, 0, sizeof ai);
    da.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO; da.image = s->image;
    xa.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO; xa.pNext = &da; xa.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ai.pNext = &xa; ai.allocationSize = mr.size; ai.memoryTypeIndex = t;
    if (vAllocateMemory(H.dev, &ai, NULL, &s->mem) != VK_SUCCESS) return say("vkAllocateMemory");
    if (vBindImageMemory(H.dev, s->image, s->mem, 0) != VK_SUCCESS) return say("vkBindImageMemory");
    memset(&gi, 0, sizeof gi);
    gi.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR; gi.memory = s->mem; gi.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
    if (vGetMemoryFdKHR(H.dev, &gi, &fd) != VK_SUCCESS) return say("vkGetMemoryFdKHR");

    /* an import takes the descriptor over, so nothing here closes it */
    while (glGetError() != GL_NO_ERROR) { }
    gCreateMemoryObjectsEXT(1, &s->glMem);
    gMemoryObjectParameterivEXT(s->glMem, GL_DEDICATED_MEMORY_OBJECT_EXT, &one);
    gImportMemoryFdEXT(s->glMem, mr.size, GL_HANDLE_TYPE_OPAQUE_FD_EXT, fd);
    glGenTextures(1, &s->tex); glBindTexture(GL_TEXTURE_2D, s->tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_TILING_EXT, GL_OPTIMAL_TILING_EXT);
    gTexStorageMem2DEXT(GL_TEXTURE_2D, 1, GL_RGB10_A2, w, h, s->glMem, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    gGenFramebuffers(1, &s->fbo); gBindFramebuffer(GL_FRAMEBUFFER, s->fbo);
    gFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s->tex, 0);
    t = gCheckFramebufferStatus(GL_FRAMEBUFFER);
    gBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (t != GL_FRAMEBUFFER_COMPLETE || glGetError() != GL_NO_ERROR) return say("OpenGL cannot draw into the shared image");

    s->drawn = semaphore(1); s->acquired = semaphore(0);
    if (!s->drawn || !s->acquired) return say("vkCreateSemaphore");
    memset(&si, 0, sizeof si);
    si.sType = VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR; si.semaphore = s->drawn; si.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;
    if (vGetSemaphoreFdKHR(H.dev, &si, &fd) != VK_SUCCESS) return say("vkGetSemaphoreFdKHR");
    gGenSemaphoresEXT(1, &s->glDrawn);
    gImportSemaphoreFdEXT(s->glDrawn, GL_HANDLE_TYPE_OPAQUE_FD_EXT, fd);

    memset(&fi, 0, sizeof fi); fi.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO; fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    memset(&ci, 0, sizeof ci); ci.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    ci.commandPool = H.pool; ci.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ci.commandBufferCount = 1;
    if (vCreateFence(H.dev, &fi, NULL, &s->done) != VK_SUCCESS || vAllocateCommandBuffers(H.dev, &ci, &s->cmd) != VK_SUCCESS)
        return say("vkCreateFence");
    return glGetError() == GL_NO_ERROR ? 1 : say("OpenGL cannot use the shared semaphore");
}

static void close_chain(void)
{
    uint32_t i; int k;
    if (!H.dev) return;
    vDeviceWaitIdle(H.dev);
    for (k = 0; k < SLOTS; k++) {
        Slot* s = &H.slot[k];
        if (s->fbo) gDeleteFramebuffers(1, &s->fbo);
        if (s->tex) glDeleteTextures(1, &s->tex);
        if (s->glMem) gDeleteMemoryObjectsEXT(1, &s->glMem);
        if (s->glDrawn) gDeleteSemaphoresEXT(1, &s->glDrawn);
        if (s->drawn) vDestroySemaphore(H.dev, s->drawn, NULL);
        if (s->acquired) vDestroySemaphore(H.dev, s->acquired, NULL);
        if (s->done) vDestroyFence(H.dev, s->done, NULL);
        if (s->image) vDestroyImage(H.dev, s->image, NULL);
        if (s->mem) vFreeMemory(H.dev, s->mem, NULL);
        memset(s, 0, sizeof *s);
    }
    for (i = 0; i < H.nimg; i++) if (H.ready[i]) vDestroySemaphore(H.dev, H.ready[i], NULL);
    memset(H.ready, 0, sizeof H.ready);
    if (H.chain) vDestroySwapchainKHR(H.dev, H.chain, NULL);
    H.chain = VK_NULL_HANDLE; H.nimg = 0;
}

/* Everything whose size is the window's. */
static int open_chain(int w, int h, int interval)
{
    VkSurfaceCapabilitiesKHR cap; VkPresentModeKHR m[16]; uint32_t n = 16, i; VkSwapchainCreateInfoKHR ci; int k;
    close_chain();
    if (vGetPhysicalDeviceSurfaceCapabilitiesKHR(H.phys, H.surf, &cap) != VK_SUCCESS) return say("the surface is gone");
    memset(&ci, 0, sizeof ci);
    ci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR; ci.surface = H.surf;
    ci.minImageCount = cap.minImageCount > 3 ? cap.minImageCount : 3;
    if (cap.maxImageCount && ci.minImageCount > cap.maxImageCount) ci.minImageCount = cap.maxImageCount;
    ci.imageFormat = H.fmt.format; ci.imageColorSpace = H.fmt.colorSpace;
    ci.imageExtent = cap.currentExtent;
    if (cap.currentExtent.width == 0xffffffffu) { ci.imageExtent.width = w; ci.imageExtent.height = h; }
    ci.imageArrayLayers = 1; ci.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT; ci.preTransform = cap.currentTransform;
    ci.compositeAlpha = (cap.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    ci.clipped = 1; ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    if (!interval) {
        vGetPhysicalDeviceSurfacePresentModesKHR(H.phys, H.surf, &n, m);
        for (i = 0; i < n; i++) if (m[i] == VK_PRESENT_MODE_MAILBOX_KHR) ci.presentMode = m[i];
        for (i = 0; i < n; i++) if (m[i] == VK_PRESENT_MODE_IMMEDIATE_KHR) ci.presentMode = m[i];
    }
    if ((int)ci.imageExtent.width != w || (int)ci.imageExtent.height != h) return say("the surface is not the window's size");
    if (vCreateSwapchainKHR(H.dev, &ci, NULL, &H.chain) != VK_SUCCESS) return say("vkCreateSwapchainKHR");
    vGetSwapchainImagesKHR(H.dev, H.chain, &H.nimg, NULL);
    if (H.nimg > MAXIMG) { H.nimg = 0; return say("too many swapchain images"); }
    vGetSwapchainImagesKHR(H.dev, H.chain, &H.nimg, H.img);
    for (i = 0; i < H.nimg; i++) if (!(H.ready[i] = semaphore(0))) return say("vkCreateSemaphore");
    for (k = 0; k < SLOTS; k++) if (!make_slot(&H.slot[k], w, h)) return 0;
    if (vSetHdrMetadataEXT) {
        VkHdrMetadataEXT md; memset(&md, 0, sizeof md);
        md.sType = VK_STRUCTURE_TYPE_HDR_METADATA_EXT;
        md.displayPrimaryRed.x = 0.708f; md.displayPrimaryRed.y = 0.292f;
        md.displayPrimaryGreen.x = 0.170f; md.displayPrimaryGreen.y = 0.797f;
        md.displayPrimaryBlue.x = 0.131f; md.displayPrimaryBlue.y = 0.046f;
        md.whitePoint.x = 0.3127f; md.whitePoint.y = 0.3290f;
        md.maxLuminance = H.peak; md.maxContentLightLevel = H.peak; md.maxFrameAverageLightLevel = H.white;
        vSetHdrMetadataEXT(H.dev, 1, &H.chain, &md);
    }
    glBindTexture(GL_TEXTURE_2D, H.frameTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    H.w = w; H.h = h; H.interval = interval; H.cur = 0;
    return 1;
}

static void shut(void)
{
    close_chain();
    if (H.pool) vDestroyCommandPool(H.dev, H.pool, NULL);
    if (H.dev) vDestroyDevice(H.dev, NULL);
    if (H.surf) vDestroySurfaceKHR(H.inst, H.surf, NULL);
    if (H.inst && vDestroyInstance) vDestroyInstance(H.inst, NULL);
    memset(&H, 0, sizeof H);
}

void hdr_setup(int may, void (*dials)(HDR_Dials*))
{
    const char* v = getenv("OPENCNC3D_HDR");
    allowed = v && *v ? *v != '0' : may;
    ask = dials;
}

int hdr_offered(void) { return allowed && !failed; }

static int start(SDL_Window* win)
{
    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(win, &w, &h);
    if (load() && pick_device() && open_device(win)) {
        if (!(H.prog = program())) say("shader");
        else {
            H.uField = gGetUniformLocation(H.prog, "uField"); H.uWhite = gGetUniformLocation(H.prog, "uWhite");
            H.uDither = gGetUniformLocation(H.prog, "uDither"); H.uLook = gGetUniformLocation(H.prog, "uLook");
            glGenTextures(1, &H.frameTex);
            H.on = open_chain(w, h, SDL_GL_GetSwapInterval());
        }
    }
    if (!H.on) { shut(); failed = 1; return 0; }
    fprintf(stderr, "HDR|on|%dx%d|white=%.0f|peak=%.0f nits\n", w, h, H.white, H.peak);
    return 1;
}

/* Switched off while running, the swapchain stays and shows the ordinary picture in it: the
   same thing to look at, without handing the window back and forth. */
float hdr_headroom(void) { return H.on && H.look ? H.peak / H.white : 0.0f; }

void hdr_battlefield(unsigned s, unsigned g, int w, int h) { H.snap = s; H.gain = g; H.fw = w; H.fh = h; }

/* The back buffer, the snapshot and the gain, into the slot's shared image, upside down
   because Vulkan's first row is the top one. */
static void compose(Slot* s)
{
    const int field = H.look && H.snap && H.gain && H.fw == H.w && H.fh == H.h; int k;
    GLuint tex[3]; tex[0] = H.frameTex; tex[1] = H.snap; tex[2] = H.gain;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, H.frameTex);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, H.w, H.h);
    gBindFramebuffer(GL_FRAMEBUFFER, s->fbo);
    glViewport(0, 0, H.w, H.h);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_SCISSOR_TEST);
    glDisable(GL_ALPHA_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_FRAMEBUFFER_SRGB);
    glColorMask(1, 1, 1, 1); glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    gUseProgram(H.prog);
    gUniform1i(gGetUniformLocation(H.prog, "uFrame"), 0);
    gUniform1i(gGetUniformLocation(H.prog, "uSnap"), 1);
    gUniform1i(gGetUniformLocation(H.prog, "uGain"), 2);
    gUniform1i(H.uField, field); gUniform1f(H.uWhite, H.white); gUniform1i(H.uDither, 1); gUniform1i(H.uLook, H.look);
    for (k = 1; k < 3 && field; k++) { glActiveTexture(GL_TEXTURE0 + k); glBindTexture(GL_TEXTURE_2D, tex[k]); }
    glBegin(GL_TRIANGLE_STRIP);
    glTexCoord2f(0, 1); glVertex2f(-1, -1); glTexCoord2f(1, 1); glVertex2f(1, -1);
    glTexCoord2f(0, 0); glVertex2f(-1, 1);  glTexCoord2f(1, 0); glVertex2f(1, 1);
    glEnd();
    gUseProgram(0);
    gBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPopAttrib();
}

static void barrier(VkCommandBuffer c, VkImage i, VkImageLayout from, VkImageLayout to, uint32_t qf, uint32_t qt,
                    VkAccessFlags af, VkAccessFlags at, VkPipelineStageFlags sf, VkPipelineStageFlags st)
{
    VkImageMemoryBarrier b; memset(&b, 0, sizeof b);
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER; b.srcAccessMask = af; b.dstAccessMask = at; b.oldLayout = from; b.newLayout = to;
    b.srcQueueFamilyIndex = qf; b.dstQueueFamilyIndex = qt; b.image = i;
    b.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; b.subresourceRange.levelCount = 1; b.subresourceRange.layerCount = 1;
    vCmdPipelineBarrier(c, sf, st, 0, 0, NULL, 0, NULL, 1, &b);
}

/* 1 shown, 0 the swapchain has to be made again, -1 it cannot go on */
static int show(void)
{
    Slot* s = &H.slot[H.cur]; uint32_t i = 0; VkResult r; GLenum layout = GL_LAYOUT_GENERAL_EXT; GLsync sync;
    VkCommandBufferBeginInfo bi; VkImageBlit bl; VkSubmitInfo su; VkPresentInfoKHR pr; VkSemaphore wait[2];
    const VkPipelineStageFlags at[2] = { VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT };
    if (vWaitForFences(H.dev, 1, &s->done, 1, 2000000000ull) != VK_SUCCESS) return -1;
    r = vAcquireNextImageKHR(H.dev, H.chain, 2000000000ull, s->acquired, VK_NULL_HANDLE, &i);
    if (r == VK_ERROR_OUT_OF_DATE_KHR) return 0;
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) return -1;
    vResetFences(H.dev, 1, &s->done);

    compose(s);
    gSignalSemaphoreEXT(s->glDrawn, 0, NULL, 1, &s->tex, &layout);
    /* Vulkan may only wait for a signal that has been sent. A flush alone is queued on the
       driver's thread with mesa_glthread; asking a fence a question waits for that thread,
       and with a timeout of nothing it does not wait for the graphics. */
    sync = gFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    gClientWaitSync(sync, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
    gDeleteSync(sync);

    memset(&bi, 0, sizeof bi); bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO; bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vBeginCommandBuffer(s->cmd, &bi);
    barrier(s->cmd, s->image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL, VK_QUEUE_FAMILY_EXTERNAL, H.family,
            0, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    barrier(s->cmd, H.img[i], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
            0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    memset(&bl, 0, sizeof bl);
    bl.srcSubresource.aspectMask = bl.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bl.srcSubresource.layerCount = bl.dstSubresource.layerCount = 1;
    bl.srcOffsets[1].x = bl.dstOffsets[1].x = H.w; bl.srcOffsets[1].y = bl.dstOffsets[1].y = H.h; bl.srcOffsets[1].z = bl.dstOffsets[1].z = 1;
    vCmdBlitImage(s->cmd, s->image, VK_IMAGE_LAYOUT_GENERAL, H.img[i], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_NEAREST);
    barrier(s->cmd, H.img[i], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
            VK_ACCESS_TRANSFER_WRITE_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
    vEndCommandBuffer(s->cmd);
    wait[0] = s->acquired; wait[1] = s->drawn;
    memset(&su, 0, sizeof su); su.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    su.waitSemaphoreCount = 2; su.pWaitSemaphores = wait; su.pWaitDstStageMask = at;
    su.commandBufferCount = 1; su.pCommandBuffers = &s->cmd; su.signalSemaphoreCount = 1; su.pSignalSemaphores = &H.ready[i];
    if (vQueueSubmit(H.queue, 1, &su, s->done) != VK_SUCCESS) return -1;
    memset(&pr, 0, sizeof pr); pr.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    pr.waitSemaphoreCount = 1; pr.pWaitSemaphores = &H.ready[i]; pr.swapchainCount = 1; pr.pSwapchains = &H.chain; pr.pImageIndices = &i;
    r = vQueuePresentKHR(H.queue, &pr);
    H.cur = (H.cur + 1) % SLOTS;
    if (r == VK_ERROR_OUT_OF_DATE_KHR) return 0;
    return r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR ? 1 : -1;
}

void hdr_swap(SDL_Window* win)
{
    int w = 0, h = 0, interval, r = 1;
    if (allowed && !failed) {
        read_dials();
        if (!H.on && H.look && !(SDL_GetWindowFlags(win) & SDL_WINDOW_HIDDEN)) start(win);
    }
    if (!H.on) { SDL_GL_SwapWindow(win); return; }
    SDL_GL_GetDrawableSize(win, &w, &h); interval = SDL_GL_GetSwapInterval();
    if (w < 1 || h < 1) return;
    if (w != H.w || h != H.h || !interval != !H.interval) r = open_chain(w, h, interval) ? 1 : -1;
    if (r == 1) r = show();
    if (r == 0) r = open_chain(w, h, interval) ? 1 : -1;     /* this one frame is not shown */
    H.snap = H.gain = 0;
    if (r < 0) { say("the HDR swapchain was lost"); shut(); failed = 1; SDL_GL_SwapWindow(win); }
}
#endif /* HDR_BUILD */
#endif /* __linux__ */
