/* The rules of the controller, step by step, with no SDL and no game. tests/pad/run.sh */
#include <stdio.h>
#include "pad_core.h"

static PadCore C; static PadIn I; static PadEnv E; static PadOut O;
static int fails, checks;
#define CHECK(x) do { checks++; if (!(x)) { fails++; printf("FAIL %s:%d %s\n", __func__, __LINE__, #x); } } while (0)

static int seen[64], arg_of[64]; static float f_of[64];

static void fresh(int mission, int field)
{
    pad_core_init(&C); memset(&I, 0, sizeof I); memset(&E, 0, sizeof E);
    C.mission = mission;
    E.now = 1000; E.dt = 0.01f; E.mission = mission; E.field = field; E.slow = 1; E.height = 800;
    memset(seen, 0, sizeof seen);
}
/* run ms milliseconds in steps of ten, counting what comes out */
static void run(int ms)
{
    int t, i;
    for (t = 0; t < ms; t += 10) {
        E.now += 10;
        pad_core_step(&C, &I, &E, &O);
        for (i = 0; i < O.count; i++) { seen[O.act[i].what]++; arg_of[O.act[i].what] = O.act[i].arg; f_of[O.act[i].what] = O.act[i].f; }
    }
}
static int total(void) { int i, n = 0; for (i = 0; i < 64; i++) n += seen[i]; return n; }
static void press(unsigned b, int ms) { I.buttons |= b; run(ms); I.buttons &= ~b; run(10); }

