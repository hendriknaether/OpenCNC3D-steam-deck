/* pad_input.c -- SDL on one side, pad_core.h on the other. See pad_input.h. */
#define OPENCNC3D_PAD_IMPLEMENTATION
#include "pad_input.h"
#include "pad_core.h"
#include <stdio.h>
#include <stdlib.h>

#define PAD_MAX    4
#define PAD_QUEUE  64
#define PAD_CMDS   16
/* Moving the system pointer comes back as ordinary mouse motion a little later, at a place
   the stick has already left. For this long after a stick move, motion is that echo. */
#define PAD_ECHO_MS 120.0
/* cnc_eyes.cpp's AP_WHICH, on the motion a script makes */
#define PAD_SCRIPT_WHICH 0x4E433344u

static SDL_GameController* s_pad[PAD_MAX];
static PadCore    s_core;
static int        s_ready;              /* s_core is set up                               */
static int        s_off = -1;           /* OPENCNC3D_NO_PAD, read once                    */
static int        s_lost;               /* the last controller went away                  */
static unsigned   s_latch;              /* pressed since the last step, even if let go    */
static int        s_ticked;             /* this drain of the queue has had its step       */
static double     s_last;               /* when the last step was                         */
static double     s_moved = -1e9;       /* when the stick last moved the pointer          */

static float      s_x, s_y;             /* the pointer, in window points                  */
static int        s_have;               /* and it is known                                */
static int        s_active;             /* the controller was used last                   */
static int        s_add;                /* L1                                             */
static float      s_camx, s_camy, s_box, s_frame, s_swell;
static unsigned   s_keys;               /* the frame's two keys, held                     */
static int        s_wheel, s_slice = -1;
static float      s_press_x, s_press_y; /* where the current press would land             */
static float      s_tap_x, s_tap_y;     /* where the last tap landed                      */

static int        s_mission;
static PadMission s_ctx;

static SDL_Event  s_q[PAD_QUEUE];
static int        s_qr, s_qw;
static PadCommand s_cmd[PAD_CMDS];
static int        s_cr, s_cw;

static double pad_now(void)
{
    return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

/* ---- controllers ------------------------------------------------------------------ */
static void pad_open(int device)
{
    SDL_GameController* c;
    int i, free_slot = -1;
    if (!SDL_IsGameController(device) || !(c = SDL_GameControllerOpen(device))) return;
    for (i = 0; i < PAD_MAX; i++) {
        /* SDL reports the ones present at the start as well; opening again only counts */
        if (s_pad[i] == c) { SDL_GameControllerClose(c); return; }
        if (!s_pad[i] && free_slot < 0) free_slot = i;
    }
    if (free_slot < 0) { SDL_GameControllerClose(c); return; }
    s_pad[free_slot] = c;
    s_lost = 0;
    printf("PAD|added|%s\n", SDL_GameControllerName(c) ? SDL_GameControllerName(c) : "?");
    fflush(stdout);
}

static void pad_closed(SDL_JoystickID id)
{
    int i, left = 0, gone = 0;
    for (i = 0; i < PAD_MAX; i++) {
        if (!s_pad[i]) continue;
        if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(s_pad[i])) == id) {
            SDL_GameControllerClose(s_pad[i]);
            s_pad[i] = NULL;
            gone = 1;
        } else left++;
    }
    if (!gone) return;
    printf("PAD|removed|left=%d\n", left);
    fflush(stdout);
    if (!left) s_lost = 1;
}

static int pad_start(void)
{
    if (s_off < 0) {
        const char* v = getenv("OPENCNC3D_NO_PAD");
        s_off = v && *v && *v != '0';
    }
    if (s_off || !SDL_WasInit(SDL_INIT_VIDEO)) return 0;
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER)) {
        /* first use, or SDL was shut down and started again: then the old handles are
           already gone with it */
        memset(s_pad, 0, sizeof s_pad);
        if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
            fprintf(stderr, "PAD|off|%s\n", SDL_GetError());
            s_off = 1;
            return 0;
        }
    }
    if (!s_ready) { pad_core_init(&s_core); s_last = pad_now(); s_ready = 1; }
    return 1;
}

static float pad_axis(SDL_GameController* c, SDL_GameControllerAxis a)
{
    const float v = (float)SDL_GameControllerGetAxis(c, a) / 32767.0f;
    return v < -1.0f ? -1.0f : v;
}

static unsigned pad_bit(int button)
{
    switch (button) {
    case SDL_CONTROLLER_BUTTON_A: return PADB_A;
    case SDL_CONTROLLER_BUTTON_B: return PADB_B;
    case SDL_CONTROLLER_BUTTON_X: return PADB_X;
    case SDL_CONTROLLER_BUTTON_Y: return PADB_Y;
    case SDL_CONTROLLER_BUTTON_BACK: return PADB_VIEW;
    case SDL_CONTROLLER_BUTTON_START: return PADB_MENU;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return PADB_L3;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return PADB_R3;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return PADB_L1;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return PADB_R1;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return PADB_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return PADB_RIGHT;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return PADB_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return PADB_LEFT;
    default: return 0;
    }
}

