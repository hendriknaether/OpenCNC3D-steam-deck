/* ====================================================================================
 *  hdr_present.h -- the finished frame on an HDR screen, on Linux.
 *
 *  OpenGL has no way to hand a compositor more than white. Vulkan has. So with HDR on, the
 *  frame is still drawn by OpenGL into the window's own back buffer, and in place of the
 *  swap it is combined with a second picture, encoded as HDR10 and shown through a Vulkan
 *  swapchain on the same window. Both APIs use the same memory; nothing is read back.
 *
 *  The second picture is the GAIN: how many times brighter than the ordinary frame each
 *  pixel of the battlefield should be. Below the film curve's shoulder that is exactly 1,
 *  so an HDR frame is the ordinary frame with the squeezed highlights let out again. Where
 *  the sidebar, a dialog or the pointer was drawn over the battlefield, the pixel no longer
 *  matches the snapshot taken before them and the gain is ignored: menus never glow.
 *
 *  THE COLOUR LOOKS. An HDR10 picture is described in BT.2020, which holds far more than the
 *  sRGB the art was made in. Accurate puts sRGB's own colours in it. The other two read the
 *  same numbers as amounts of the Steam Deck OLED's own red, green and blue, which span half
 *  as much again: vivid for every pixel, wide only as far as a pixel is saturated, so team
 *  colours, tiberium and fire gain and ground, skin and greys do not move. White and grey are
 *  the same in all three.
 *
 *  Used when a Steam Deck's compositor offers HDR10, which it does when HDR is switched on in
 *  the Deck's display settings, and the player's hdr_look is not 0. OPENCNC3D_HDR=0 keeps it
 *  off whatever the settings say, =1 looks for it on another Linux machine.
 *
 *  If anything is missing or fails the game goes back to the ordinary swap.
 * ==================================================================================== */
#ifndef OPENCNC3D_HDR_PRESENT_H
#define OPENCNC3D_HDR_PRESENT_H
typedef struct { int look; float white, peak; } HDR_Dials;   /* FxState's hdr_* */
#if defined(__linux__)
#ifdef __cplusplus
extern "C" {
#endif
/* allowed: this machine may have such a screen. dials is asked before every swap, so a
   change shows on the next frame; HDR itself starts at the first swap that wants it. */
void  hdr_setup(int allowed, void (*dials)(HDR_Dials* d));
/* Whether there is anything for the player to choose: HDR is on, or has not failed. */
int   hdr_offered(void);
/* The brightest highlight as a multiple of white, or 0 with HDR off. */
float hdr_headroom(void);
/* This frame's battlefield: the picture before the interface, and its gain. */
void  hdr_battlefield(unsigned snapshotTex, unsigned gainTex, int w, int h);
/* In place of SDL_GL_SwapWindow. tools/linux/build-linux.sh gives every file of the game
   this name for it, so the menus and the movies need no change of their own. */
void  hdr_swap(SDL_Window* win);
#ifdef __cplusplus
}
#endif
#else
#define hdr_setup(a, d) ((void)(a))
#define hdr_offered() (0)
#define hdr_headroom() (0.0f)
#define hdr_battlefield(s, g, w, h) ((void)0)
#endif
#endif
