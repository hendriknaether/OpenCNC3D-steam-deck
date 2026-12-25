/* ====================================================================================
 *  pad_core.h -- the RULES of playing with a controller: what a tap, a hold and a double
 *  tap mean, how a stick moves the pointer, and which command each button gives.
 *
 *  NO SDL AND NO GAME IN HERE, on purpose. Time, the sticks and the buttons come in as
 *  plain numbers and a short list of actions comes out, so every rule can be tested without
 *  a window, a controller or game data (tests/pad/test_pad_core.c). pad_input.c feeds it
 *  from SDL; cnc_eyes.cpp carries the actions out.
 *
 *  Buttons are named by POSITION as on an Xbox pad, which is what the Steam Deck presents.
 * ==================================================================================== */
#ifndef OPENCNC3D_PAD_CORE_H
#define OPENCNC3D_PAD_CORE_H

#include <math.h>
#include <string.h>

/* ---- what comes in ---------------------------------------------------------------- */
enum {
    PADB_A = 1 << 0, PADB_B = 1 << 1, PADB_X = 1 << 2, PADB_Y = 1 << 3,
    PADB_VIEW = 1 << 4, PADB_MENU = 1 << 5, PADB_L3 = 1 << 6, PADB_R3 = 1 << 7,
    PADB_L1 = 1 << 8, PADB_R1 = 1 << 9,
    PADB_UP = 1 << 10, PADB_RIGHT = 1 << 11, PADB_DOWN = 1 << 12, PADB_LEFT = 1 << 13,
    PADB_GROW = 1 << 14, PADB_SHRINK = 1 << 15,     /* the frame's, on spare buttons      */
    /* made here from the triggers and A, never sent in */
    PADB_PRIMARY = 1 << 16, PADB_ORDER = 1 << 17
};

typedef struct PadIn {
    float lx, ly, rx, ry;   /* -1..1, y down                                              */
    float lt, rt;           /* 0..1                                                       */
    unsigned buttons;       /* PADB_*                                                     */
} PadIn;

typedef struct PadEnv {
    double now;             /* milliseconds, only ever forward                            */
    float  dt;              /* seconds since the last step                                */
    int    mission;         /* 1: a mission has the input. 0: a menu or a dialog has it   */
    int    field;           /* the pointer is over open battlefield with no mode armed,
                               so holding the button may grow a selection box             */
    int    armed;           /* and one is, but one that A places: a click, never a box    */
    float  slow;            /* pointer speed factor, below 1 near something to aim at     */
    float  height;          /* the window's height, in the pointer's own units            */
} PadEnv;

/* ---- what goes out ---------------------------------------------------------------- */
enum {
    PADA_LDOWN = 1, PADA_LUP,       /* arg: click count, 1 or 2                           */
    PADA_TAP,                       /* a whole click on the battlefield. arg: click count */
    PADA_RCLICK,                    /* a whole right click                                */
    PADA_ESCAPE, PADA_ENTER,
    PADA_ARROW,                     /* arg: 0 up, 1 right, 2 down, 3 left                 */
    PADA_WHEEL,                     /* arg: +1 up, -1 down                                */
    PADA_SELECT_VIEW, PADA_ATTACK_MOVE, PADA_CENTRE, PADA_ZOOM,
    PADA_GROUP_RECALL, PADA_GROUP_JUMP, PADA_GROUP_SAVE,     /* arg: slot 0..3            */
    PADA_BOX_DONE, PADA_BOX_CANCEL, /* f: the box's half height, in pointer units         */
    PADA_ORDER_PICK, PADA_BUILD_PICK, PADA_BUILD_UNDO,       /* arg: slice, 0..7           */
    PADA_BUILD_PAGE                 /* arg: +1 next, -1 previous                          */
};
/* The wheels. Slice 0 is straight up and they go round clockwise. */
enum { PADW_NONE = 0, PADW_ORDER, PADW_BUILD };
#define PAD_SLICES 8
typedef struct PadAct { int what; int arg; float f; } PadAct;