/* Every controller is one player's: buttons add up, and the stick pushed furthest wins. */
static void pad_read(PadIn* in)
{
    int i, b;
    memset(in, 0, sizeof *in);
    for (i = 0; i < PAD_MAX; i++) {
        SDL_GameController* c = s_pad[i];
        float x, y, t;
        if (!c) continue;
        for (b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
            if (SDL_GameControllerGetButton(c, (SDL_GameControllerButton)b)) in->buttons |= pad_bit(b);
        x = pad_axis(c, SDL_CONTROLLER_AXIS_LEFTX); y = pad_axis(c, SDL_CONTROLLER_AXIS_LEFTY);
        if (x * x + y * y > in->lx * in->lx + in->ly * in->ly) { in->lx = x; in->ly = y; }
        x = pad_axis(c, SDL_CONTROLLER_AXIS_RIGHTX); y = pad_axis(c, SDL_CONTROLLER_AXIS_RIGHTY);
        if (x * x + y * y > in->rx * in->rx + in->ry * in->ry) { in->rx = x; in->ry = y; }
        t = pad_axis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT);  if (t > in->lt) in->lt = t;
        t = pad_axis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT); if (t > in->rt) in->rt = t;
    }
    in->buttons |= s_latch | s_keys;
    s_latch = 0;
}

/* ---- what the menus and the mission are handed -------------------------------------- */
static SDL_Event* pad_push(Uint32 type)
{
    SDL_Event* e;
    if (s_qw - s_qr >= PAD_QUEUE) return NULL;
    e = &s_q[s_qw++ % PAD_QUEUE];
    memset(e, 0, sizeof *e);
    e->type = type;
    e->common.timestamp = SDL_GetTicks();
    return e;
}

static void pad_push_motion(Uint32 win, int xrel, int yrel)
{
    SDL_Event* e = pad_push(SDL_MOUSEMOTION);
    if (!e) return;
    e->motion.windowID = win;
    e->motion.which = PAD_WHICH;
    e->motion.state = s_core.ldown ? SDL_BUTTON_LMASK : 0;
    e->motion.x = (int)s_x; e->motion.y = (int)s_y;
    e->motion.xrel = xrel;  e->motion.yrel = yrel;
}

static void pad_push_button(Uint32 win, int down, Uint8 button, int clicks, float x, float y)
{
    SDL_Event* e = pad_push(down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP);
    if (!e) return;
    e->button.windowID = win;
    e->button.which = PAD_WHICH;
    e->button.button = button;
    e->button.state = down ? SDL_PRESSED : SDL_RELEASED;
    e->button.clicks = (Uint8)clicks;
    e->button.x = (int)x; e->button.y = (int)y;
}

static void pad_push_key(Uint32 win, SDL_Keycode sym)
{
    int down;
    for (down = 1; down >= 0; down--) {
        SDL_Event* e = pad_push(down ? SDL_KEYDOWN : SDL_KEYUP);
        if (!e) return;
        e->key.windowID = win;
        e->key.state = down ? SDL_PRESSED : SDL_RELEASED;
        e->key.keysym.sym = sym;
        e->key.keysym.scancode = SDL_GetScancodeFromKey(sym);
    }
}

static void pad_command(int what, int arg, float x, float y, float size)
{
    PadCommand* c;
    if (s_cw - s_cr >= PAD_CMDS) return;
    c = &s_cmd[s_cw++ % PAD_CMDS];
    c->what = what; c->arg = arg; c->x = x; c->y = y; c->size = size; c->add = s_add;
}

