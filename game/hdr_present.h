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
 *  On by itself when a Steam Deck's compositor offers HDR10, which it does when HDR is
 *  switched on in the Deck's display settings. OPENCNC3D_HDR=0 keeps it off, =1 asks for it
 *  on another Linux machine. OPENCNC3D_HDR_WHITE (203) and OPENCNC3D_HDR_PEAK (1000) are
 *  the brightness of ordinary white and of the brightest highlight, in nits.
 *
 *  If anything is missing or fails the game goes back to the ordinary swap.
 * ==================================================================================== */
#ifndef OPENCNC3D_HDR_PRESENT_H
#define OPENCNC3D_HDR_PRESENT_H
#if defined(__linux__)
#ifdef __cplusplus
extern "C" {
#endif
/* After the GL context is current. wanted: use HDR where the player has not said. */
int   hdr_start(SDL_Window* win, int wanted);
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
#define hdr_start(w, d) (0)
#define hdr_headroom() (0.0f)
#define hdr_battlefield(s, g, w, h) ((void)0)
#endif
#endif