#define PAD_MAX_ACTS 32
typedef struct PadOut {
    float dx, dy;                   /* pointer travel this step                           */
    float camx, camy;               /* camera push, -1..1                                 */
    float box;                      /* the growing box's half height, 0 when there is none */
    float frame;                    /* the frame's, 0 when it is small                    */
    int   wheel, slice;             /* the open wheel (PADW_*), what it points at or -1   */
    int   count;
    PadAct act[PAD_MAX_ACTS];
} PadOut;

/* ---- the dials -------------------------------------------------------------------- */
typedef struct PadTune {
    float dead;             /* the round dead zone, as a share of full tilt               */
    float outer;            /* tilt at which the stick counts as fully over               */
    float curve;            /* above 1: gentle near the centre, quick at the rim          */
    float speed;            /* pointer speed at full tilt, in window heights a second     */
    float menu_speed;       /* the same in a menu, where everything is near               */
    float trig_on, trig_off;/* a trigger is a button with two thresholds, so it cannot
                               chatter around one                                         */
    double hold_ms;         /* primary held this long shows the growing box, and let go   */
    double tap_ms;          /* before this it was still a tap: the box can start early
                               without a slow press losing its order                      */
    double save_ms;         /* a direction held this long saves the group                 */
    double double_ms;       /* the longest gap inside a double tap                        */
    float double_dist;      /* and the furthest travel, in window heights                 */
    float box_min, box_max; /* the box's half height, in window heights                   */
    float box_from;         /* a held button's box starts here, by the small frame's size */
    float box_secs;         /* time to grow from there to the largest                     */
    float box_curve;        /* above 1 it starts slowly and gets faster as it gets larger */
    float frame_rate;       /* L1 and the stick, or a held button: e-folds a second       */
    float frame_step;       /* and what one press of the button does at once              */
    float frame_first;      /* the size View brings before there was another              */
    double rep_first, rep_next;     /* the menu arrows' repeat                            */
    float wheel_on, wheel_off;      /* tilt at which a slice is pointed at, and let go    */
    float wheel_stay;               /* radians past its edge a slice keeps the stick      */
    double wheel_ms;                /* a slice outlives the stick's spring back this long */
} PadTune;

static PadTune pad_tune_default(void)
{
    PadTune t;
    t.dead = 0.18f;  t.outer = 0.96f; t.curve = 1.8f;  t.speed = 2.4f; t.menu_speed = 1.35f;
    t.trig_on = 0.50f; t.trig_off = 0.35f;
    t.hold_ms = 130.0; t.tap_ms = 230.0; t.save_ms = 600.0; t.double_ms = 350.0; t.double_dist = 0.05f;
    t.box_min = 0.05f; t.box_max = 0.42f; t.box_from = 0.03f; t.box_secs = 1.3f; t.box_curve = 1.3f;
    t.frame_rate = 1.9f; t.frame_step = 1.3f; t.frame_first = 0.16f;
    t.rep_first = 400.0; t.rep_next = 120.0;
    t.wheel_on = 0.55f; t.wheel_off = 0.35f; t.wheel_stay = 0.10f; t.wheel_ms = 220.0;
    return t;
}

typedef struct PadCore {
    PadTune  tune;
    unsigned prev;          /* the buttons of the last step, after muting                 */
    unsigned mute;          /* held across a change of hands: dead until let go           */
    int      mission;       /* whose input the last step was                              */
    int      trig;          /* the right trigger's latched state                          */
    int      ldown;         /* a left press has been sent and not yet its release         */
    int      pend;          /* primary is down on the field and not yet a tap or a box    */
    int      boxing;
    double   pend_at, box_at;
    double   tap_at;        /* the last click, for the double tap                         */
    float    tap_x, tap_y;  /* how far the pointer has moved since                        */
    int      tap_n;
    double   dir_at[4];     /* when each direction went down                              */
    int      dir_spent[4];  /* its hold already saved                                     */
    int      grp_last;      /* the group tapped last, for the double tap                  */
    double   grp_at;
    double   rep_at[4];
    float    scroll;        /* the menus' list scrolling, in wheel notches                */
    int      ltrig;         /* the left trigger's latched state                           */
    int      wheel, slice;  /* PadOut's                                                   */
    double   slice_at;      /* when the stick last pointed at it                          */
    int      used;          /* something was built already: letting go only closes        */
    float    frame, last;   /* the frame's half height in window heights, 0 small; and the
                               size View goes back to                                     */
    int      quiet;         /* 1 left stick, 2 right: dead until back in the middle       */
} PadCore;