static void pad_carry_out(const PadAct* a, Uint32 win)
{
    static const SDL_Keycode ARROW[4] = { SDLK_UP, SDLK_RIGHT, SDLK_DOWN, SDLK_LEFT };
    switch (a->what) {
    case PADA_LDOWN: pad_push_button(win, 1, SDL_BUTTON_LEFT, a->arg, s_x, s_y); break;
    case PADA_LUP:   pad_push_button(win, 0, SDL_BUTTON_LEFT, a->arg, s_x, s_y); break;
    case PADA_TAP:
        /* THE SECOND TAP LANDS WHERE THE FIRST DID. The first may have been drawn to a
           unit beside the pointer; now that it is selected nothing draws the second one,
           and beside the unit it would be an order to move there. */
        if (a->arg != 2) { s_tap_x = s_press_x; s_tap_y = s_press_y; }
        pad_push_button(win, 1, SDL_BUTTON_LEFT, a->arg, s_tap_x, s_tap_y);
        pad_push_button(win, 0, SDL_BUTTON_LEFT, a->arg, s_tap_x, s_tap_y);
        break;
    case PADA_RCLICK:
        pad_push_button(win, 1, SDL_BUTTON_RIGHT, 1, s_x, s_y);
        pad_push_button(win, 0, SDL_BUTTON_RIGHT, 1, s_x, s_y);
        break;
    case PADA_ESCAPE: pad_push_key(win, SDLK_ESCAPE); break;
    case PADA_ENTER:  pad_push_key(win, SDLK_RETURN); break;
    case PADA_ARROW:  pad_push_key(win, ARROW[a->arg & 3]); break;
    case PADA_WHEEL: {
        SDL_Event* e = pad_push(SDL_MOUSEWHEEL);
        if (e) { e->wheel.windowID = win; e->wheel.which = PAD_WHICH; e->wheel.y = a->arg; }
        break;
    }
    case PADA_ATTACK_MOVE: case PADA_ORDER_PICK:
        pad_command(a->what, a->arg, s_ctx.snap ? s_ctx.snap_x : s_x,
                    s_ctx.snap ? s_ctx.snap_y : s_y, 0.0f);
        break;
    default: pad_command(a->what, a->arg, s_x, s_y, a->f); break;
    }
}

/* ONE STEP, once for each time a loop empties the queue, which is once a frame. */
static void pad_step(void)
{
    SDL_Window* win = SDL_GetKeyboardFocus();
    const double now = pad_now();
    const Uint32 id = win ? SDL_GetWindowID(win) : 0;
    float dt = (float)((now - s_last) / 1000.0);
    PadOut out;
    PadIn in;
    PadEnv env;
    int i, w = 0, h = 0, pend;

    s_last = now;
    if (dt > 0.05f) dt = 0.05f;             /* a stall must not throw the pointer */
    if (dt < 0.0f) dt = 0.0f;
    if (!s_mission) s_cr = s_cw;            /* no mission is left to carry these out */

    pad_read(&in);
    if (win) SDL_GetWindowSize(win, &w, &h);
    if (!win || w < 1 || h < 1 || s_lost) {
        /* Another program has the keyboard, or there is nothing to read any more. */
        const int pause = s_lost && s_mission && s_active && win;
        memset(&out, 0, sizeof out);
        pad_core_release(&s_core, &out);
        s_core.mute = ~0u;
        s_core.prev = 0;
        for (i = 0; i < out.count; i++) pad_carry_out(&out.act[i], id);
        s_camx = s_camy = s_box = s_swell = 0.0f;
        s_keys = 0;
        s_wheel = 0; s_slice = -1;
        s_add = 0;
        if (pause) pad_push_key(id, SDLK_ESCAPE);
        if (win) s_lost = 0;
        return;
    }
    if (!s_have) {
        int mx = 0, my = 0;
        SDL_GetMouseState(&mx, &my);
        s_x = (float)mx; s_y = (float)my;
        s_have = 1;
    }

    memset(&env, 0, sizeof env);
    env.now = now;
    env.dt = dt;
    env.mission = s_mission;
    env.field = s_mission && s_ctx.field;
    env.armed = s_mission && s_ctx.armed;
    env.slow = s_mission ? s_ctx.slow : 1.0f;
    env.height = (float)h;
    pend = s_core.pend;
    pad_core_step(&s_core, &in, &env, &out);
    s_add = s_mission && (s_core.prev & PADB_L1);
    s_camx = out.camx; s_camy = out.camy; s_box = out.box; s_frame = out.frame; s_swell = out.swell;
    s_wheel = out.wheel; s_slice = out.slice;

    if (s_core.prev || out.dx != 0.0f || out.dy != 0.0f || s_camx != 0.0f || s_camy != 0.0f)
        s_active = 1;
    if ((out.dx != 0.0f || out.dy != 0.0f) && !SDL_GetRelativeMouseMode()) {
        const int ox = (int)s_x, oy = (int)s_y;
        s_x += out.dx; s_y += out.dy;
        if (s_x < 0.0f) s_x = 0.0f;
        if (s_y < 0.0f) s_y = 0.0f;
        if (s_x > (float)(w - 1)) s_x = (float)(w - 1);
        if (s_y > (float)(h - 1)) s_y = (float)(h - 1);
        s_moved = now;
        /* The system pointer goes along, so a hand on the mouse or the trackpad carries on
           from here and the window keeps its mouse focus, which edge scrolling asks for. */
        if ((int)s_x != ox || (int)s_y != oy) {
            SDL_WarpMouseInWindow(win, (int)s_x, (int)s_y);
            pad_push_motion(id, (int)s_x - ox, (int)s_y - oy);
        }
    }
    if (s_core.pend && !pend) {             /* a press is aimed when it is made */
        s_press_x = s_ctx.snap ? s_ctx.snap_x : s_x;
        s_press_y = s_ctx.snap ? s_ctx.snap_y : s_y;
    }
    for (i = 0; i < out.count; i++) pad_carry_out(&out.act[i], id);
}

