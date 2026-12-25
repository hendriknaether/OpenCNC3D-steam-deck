/* A film whose sound ends before its picture, or which has a silent stretch in it, has to
 * play to its last frame at its own pace. The decoder is a stand-in that makes the frames
 * up; the player is the shipped video/movieplay.c. Needs a display (a hidden GL window). */
#include "movieplay.h"
#include "vqaplay.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>

#define FPS 15
#define RATE 22050
#define FRAMES 45
struct VQ_Movie { int next, pending; };
static struct VQ_Movie g_m;
static int g_from, g_to;                    /* the frames that carry no sound */
static unsigned char g_pix[320 * 200], g_pal[768];

VQ_Movie *vq_open(const char *p, char *e, int n) { (void)p; (void)e; (void)n; memset(&g_m, 0, sizeof g_m); return &g_m; }
void vq_close(VQ_Movie *m) { (void)m; }
int vq_width(const VQ_Movie *m) { (void)m; return 320; }
int vq_height(const VQ_Movie *m) { (void)m; return 200; }
int vq_frames(const VQ_Movie *m) { (void)m; return FRAMES; }
int vq_fps(const VQ_Movie *m) { (void)m; return FPS; }
int vq_sample_rate(const VQ_Movie *m) { (void)m; return RATE; }
int vq_channels(const VQ_Movie *m) { (void)m; return 1; }
int vq_next_frame(VQ_Movie *m)
{
    if (m->next >= FRAMES) return 0;
    if (m->next < g_from || m->next >= g_to) m->pending += RATE / FPS * 2;
    m->next++;
    return 1;
}
const unsigned char *vq_pixels(const VQ_Movie *m) { (void)m; return g_pix; }
const unsigned char *vq_palette(const VQ_Movie *m) { (void)m; return g_pal; }
int vq_palette_dirty(const VQ_Movie *m) { (void)m; return 0; }
int vq_take_audio(VQ_Movie *m, void *d, int max)
{
    int n = m->pending < max ? m->pending : max;
    memset(d, 0, (size_t)n); m->pending -= n; return n;
}
int vq_audio_pending(const VQ_Movie *m) { return m->pending; }
int pad_poll_event(SDL_Event *e) { return SDL_PollEvent(e); }
int fs_handle_event(const void *e) { (void)e; return 0; }

/* a sound card that plays what it was given in real time, 46 ms behind */
static long s_pushed, s_heard; static Uint32 s_last;
static void s_pump(void *u)
{
    Uint32 now = SDL_GetTicks(); long n = (long)(now - s_last) * RATE / 1000 * 2; (void)u;
    s_last = now; s_heard += n; if (s_heard > s_pushed) s_heard = s_pushed;
}
static void s_open(void *u, int r, int c) { (void)u; (void)r; (void)c; s_pushed = s_heard = 0; s_last = SDL_GetTicks(); }
static void s_push(void *u, const void *p, int n) { (void)u; (void)p; s_pushed += n; }
static long s_played(void *u) { long h = s_heard - 1024 * 2; (void)u; return h < 0 ? 0 : h; }
static int s_drained(void *u) { (void)u; return s_heard >= s_pushed; }
static void s_close(void *u) { (void)u; }

static Uint32 watchdog(Uint32 i, void *p)     /* a film that hangs is ended as a player would */
{
    SDL_Event e; (void)i; (void)p; memset(&e, 0, sizeof e);
    e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&e); return 0;
}
int main(int argc, char **argv)
{
    static const struct { const char *what; int from, to; } T[] = {
        { "sound to the end", FRAMES, FRAMES }, { "sound ends after 1 s", 15, FRAMES },
        { "1 s of silence in the middle", 15, 30 } };
    SDL_Window *w; int i, bad = 0; (void)argc; (void)argv;
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER)) { printf("SKIP no display: %s\n", SDL_GetError()); return 0; }
    w = SDL_CreateWindow("t", 0, 0, 320, 200, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!w || !SDL_GL_CreateContext(w)) { printf("SKIP no GL: %s\n", SDL_GetError()); return 0; }
    for (i = 0; i < 3; i++) {
        MOV_Audio a; MOV_Opts o; MOV_Stats st; SDL_TimerID t; int rc, ok;
        memset(&a, 0, sizeof a); memset(&o, 0, sizeof o); memset(&st, 0, sizeof st);
        a.open = s_open; a.push = s_push; a.played = s_played; a.pump = s_pump; a.close = s_close; a.drained = s_drained;
        o.fade_out_ms = -1; g_from = T[i].from; g_to = T[i].to;
        t = SDL_AddTimer(6000, watchdog, NULL);
        rc = mov_play(w, "made-up", &o, &a, &st);
        SDL_RemoveTimer(t);
        ok = rc == MOV_DONE && st.frames_presented + st.frames_dropped == FRAMES && st.frames_dropped <= 3
             && st.wall_ms > 2700 && st.wall_ms < 3500;
        printf("%s %s: rc=%d shown=%d dropped=%d of %d, %ld ms\n", ok ? "ok  " : "FAIL", T[i].what, rc,
               st.frames_presented, st.frames_dropped, FRAMES, st.wall_ms);
        bad += !ok;
    }
    return bad != 0;
}