static void pad_core_init(PadCore* c)
{
    memset(c, 0, sizeof *c);
    c->tune = pad_tune_default();
    c->tap_at = c->grp_at = -1e9;
    c->grp_last = -1;
    c->slice = -1;
}

static void pad_emit(PadOut* o, int what, int arg, float f)
{
    if (o->count >= PAD_MAX_ACTS) return;
    o->act[o->count].what = what;
    o->act[o->count].arg = arg;
    o->act[o->count].f = f;
    o->count++;
}

/* A ROUND dead zone, rescaled so the pointer starts from rest at its rim instead of
   jumping, then the response curve. Per-axis zones would make diagonals notchy. */
static void pad_stick(const PadTune* t, float x, float y, float curve, float* ox, float* oy)
{
    const float m = sqrtf(x * x + y * y);
    float k;
    *ox = *oy = 0.0f;
    if (!(m > t->dead)) return;                 /* also refuses a NaN */
    k = (m - t->dead) / (t->outer - t->dead);
    if (k > 1.0f) k = 1.0f;
    k = powf(k, curve);
    *ox = x / m * k;
    *oy = y / m * k;
}

static float pad_box_size(const PadCore* c, const PadEnv* e)
{
    float k = (float)((e->now - c->box_at) / 1000.0) / c->tune.box_secs;
    if (k < 0.0f) k = 0.0f;
    if (k > 1.0f) k = 1.0f;
    return (c->tune.box_from + (c->tune.box_max - c->tune.box_from) * powf(k, c->tune.box_curve)) * e->height;
}

/* THE FRAME'S SIZE keeps until something is selected (pad_frame_small) or View is pressed.
   Below its least size it is small, which is a pointer and not a box. */
static void pad_frame_scale(PadCore* c, float by)
{
    const float was = c->frame;
    if (was <= 0.0f && by <= 1.0f) return;
    c->frame = was > 0.0f ? was * by : c->tune.box_min * by;
    if (c->frame > c->tune.box_max) c->frame = c->tune.box_max;
    if (c->frame < c->tune.box_min) c->frame = 0.0f;
}
static void pad_frame_small(PadCore* c)
{
    if (c->frame > 0.0f) c->last = c->frame;
    c->frame = 0.0f;
}

/* A wheel closes. What is held, buttons and sticks, was meant for the wheel and is dead
   until let go, or closing it would throw the pointer across the map. */
static void pad_wheel_shut(PadCore* c)
{
    if (!c->wheel) return;
    c->wheel = PADW_NONE;
    c->slice = -1;
    c->quiet = 3;
    c->mute |= c->prev;
    c->prev = 0;
}

/* EVERYTHING HELD IS LET GO: the pad was unplugged, the window lost the keyboard, or the
   input changed hands. A left press the game has seen always gets its release; a box is
   dropped, not selected; and no group is saved or recalled by it. */
static void pad_core_release(PadCore* c, PadOut* o)
{
    int i;
    if (c->ldown) pad_emit(o, PADA_LUP, 1, 0.0f);
    if (c->boxing) pad_emit(o, PADA_BOX_CANCEL, 0, 0.0f);
    c->ldown = c->pend = c->boxing = 0;
    c->tap_at = c->grp_at = -1e9;
    c->grp_last = -1;
    for (i = 0; i < 4; i++) c->dir_spent[i] = 1;
    c->scroll = 0.0f;
    pad_wheel_shut(c);
}

/* The click count this press has: 2 when it follows the last one closely in time and
   place. A third counts as a first again, so quick taps read 1, 2, 1, 2. */
static int pad_click_count(PadCore* c, const PadEnv* e)
{
    const float lim = c->tune.double_dist * e->height;
    const int two = c->tap_n == 1 && e->now - c->tap_at <= c->tune.double_ms
                 && c->tap_x * c->tap_x + c->tap_y * c->tap_y <= lim * lim;
    c->tap_n = two ? 2 : 1;
    c->tap_at = e->now;
    c->tap_x = c->tap_y = 0.0f;
    return c->tap_n;
}

