/* pad_input.c against a real SDL with a virtual controller and no visible window. */
#include <stdio.h>
#include <string.h>
#include "pad_input.h"
#include "pad_core.h"

static int fails, checks;
#define CHECK(x) do { checks++; if (!(x)) { fails++; printf("FAIL %s:%d %s\n", __func__, __LINE__, #x); } } while (0)
static SDL_Joystick *J; static int V; static SDL_Window *W;
static SDL_Event got[256]; static int n; static PadCommand cmd[16]; static int nc;
static PadMission M; static int mission;

static void frame(void)
{
    SDL_Event e; PadCommand k;
    if (mission) pad_mission_begin(&M);
    while (SDL_PollEvent(&e)) if (n < 256) got[n++] = e;
    pad_mission_end();
    while (pad_take(&k)) if (nc < 16) cmd[nc++] = k;
    SDL_Delay(5);
}
static void frames(int k) { while (k--) frame(); }
static void clear(void) { n = nc = 0; }
static int count(Uint32 type) { int i, c = 0; for (i = 0; i < n; i++) c += got[i].type == type; return c; }
static SDL_Event *first(Uint32 type) { int i; for (i = 0; i < n; i++) if (got[i].type == type) return &got[i]; return NULL; }
static void button(int b, int down) { SDL_JoystickSetVirtualButton(J, b, (Uint8)down); }
static void axis(int a, float v) { SDL_JoystickSetVirtualAxis(J, a, (Sint16)(v * 32767)); }