static void stick(void)
{
    float x, y, m;
    PadTune t = pad_tune_default();
    pad_stick(&t, 0.10f, 0.10f, t.curve, &x, &y); CHECK(x == 0 && y == 0);
    pad_stick(&t, 0.19f, 0, t.curve, &x, &y); CHECK(x > 0 && x < 0.01f);        /* no jump */
    pad_stick(&t, 1, 0, t.curve, &x, &y); CHECK(x > 0.999f && y == 0);
    pad_stick(&t, 0.72f, 0.72f, t.curve, &x, &y); m = sqrtf(x * x + y * y);
    CHECK(m > 0.99f && m < 1.01f && fabsf(x - y) < 1e-5f);                       /* round */
    pad_stick(&t, NAN, 0, t.curve, &x, &y); CHECK(x == 0 && y == 0);
    /* near a unit a gentle push is held back and a full one is not */
    fresh(1, 1); I.lx = 0.4f; run(10); m = O.dx; E.slow = 0.5f; run(10); CHECK(m > 0 && O.dx < m * 0.6f && O.dx >= m * 0.5f);
    fresh(1, 1); I.lx = 1; run(10); m = O.dx; E.slow = 0.5f; run(10); CHECK(m > 0 && fabsf(O.dx - m) < 1e-3f);
    /* the width of the Deck's screen in well under a second; a menu is slower */
    CHECK(m * 100.0f > 1280 * 1.3f); fresh(0, 0); I.lx = 1; run(10); CHECK(O.dx > 0 && O.dx < m * 0.7f);
}
static void tap_and_double(void)
{
    fresh(1, 1); press(PADB_A, 50);
    CHECK(seen[PADA_TAP] == 1 && arg_of[PADA_TAP] == 1 && total() == 1);
    run(100); press(PADB_A, 50); CHECK(seen[PADA_TAP] == 2 && arg_of[PADA_TAP] == 2);
    run(100); press(PADB_A, 50); CHECK(seen[PADA_TAP] == 3 && arg_of[PADA_TAP] == 1);
    fresh(1, 1); press(PADB_A, 50); run(500); press(PADB_A, 50); CHECK(arg_of[PADA_TAP] == 1);   /* late */
    fresh(1, 1); press(PADB_A, 50); I.lx = 1; run(150); I.lx = 0; press(PADB_A, 50);
    CHECK(arg_of[PADA_TAP] == 1);                                                                 /* far */
}
static void trigger(void)
{
    fresh(1, 1); I.rt = 0.6f; run(20); I.rt = 0.45f; run(20); CHECK(total() == 0);  /* still down */
    I.rt = 0.2f; run(10); CHECK(seen[PADA_TAP] == 1);
    fresh(1, 1); I.rt = 1; I.buttons = PADB_A; run(20); I.rt = 0; run(20); CHECK(total() == 0);  /* one button */
    I.buttons = 0; run(10); CHECK(seen[PADA_TAP] == 1);
}
static void box(void)
{
    float a;
    fresh(1, 1); I.buttons = PADB_A; run(300); a = O.box; run(300);
    CHECK(a > 0 && O.box > a); run(5000); CHECK(fabsf(O.box - 0.42f * 800) < 0.01f);
    I.buttons = 0; run(10);
    CHECK(seen[PADA_BOX_DONE] == 1 && seen[PADA_TAP] == 0 && fabsf(f_of[PADA_BOX_DONE] - 336) < 0.01f && O.box == 0);
    /* it grows from the press on, hardly at first and then faster; let go early it was a tap */
    fresh(1, 1); I.buttons = PADB_A; run(20); CHECK(O.swell > 0 && O.swell < 1 && O.box == 0);
    run(200); a = O.swell; CHECK(a > 8 && a < 20 && O.box == 0);
    { float b, d; run(30); b = O.box; CHECK(b > 17 + a && b < 17 + a + 6 && O.swell == 0);      /* no jump */
      run(300); d = O.box - b; b = O.box; run(300); CHECK(O.box - b > d * 1.2f); }
    I.buttons = 0; run(10); CHECK(seen[PADA_BOX_DONE] == 1);
    fresh(1, 1); press(PADB_A, 200); CHECK(seen[PADA_TAP] == 1 && arg_of[PADA_TAP] == 1 && total() == 1 && O.box == 0 && O.swell == 0);
    run(100); press(PADB_A, 60); CHECK(arg_of[PADA_TAP] == 2);
    fresh(1, 1); press(PADB_A, 260); CHECK(seen[PADA_BOX_DONE] == 1 && !seen[PADA_TAP]);
    /* a large frame starts at once and as slowly, and an armed order's stands still */
    fresh(1, 1); press(PADB_VIEW, 30); I.buttons = PADB_A; run(20); CHECK(O.box > 128 && O.box < 129.5f);
    fresh(1, 1); E.armed = 1; I.buttons = PADB_A; run(200); CHECK(O.swell == 0 && O.box == 0); E.armed = 0; I.buttons = 0;
    /* B drops it, does not also deselect, and the held button is spent */
    fresh(1, 1); I.buttons = PADB_A; run(400); I.buttons |= PADB_B; run(50);
    CHECK(seen[PADA_BOX_CANCEL] == 1 && seen[PADA_RCLICK] == 0 && O.box == 0);
    I.buttons = 0; run(50); CHECK(total() == 1);
    press(PADB_A, 50); CHECK(seen[PADA_TAP] == 1);
}
static void frame(void)
{
    float a, b;
    /* a press of the button is a step, holding it goes on, and it stops at both ends */
    fresh(1, 1); run(10); CHECK(O.frame == 0);
    press(PADB_GROW, 10); a = O.frame; CHECK(a > 0.05f * 800 && a < 0.08f * 800);
    I.buttons = PADB_GROW; run(300); b = O.frame; CHECK(b > a * 1.5f); run(4000); CHECK(fabsf(O.frame - 0.42f * 800) < 0.01f);
    I.buttons = PADB_SHRINK; run(300); CHECK(O.frame > 0 && O.frame < 0.42f * 800); run(4000); CHECK(O.frame == 0);
    I.buttons = 0; run(10); CHECK(total() == 0);
    /* View: a first size, back to small, and back to the last one */
    fresh(1, 1); press(PADB_VIEW, 30); CHECK(fabsf(O.frame - 0.16f * 800) < 0.01f);
    press(PADB_GROW, 10); a = O.frame; press(PADB_VIEW, 30); CHECK(O.frame == 0);
    press(PADB_VIEW, 30); CHECK(fabsf(O.frame - a) < 0.01f && total() == 0);
    /* L1 and the right stick: up is larger, and the camera stands still */
    fresh(1, 1); I.buttons = PADB_L1; I.ry = -1; run(400); a = O.frame; CHECK(a > 0 && O.camy == 0);
    I.ry = 0; I.rx = 1; run(100); CHECK(O.frame == a && O.camx == 0);
    I.rx = 0; I.ry = 1; run(2000); CHECK(O.frame == 0); I.buttons = 0; run(10); CHECK(O.camy > 0.99f && O.frame == 0);
    /* A with a large frame selects and is never a click, twice as little */
    fresh(1, 1); press(PADB_VIEW, 30); press(PADB_A, 50); press(PADB_A, 50);
    CHECK(seen[PADA_BOX_DONE] == 2 && total() == 2 && fabsf(f_of[PADA_BOX_DONE] - 128) < 3);
    /* something was selected: small, and the very next press is a first click */
    pad_frame_small(&C); press(PADB_A, 50); CHECK(seen[PADA_TAP] == 1 && arg_of[PADA_TAP] == 1 && O.frame == 0);
    /* holding A grows on from the size there is, off the field A is an ordinary press */
    fresh(1, 1); press(PADB_VIEW, 30); I.buttons = PADB_A; run(310); CHECK(O.box >= 128 && O.box < 190);
    E.field = 0; I.buttons = 0; run(10); seen[PADA_BOX_DONE] = 0; press(PADB_A, 50); CHECK(seen[PADA_LDOWN] == 1 && !seen[PADA_BOX_DONE]);
    /* B takes a large frame back before it deselects; with an armed verb it is the verb's */
    fresh(1, 1); press(PADB_VIEW, 30); press(PADB_B, 30); CHECK(O.frame == 0 && total() == 0);
    press(PADB_B, 30); CHECK(seen[PADA_RCLICK] == 1);
    fresh(1, 0); press(PADB_VIEW, 30); press(PADB_B, 30); CHECK(O.frame > 0 && seen[PADA_RCLICK] == 1);
    /* an armed order is one click of a large frame too, however long it is held */
    fresh(1, 1); press(PADB_VIEW, 30); E.armed = 1; press(PADB_A, 600);
    CHECK(seen[PADA_TAP] == 1 && total() == 1 && O.box == 0 && O.frame > 0);
    press(PADB_B, 30); CHECK(seen[PADA_RCLICK] == 1 && O.frame > 0);
    /* a wheel leaves the size alone, on the step it opens and after */
    fresh(1, 1); press(PADB_VIEW, 30); a = O.frame; I.lt = 1; run(10); CHECK(O.wheel && O.frame == a);
    run(100); CHECK(O.frame == a); I.lt = 0; run(30); CHECK(!O.wheel && O.frame == a);
    /* a menu has no frame */
    fresh(0, 0); press(PADB_VIEW | PADB_GROW, 100); CHECK(O.frame == 0 && total() == 0);
}
static void off_the_field(void)
{
    fresh(1, 0); I.buttons = PADB_A; run(600); CHECK(seen[PADA_LDOWN] == 1 && O.box == 0);
    I.buttons = 0; run(10); CHECK(seen[PADA_LUP] == 1 && total() == 2);
    /* a press that began on the sidebar stays a press when the pointer leaves it */
    fresh(1, 0); I.buttons = PADB_A; run(20); E.field = 1; run(600); I.buttons = 0; run(10);
    CHECK(seen[PADA_LUP] == 1 && total() == 2);
}
static void groups(void)
{
    fresh(1, 1); I.buttons = PADB_RIGHT; run(100); CHECK(total() == 0);
    I.buttons = 0; run(10); CHECK(seen[PADA_GROUP_RECALL] == 1 && arg_of[PADA_GROUP_RECALL] == 1);
    run(100); press(PADB_RIGHT, 50); CHECK(seen[PADA_GROUP_JUMP] == 1 && seen[PADA_GROUP_RECALL] == 1);
    fresh(1, 1); press(PADB_UP, 50); press(PADB_LEFT, 50); CHECK(seen[PADA_GROUP_RECALL] == 2 && !seen[PADA_GROUP_JUMP]);
    fresh(1, 1); press(PADB_DOWN, 2000); CHECK(seen[PADA_GROUP_SAVE] == 1 && arg_of[PADA_GROUP_SAVE] == 2 && total() == 1);
}
static void buttons(void)
{
    fresh(1, 1);
    press(PADB_B, 30); CHECK(seen[PADA_RCLICK] == 1);
    press(PADB_X, 30); CHECK(seen[PADA_ATTACK_MOVE] == 1);
    press(PADB_Y, 30); CHECK(seen[PADA_SELECT_VIEW] == 1);
    press(PADB_L3, 30); CHECK(seen[PADA_CENTRE] == 1);
    press(PADB_R3, 30); CHECK(seen[PADA_ZOOM] == 1);
    press(PADB_MENU, 30); CHECK(seen[PADA_ESCAPE] == 1 && total() == 6);
    press(PADB_L1 | PADB_R1, 30); CHECK(total() == 6);
    I.ry = -1; run(10); CHECK(O.camy < -0.99f && O.camx == 0);
}
static void menus(void)
{
    fresh(0, 0);
    press(PADB_A, 30); CHECK(seen[PADA_LDOWN] == 1 && seen[PADA_LUP] == 1);
    press(PADB_B, 30); CHECK(seen[PADA_ESCAPE] == 1);
    press(PADB_MENU, 30); CHECK(seen[PADA_ENTER] == 1);
    press(PADB_X | PADB_Y | PADB_L3 | PADB_R3, 30); CHECK(total() == 4);
    press(PADB_DOWN, 300); CHECK(seen[PADA_ARROW] == 1 && arg_of[PADA_ARROW] == 2);
    press(PADB_DOWN, 1000); CHECK(seen[PADA_ARROW] >= 5 && seen[PADA_ARROW] <= 8);
    I.ry = 1; run(500); CHECK(seen[PADA_WHEEL] >= 4 && arg_of[PADA_WHEEL] == -1 && O.camy == 0);
}
static void change_of_hands(void)
{
    /* the press that opened the dialog is dead in the dialog until let go */
    fresh(1, 1); I.buttons = PADB_MENU | PADB_A; run(20); E.mission = 0; run(500);
    CHECK(seen[PADA_ESCAPE] == 1 && total() == 1);
    I.buttons = 0; run(10); CHECK(total() == 1);
    press(PADB_A, 30); CHECK(seen[PADA_LDOWN] == 1);
    /* a sidebar press in flight gets its release, a box is dropped */
    fresh(1, 0); I.buttons = PADB_A; run(20); E.mission = 0; run(20); CHECK(seen[PADA_LUP] == 1);
    fresh(1, 1); I.buttons = PADB_A; run(400); E.mission = 0; run(20); CHECK(seen[PADA_BOX_CANCEL] == 1 && !seen[PADA_BOX_DONE]);
    /* a direction held across it neither saves nor recalls a group */
    fresh(0, 0); I.buttons = PADB_UP; run(20); E.mission = 1; run(900); I.buttons = 0; run(10);
    CHECK(!seen[PADA_GROUP_SAVE] && !seen[PADA_GROUP_RECALL]);
}
static void order_wheel(void)
{
    /* hold, point, let go; the stick that points neither moves the pointer nor, still over
       when the wheel has closed, throws it */
    fresh(1, 1); I.lt = 1; run(20); CHECK(O.wheel == PADW_ORDER && O.slice == -1);
    I.lx = 1; run(50); CHECK(O.slice == 2 && O.dx == 0);
    I.lt = 0; run(10); CHECK(seen[PADA_ORDER_PICK] == 1 && arg_of[PADA_ORDER_PICK] == 2 && O.wheel == 0);
    run(100); CHECK(O.dx == 0 && total() == 1);
    I.lx = 0; run(10); I.lx = 1; run(10); CHECK(O.dx > 0);
    /* all eight, clockwise from the top, on the other stick */
    { int k; for (k = 0; k < 8; k++) {
        fresh(1, 1); I.lt = 1; run(20); I.rx = sinf((float)k * 0.785398f); I.ry = -cosf((float)k * 0.785398f);
        run(20); CHECK(O.slice == k && O.camx == 0 && O.camy == 0); } }
    /* a stick already over when it opens is not pointing */
    fresh(1, 1); I.lx = 1; run(20); I.lt = 1; run(200); CHECK(O.slice == -1);
    I.lt = 0; run(10); CHECK(total() == 0);
    /* a flick: the stick springs back a moment before the trigger comes up. Later it is nothing */
    fresh(1, 1); I.lt = 1; run(20); I.ly = -1; run(30); I.ly = 0; run(100); I.lt = 0; run(10); CHECK(seen[PADA_ORDER_PICK] == 1);
    fresh(1, 1); I.lt = 1; run(20); I.ly = -1; run(30); I.ly = 0; run(400); CHECK(O.slice == -1); I.lt = 0; run(10); CHECK(total() == 0);
    /* on the line between two slices it does not flicker */
    fresh(1, 1); I.lt = 1; run(20); I.lx = sinf(0.36f); I.ly = -cosf(0.36f); run(20); CHECK(O.slice == 0);
    I.lx = sinf(0.43f); I.ly = -cosf(0.43f); run(20); CHECK(O.slice == 0);
    I.lx = sinf(0.60f); I.ly = -cosf(0.60f); run(20); CHECK(O.slice == 1);
    /* B closes and does nothing else; A orders at once and is no click afterwards */
    fresh(1, 1); I.lt = 1; run(20); I.ly = 1; run(20); press(PADB_B, 30); CHECK(O.wheel == 0 && total() == 0);
    I.lt = 0; run(20); CHECK(total() == 0);
    fresh(1, 1); I.lt = 1; run(20); I.ly = 1; run(20); press(PADB_A, 400);
    CHECK(seen[PADA_ORDER_PICK] == 1 && total() == 1 && O.box == 0); I.lt = 0; run(20); CHECK(total() == 1);
    /* not over a press in flight, not in a menu, and a dialog closes it */
    fresh(1, 1); I.buttons = PADB_A; run(400); I.lt = 1; run(20); CHECK(O.wheel == 0 && O.box > 0);
    fresh(0, 0); I.lt = 1; I.buttons = PADB_R1; run(20); CHECK(O.wheel == 0 && total() == 0);
    fresh(1, 1); I.lt = 1; run(20); I.ly = 1; run(20); E.mission = 0; run(20); CHECK(O.wheel == 0); I.lt = 0; run(20); CHECK(total() == 0);
    fresh(1, 1); I.lt = 1; run(20); press(PADB_MENU, 30); CHECK(seen[PADA_ESCAPE] == 1 && O.wheel == 0 && total() == 1);
}
static void build_wheel(void)
{
    /* A builds as often as it is pressed, and letting go then only closes */
    fresh(1, 1); I.buttons = PADB_R1; run(20); CHECK(O.wheel == PADW_BUILD);
    I.lx = 1; run(20); press(PADB_A, 30); press(PADB_A, 30); CHECK(seen[PADA_BUILD_PICK] == 2 && arg_of[PADA_BUILD_PICK] == 2 && O.wheel);
    press(PADB_X, 30); CHECK(seen[PADA_BUILD_UNDO] == 1 && !seen[PADA_ATTACK_MOVE]);
    I.buttons = 0; run(10); CHECK(O.wheel == 0 && total() == 3);
    /* one hand: point and let go */
    fresh(1, 1); I.buttons = PADB_R1; run(20); I.lx = -1; run(20); I.buttons = 0; run(10);
    CHECK(seen[PADA_BUILD_PICK] == 1 && arg_of[PADA_BUILD_PICK] == 6);
    /* only looking builds nothing */
    fresh(1, 1); I.buttons = PADB_R1; run(500); press(PADB_A, 30); I.buttons = 0; run(10); CHECK(total() == 0);
    /* a page turned under a stick still over is not chosen from, and no group is recalled */
    fresh(1, 1); I.buttons = PADB_R1; run(20); I.lx = 1; run(20); press(PADB_RIGHT, 30); press(PADB_LEFT, 30); press(PADB_L1, 30);
    CHECK(seen[PADA_BUILD_PAGE] == 3 && arg_of[PADA_BUILD_PAGE] == 1 && O.slice == -1);
    I.buttons = 0; run(10); CHECK(total() == 3);
    /* a direction held into it is no group, nor one held out of it */
    fresh(1, 1); I.buttons = PADB_UP; run(20); I.buttons |= PADB_R1; run(900); I.buttons = PADB_UP; run(900); I.buttons = 0; run(20);
    CHECK(total() == 0);
}
int main(void)
{
    stick(); tap_and_double(); trigger(); box(); frame(); off_the_field(); groups(); buttons(); menus(); change_of_hands(); order_wheel(); build_wheel();
    printf("PADCORE|%s|checks=%d|fails=%d\n", fails ? "FAIL" : "PASS", checks, fails);
    return fails != 0;
}