/* A stick back in the middle may speak again. */
static void pad_quiet(PadCore* c, const PadIn* in)
{
    const float d = c->tune.dead * c->tune.dead;
    if (!(in->lx * in->lx + in->ly * in->ly > d)) c->quiet &= ~1;
    if (!(in->rx * in->rx + in->ry * in->ry > d)) c->quiet &= ~2;
}

/* THE WHEELS: hold L2 for orders, R1 for building. Either stick points, so the thumb that
   is free does it. Letting go carries out what is pointed at; so does A or R2, which keeps
   the build wheel open for the next one. The stick back in the middle points at nothing,
   B closes, and the pointer and the camera stand still meanwhile. */
static void pad_wheel_step(PadCore* c, const PadIn* in, const PadEnv* e,
                           unsigned down, unsigned up, PadOut* o)
{
    const int build = c->wheel == PADW_BUILD;
    const unsigned holder = build ? PADB_R1 : PADB_ORDER;
    const float turn = 6.2831853f, arc = turn / PAD_SLICES;
    const float l = c->quiet & 1 ? 0.0f : sqrtf(in->lx * in->lx + in->ly * in->ly);
    const float r = c->quiet & 2 ? 0.0f : sqrtf(in->rx * in->rx + in->ry * in->ry);
    const float m = l >= r ? l : r;
    if (m > c->tune.wheel_on || (c->slice >= 0 && m > c->tune.wheel_off)) {
        const float x = l >= r ? in->lx : in->rx, y = l >= r ? in->ly : in->ry;
        float a = atan2f(x, -y), off;           /* 0 is up, clockwise */
        if (a < 0.0f) a += turn;
        off = fabsf(a - (float)c->slice * arc);
        if (off > turn * 0.5f) off = turn - off;
        if (c->slice < 0 || off > arc * 0.5f + c->tune.wheel_stay)
            c->slice = (int)(a / arc + 0.5f) % PAD_SLICES;
        c->slice_at = e->now;
    } else if (c->slice >= 0 && e->now - c->slice_at > c->tune.wheel_ms) c->slice = -1;

    if (down & (PADB_B | PADB_MENU)) {
        pad_wheel_shut(c);
        if (down & PADB_MENU) pad_emit(o, PADA_ESCAPE, 0, 0.0f);
        return;
    }
    if (build) {
        const int page = (down & (PADB_RIGHT | PADB_L1)) ? 1 : (down & PADB_LEFT) ? -1 : 0;
        if (page) {                 /* the next page is not chosen from by a stick still over */
            pad_emit(o, PADA_BUILD_PAGE, page, 0.0f);
            c->slice = -1;
            c->quiet = 3;
        }
        if ((down & PADB_X) && c->slice >= 0) {
            pad_emit(o, PADA_BUILD_UNDO, c->slice, 0.0f);
            c->used = 1;
        }
    }
    if (c->slice >= 0 && ((down & PADB_PRIMARY) || ((up & holder) && !c->used))) {
        pad_emit(o, build ? PADA_BUILD_PICK : PADA_ORDER_PICK, c->slice, 0.0f);
        c->used = 1;
        if (!build) { pad_wheel_shut(c); return; }
    }
    if (up & holder) pad_wheel_shut(c);
}