int main(void)
{
    SDL_Event e, *p; int x, y, x0, y0;
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("PADSDL|FAIL|%s\n", SDL_GetError()); return 1; }
    W = SDL_CreateWindow("pad", 0, 0, 1280, 800, SDL_WINDOW_SHOWN);
    if (W) SDL_RaiseWindow(W);
    frames(3);
    if (!W || SDL_GetKeyboardFocus() != W) { printf("PADSDL|FAIL|no focused window: %s\n", SDL_GetError()); return 1; }
    V = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
    CHECK(V >= 0); J = SDL_JoystickOpen(V); CHECK(J != NULL);
    if (!J) { printf("PADSDL|FAIL|%s\n", SDL_GetError()); return 1; }
    axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, -1); axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -1);
    clear(); frames(5);
    CHECK(count(SDL_MOUSEBUTTONDOWN) == 0 && !pad_active());

    /* the stick is a pointer, and every reader agrees where it is */
    pad_get_mouse_state(&x0, &y0); axis(0, 1); frames(20); axis(0, 0); frames(2);
    pad_get_mouse_state(&x, &y);
    CHECK(x > x0 + 20 && y == y0 && pad_active());
    p = first(SDL_MOUSEMOTION); CHECK(p && p->motion.which == PAD_WHICH);

    /* a menu: A is the left button, B is Escape */
    clear(); button(0, 1); frames(2); CHECK(SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK);
    button(0, 0); frames(2);
    CHECK(count(SDL_MOUSEBUTTONDOWN) == 1 && count(SDL_MOUSEBUTTONUP) == 1);
    p = first(SDL_MOUSEBUTTONDOWN); CHECK(p && p->button.button == SDL_BUTTON_LEFT && p->button.x == x);
    clear(); button(1, 1); frames(2); button(1, 0); frames(2);
    p = first(SDL_KEYDOWN); CHECK(p && p->key.keysym.sym == SDLK_ESCAPE && count(SDL_KEYUP) == 1);

    /* pressed and let go between two frames is still a press */
    clear(); button(0, 1); SDL_PumpEvents(); button(0, 0); SDL_PumpEvents(); frames(3);
    CHECK(count(SDL_MOUSEBUTTONDOWN) == 1 && count(SDL_MOUSEBUTTONUP) == 1);

    /* a mission: a tap lands on the aim point, and its double lands there too */
    mission = 1; M.field = 1; M.slow = 1; M.snap = 1; M.snap_x = 300; M.snap_y = 200;
    frames(120); clear();
    button(0, 1); frames(4); CHECK(n == 0); button(0, 0); frames(2);
    p = first(SDL_MOUSEBUTTONDOWN); CHECK(p && p->button.x == 300 && p->button.y == 200 && p->button.clicks == 1);
    M.snap = 0; clear(); button(0, 1); frames(4); button(0, 0); frames(2);
    p = first(SDL_MOUSEBUTTONUP); CHECK(p && p->button.x == 300 && p->button.clicks == 2);

    /* commands, and L1 as Shift only inside the mission */
    clear(); button(9, 1); button(3, 1); frames(3);
    CHECK(nc == 1 && cmd[0].what == PADA_SELECT_VIEW && cmd[0].add == 1 && (SDL_GetModState() & KMOD_SHIFT));
    button(9, 0); button(3, 0); frames(2); CHECK(!(SDL_GetModState() & KMOD_SHIFT));
    clear(); axis(3, -1); frames(2); { float cx, cy; pad_camera(&cx, &cy); CHECK(cy < -0.9f); } axis(3, 0); frames(2);
    clear(); axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 1); frames(100);
    CHECK(pad_frame() > 0);
    axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -1); frames(2);
    CHECK(nc == 1 && cmd[0].what == PADA_BOX_DONE && cmd[0].size > 0 && n == 0);

    /* the order wheel: a flick up lands on the aim point; a mission can close the other one */
    clear(); M.snap = 1; axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 1); frames(3); axis(1, -1); frames(3);
    { int s; CHECK(pad_wheel(&s) == PADW_ORDER && s == 0); }
    axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, -1); frames(2); axis(1, 0); frames(2); M.snap = 0;
    CHECK(nc == 1 && cmd[0].what == PADA_ORDER_PICK && cmd[0].arg == 0 && cmd[0].x == 300 && !pad_wheel(NULL));
    clear(); button(10, 1); frames(3); CHECK(pad_wheel(NULL) == PADW_BUILD); pad_wheel_close(); frames(3);
    CHECK(!pad_wheel(NULL)); button(10, 0); frames(2); CHECK(nc == 0 && n == 0);

    /* the frame's keys are the controller's in a mission and the menu's own outside one */
    memset(&e, 0, sizeof e); e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_PAGEUP;
    clear(); SDL_PushEvent(&e); frames(20); CHECK(count(SDL_KEYDOWN) == 0 && pad_frame() > 0);
    e.type = SDL_KEYUP; SDL_PushEvent(&e); frames(2); CHECK(count(SDL_KEYUP) == 0);
    { float was = pad_frame(); frames(5); CHECK(pad_frame() == was); }
    clear(); button(0, 1); frames(4); button(0, 0); frames(2);
    CHECK(nc == 1 && cmd[0].what == PADA_BOX_DONE && n == 0); pad_frame_reset(); frames(2); CHECK(pad_frame() == 0);
    mission = 0; frames(3); clear(); e.type = SDL_KEYDOWN; SDL_PushEvent(&e); frames(2); CHECK(count(SDL_KEYDOWN) == 1);
    e.type = SDL_KEYUP; SDL_PushEvent(&e); frames(2); CHECK(count(SDL_KEYUP) == 1); mission = 1; frames(3);

    /* a hand on the mouse takes over */
    SDL_Delay(150); memset(&e, 0, sizeof e); e.type = SDL_MOUSEMOTION; e.motion.x = 50; e.motion.y = 60;
    clear(); SDL_PushEvent(&e); frame(); CHECK(count(SDL_MOUSEMOTION) == 1 && !pad_active());

    /* unplugged in a mission with a button held: the press is let go and the game pauses */
    M.field = 0; button(0, 1); frames(3); clear();
    SDL_JoystickClose(J); SDL_JoystickDetachVirtual(V); frames(5);
    CHECK(count(SDL_MOUSEBUTTONUP) == 1);
    p = first(SDL_KEYDOWN); CHECK(p && p->key.keysym.sym == SDLK_ESCAPE && count(SDL_KEYDOWN) == 1);

    SDL_DestroyWindow(W); SDL_Quit();
    printf("PADSDL|%s|checks=%d|fails=%d\n", fails ? "FAIL" : "PASS", checks, fails);
    return fails != 0;
}