/* A real event: the controller's own are taken here, and the echo of a moved pointer is
   dropped. 0 when the caller is not to see it. */
static int pad_filter(const SDL_Event* e)
{
    switch (e->type) {
    case SDL_CONTROLLERDEVICEADDED:   pad_open(e->cdevice.which); return 0;
    case SDL_CONTROLLERDEVICEREMOVED: pad_closed(e->cdevice.which); return 0;
    case SDL_CONTROLLERBUTTONDOWN:    s_latch |= pad_bit(e->cbutton.button); return 0;
    case SDL_CONTROLLERBUTTONUP: case SDL_CONTROLLERAXISMOTION:
    case SDL_CONTROLLERDEVICEREMAPPED:
    case SDL_JOYAXISMOTION: case SDL_JOYBALLMOTION: case SDL_JOYHATMOTION:
    case SDL_JOYBUTTONDOWN: case SDL_JOYBUTTONUP:
    case SDL_JOYDEVICEADDED: case SDL_JOYDEVICEREMOVED:
        return 0;
    case SDL_MOUSEMOTION:
        if (pad_now() - s_moved < PAD_ECHO_MS) return 0;
        s_x = (float)e->motion.x; s_y = (float)e->motion.y;
        s_have = 1;
        s_active = 0;
        return 1;
    case SDL_MOUSEBUTTONDOWN:
        s_active = 0;
        return 1;
    case SDL_KEYDOWN: case SDL_KEYUP: {
        /* THE DECK'S BACK BUTTONS come as keys, for a pad as Steam presents it has no
           buttons left: Page Up and Page Down are the frame's, in a mission and with a
           controller there, and nobody else's then. */
        const unsigned k = e->key.keysym.sym == SDLK_PAGEUP ? PADB_GROW
                         : e->key.keysym.sym == SDLK_PAGEDOWN ? PADB_SHRINK : 0;
        int i, pads = 0;
        if (!k) return 1;
        for (i = 0; i < PAD_MAX; i++) pads += s_pad[i] != NULL;
        if (e->type == SDL_KEYUP) { const int mine = (s_keys & k) != 0; s_keys &= ~k; return !mine; }
        if (!pads || !s_mission) return 1;
        if (!e->key.repeat) { s_latch |= k; s_keys |= k; }
        return 0;
    }
    default:
        return 1;
    }
}

int pad_poll_event(SDL_Event* e)
{
    if (!e || !pad_start()) return SDL_PollEvent(e);
    for (;;) {
        if (s_qr != s_qw) { *e = s_q[s_qr++ % PAD_QUEUE]; return 1; }
        while (SDL_PollEvent(e)) {
            /* scripted input is not a hand: it neither moves our pointer nor waits for it */
            if (e->type == SDL_MOUSEMOTION && e->motion.which == PAD_SCRIPT_WHICH) return 1;
            if (pad_filter(e)) return 1;
        }
        if (s_ticked) { s_ticked = 0; return 0; }
        s_ticked = 1;
        pad_step();
    }
}

Uint32 pad_get_mouse_state(int* x, int* y)
{
    const Uint32 b = SDL_GetMouseState(x, y);
    if (!s_active || !s_have) return b;
    if (x) *x = (int)s_x;
    if (y) *y = (int)s_y;
    return b | (s_core.ldown ? SDL_BUTTON_LMASK : 0);
}

SDL_Keymod pad_get_mod_state(void)
{
    const int m = (int)SDL_GetModState();
    return (SDL_Keymod)(s_add ? m | KMOD_LSHIFT : m);
}

void pad_mission_begin(const PadMission* m) { s_ctx = *m; s_mission = 1; }
void pad_mission_end(void) { s_mission = 0; memset(&s_ctx, 0, sizeof s_ctx); }

int pad_take(PadCommand* out)
{
    if (s_cr == s_cw) return 0;
    *out = s_cmd[s_cr++ % PAD_CMDS];
    return 1;
}

int pad_active(void) { return s_active; }

void pad_camera(float* x, float* y) { *x = s_camx; *y = s_camy; }

float pad_frame(void) { return s_box > 0.0f ? s_box : s_frame; }

float pad_swell(void) { return s_swell; }

void pad_frame_reset(void) { pad_frame_small(&s_core); s_frame = 0.0f; }

int pad_wheel(int* slice)
{
    if (slice) *slice = s_slice;
    return s_wheel;
}

void pad_wheel_close(void)
{
    pad_wheel_shut(&s_core);
    s_wheel = 0;
    s_slice = -1;
}
