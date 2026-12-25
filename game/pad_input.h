/* ====================================================================================
 *  pad_input.h -- a controller for every screen of the game.
 *
 *  HOW IT REACHES THEM ALL. Each menu and the mission run their own SDL_PollEvent loop.
 *  This header, which cnc_game.h and dosmenu_shell.h include, points three SDL calls at
 *  versions that also know about the controller: in a menu the stick is a pointer and A is
 *  its button, with no menu having to learn that controllers exist. The iOS target swaps
 *  the same call for its own reasons (platform_compat.h) and keeps its own.
 *
 *  A MISSION SAYS SO. The loop brackets its poll with pad_mission_begin / _end, and only
 *  between them do the buttons mean orders, groups and selections. Those come back through
 *  pad_take() and are carried out by the game's own functions, not by pretending keys.
 *
 *  OPENCNC3D_NO_PAD=1 in the environment turns all of it off.
 * ==================================================================================== */
#ifndef OPENCNC3D_PAD_INPUT_H
#define OPENCNC3D_PAD_INPUT_H
#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The "which" on every mouse event made here, as AP_WHICH marks the scripted ones. */
#define PAD_WHICH 0x50414421u

typedef struct PadMission {
    int   field;            /* PadEnv.field                                               */
    int   armed;            /* PadEnv.armed                                               */
    float slow;             /* PadEnv.slow                                                */
    int   snap;             /* A and X land on snap_x, snap_y (window points) instead     */
    float snap_x, snap_y;
} PadMission;

typedef struct PadCommand {
    int   what;             /* PADA_SELECT_VIEW and on (pad_core.h)                       */
    int   arg;
    float x, y;             /* where the pointer was, in window points                    */
    float size;             /* a finished box's half height, in window points             */
    int   add;              /* L1 was held: add to the selection                          */
} PadCommand;

int    pad_poll_event(SDL_Event* e);
Uint32 pad_get_mouse_state(int* x, int* y);
SDL_Keymod pad_get_mod_state(void);

void pad_mission_begin(const PadMission* m);
void pad_mission_end(void);
int  pad_take(PadCommand* out);             /* 1 while there is one                       */
int  pad_active(void);                      /* the controller was used last               */
void pad_camera(float* x, float* y);        /* -1..1 each                                 */
float pad_frame(void);                      /* the frame's half height, in window points,
                                               a growing box's too; 0 when it is small    */
float pad_swell(void);                      /* and what a held A has added to a small one  */
void pad_frame_reset(void);                 /* something was selected: small again        */
int  pad_wheel(int* slice);                 /* the open wheel, PADW_* (pad_core.h), or 0  */
void pad_wheel_close(void);

#ifdef __cplusplus
}
#endif

#if !defined(OPENCNC3D_IOS_COMPAT_H) && !defined(OPENCNC3D_PAD_IMPLEMENTATION)
#define SDL_PollEvent      pad_poll_event
#define SDL_GetMouseState  pad_get_mouse_state
#define SDL_GetModState    pad_get_mod_state
#endif
#endif