static void pad_core_step(PadCore* c, const PadIn* in, const PadEnv* e, PadOut* o)
{
    static const unsigned DIR[4] = { PADB_UP, PADB_RIGHT, PADB_DOWN, PADB_LEFT };
    unsigned b = in->buttons & 0xFFFFu, down, up;
    float sx, sy, slow;
    int i;

    memset(o, 0, sizeof *o);
    o->slice = -1;

    if (c->ltrig ? in->lt < c->tune.trig_off : in->lt > c->tune.trig_on) c->ltrig = !c->ltrig;
    if (c->ltrig) b |= PADB_ORDER;
    if (c->trig ? in->rt < c->tune.trig_off : in->rt > c->tune.trig_on) c->trig = !c->trig;
    if ((b & PADB_A) || c->trig) b |= PADB_PRIMARY;

    /* THE INPUT CHANGED HANDS (a mission opened a dialog, a menu started a mission). What
       is held belongs to the side that saw it pressed: it is dead on this side until let
       go, so the press that opened a menu cannot also choose the first thing in it. */
    if (e->mission != c->mission) {
        pad_core_release(c, o);
        c->mission = e->mission;
        c->mute |= b;
        c->prev = 0;
    }
    c->mute &= b;
    b &= ~c->mute;
    down = b & ~c->prev;
    up = c->prev & ~b;
    c->prev = b;

    pad_quiet(c, in);
    if (e->mission) o->frame = c->frame * e->height;    /* under a wheel it stays as it is */

    /* ---- the wheels, which have every other control while one is open ---- */
    if (c->wheel) {
        pad_wheel_step(c, in, e, down, up, o);
        pad_quiet(c, in);
        o->wheel = c->wheel;
        o->slice = c->slice;
        return;
    }
    if (e->mission && (down & (PADB_ORDER | PADB_R1)) && !(b & PADB_PRIMARY)) {
        c->wheel = down & PADB_ORDER ? PADW_ORDER : PADW_BUILD;
        c->slice = -1;
        c->used = 0;
        c->quiet = 3;               /* a stick that was moving the pointer is not pointing */
        c->tap_at = c->grp_at = -1e9;
        c->grp_last = -1;
        for (i = 0; i < 4; i++) c->dir_spent[i] = 1;
        o->wheel = c->wheel;
        pad_quiet(c, in);
        return;
    }

    /* ---- the pointer ---- */
    pad_stick(&c->tune, c->quiet & 1 ? 0.0f : in->lx, c->quiet & 1 ? 0.0f : in->ly, c->tune.curve, &sx, &sy);
    /* THE STICK CROSSES THE MAP, a trackpad does the fine work. So the help near something
       to aim at fades with the tilt: a stick pushed right over is on its way somewhere
       else, and is not held back by every unit it passes. */
    slow = e->slow > 0.0f && e->slow < 1.0f ? e->slow : 1.0f;
    slow += (1.0f - slow) * sqrtf(sx * sx + sy * sy);
    slow *= (e->mission ? c->tune.speed : c->tune.menu_speed) * e->height * e->dt;
    o->dx = sx * slow;
    o->dy = sy * slow;
    c->tap_x += o->dx;
    c->tap_y += o->dy;
    pad_stick(&c->tune, c->quiet & 2 ? 0.0f : in->rx, c->quiet & 2 ? 0.0f : in->ry, 1.4f, &sx, &sy);

    /* ---- B backs out of ONE thing. A box being grown is that thing. ---- */
    if (down & PADB_B) {
        if (c->boxing || c->pend) {
            if (c->boxing) pad_emit(o, PADA_BOX_CANCEL, 0, 0.0f);
            c->boxing = c->pend = 0;
            c->mute |= b & (PADB_PRIMARY | PADB_A);
            c->prev &= ~(unsigned)(PADB_PRIMARY | PADB_A);
        } else if (e->mission && e->field && !e->armed && c->frame > 0.0f) pad_frame_small(c);
        else if (e->mission) pad_emit(o, PADA_RCLICK, 0, 0.0f);
        else pad_emit(o, PADA_ESCAPE, 0, 0.0f);
    }

    /* ---- the primary button: A or the right trigger ---- */
    if (down & PADB_PRIMARY & ~c->mute) {
        if (e->mission && e->field) { c->pend = 1; c->pend_at = e->now; }
        else { pad_emit(o, PADA_LDOWN, pad_click_count(c, e), 0.0f); c->ldown = 1; }
    }
    if (c->pend && !e->armed && !(up & PADB_PRIMARY) && e->now - c->pend_at >= c->tune.hold_ms) {
        c->pend = 0;
        c->boxing = 1;
        c->box_at = e->now;
        if (c->frame > c->tune.box_from)        /* a large frame grows on from where it is */
            c->box_at -= 1000.0 * c->tune.box_secs
                       * powf((c->frame - c->tune.box_from) / (c->tune.box_max - c->tune.box_from),
                              1.0f / c->tune.box_curve);
    }
    if (up & PADB_PRIMARY) {
        if (c->pend && c->frame > 0.0f && !e->armed) {  /* a large frame selects and never orders */
            pad_emit(o, PADA_BOX_DONE, 0, c->frame * e->height);
            c->tap_at = -1e9;
        } else if (c->pend) pad_emit(o, PADA_TAP, pad_click_count(c, e), 0.0f);
        else if (c->boxing && c->frame <= 0.0f && e->now - c->pend_at < c->tune.tap_ms)
            pad_emit(o, PADA_TAP, pad_click_count(c, e), 0.0f);
        else if (c->boxing) pad_emit(o, PADA_BOX_DONE, 0, pad_box_size(c, e));
        else if (c->ldown) pad_emit(o, PADA_LUP, c->tap_n, 0.0f);
        c->pend = c->boxing = c->ldown = 0;
    }
    if (c->boxing) o->box = pad_box_size(c, e);

    if (down & PADB_MENU) pad_emit(o, e->mission ? PADA_ESCAPE : PADA_ENTER, 0, 0.0f);

    if (e->mission) {
        /* THE FRAME. L1 is "more", so with it held the right stick is the frame's and the
           camera stands still; up is larger, as it is on a zoom. */
        const float dir = b & PADB_L1 ? -sy : 0.0f;
        const float held = (b & PADB_GROW ? 1.0f : 0.0f) - (b & PADB_SHRINK ? 1.0f : 0.0f);
        if (!c->boxing) {
            if (down & PADB_GROW)   pad_frame_scale(c, c->tune.frame_step);
            if (down & PADB_SHRINK) pad_frame_scale(c, 1.0f / c->tune.frame_step);
            if (dir + held != 0.0f) pad_frame_scale(c, expf((dir + held) * c->tune.frame_rate * e->dt));
            if (down & PADB_VIEW) {
                if (c->frame > 0.0f) pad_frame_small(c);
                else c->frame = c->last > 0.0f ? c->last : c->tune.frame_first;
            }
        }
        o->frame = c->frame * e->height;
        if (!(b & PADB_L1)) { o->camx = sx; o->camy = sy; }
        if (down & PADB_X)  pad_emit(o, PADA_ATTACK_MOVE, 0, 0.0f);
        if (down & PADB_Y)  pad_emit(o, PADA_SELECT_VIEW, 0, 0.0f);
        if (down & PADB_L3) pad_emit(o, PADA_CENTRE, 0, 0.0f);
        if (down & PADB_R3) pad_emit(o, PADA_ZOOM, 0, 0.0f);
        /* THE GROUPS. A recall waits for the release: recalling on the press would replace
           the very selection a hold is about to save. */
        for (i = 0; i < 4; i++) {
            if (down & DIR[i]) { c->dir_at[i] = e->now; c->dir_spent[i] = 0; }
            if ((b & DIR[i]) && !c->dir_spent[i]) {
                if (e->now - c->dir_at[i] >= c->tune.save_ms) {
                    pad_emit(o, PADA_GROUP_SAVE, i, 0.0f);
                    c->dir_spent[i] = 1;
                    c->grp_last = -1;
                }
            }
            if ((up & DIR[i]) && !c->dir_spent[i]) {
                const int two = c->grp_last == i && e->now - c->grp_at <= c->tune.double_ms;
                pad_emit(o, two ? PADA_GROUP_JUMP : PADA_GROUP_RECALL, i, 0.0f);
                c->grp_last = two ? -1 : i;
                c->grp_at = e->now;
                c->dir_spent[i] = 1;
            }
        }
    } else {
        for (i = 0; i < 4; i++) {
            if (down & DIR[i]) {
                pad_emit(o, PADA_ARROW, i, 0.0f);
                c->rep_at[i] = e->now + c->tune.rep_first;
            } else if ((b & DIR[i]) && e->now >= c->rep_at[i]) {
                pad_emit(o, PADA_ARROW, i, 0.0f);
                c->rep_at[i] = e->now + c->tune.rep_next;
            }
        }
        c->scroll = sy == 0.0f ? 0.0f : c->scroll - sy * 12.0f * e->dt;
        if (c->scroll >= 1.0f)  { pad_emit(o, PADA_WHEEL, 1, 0.0f);  c->scroll -= 1.0f; }
        if (c->scroll <= -1.0f) { pad_emit(o, PADA_WHEEL, -1, 0.0f); c->scroll += 1.0f; }
    }
}
#endif
