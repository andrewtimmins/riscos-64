/* RiscOS-64: a window framebuffer on wl_shm (SDL_waylandframebuffer.c). */
#include "../../SDL_internal.h"

#ifndef SDL_waylandframebuffer_h_
#define SDL_waylandframebuffer_h_

extern int Wayland_CreateWindowFramebuffer(_THIS, SDL_Window *window, Uint32 *format, void **pixels, int *pitch);
extern int Wayland_UpdateWindowFramebuffer(_THIS, SDL_Window *window, const SDL_Rect *rects, int numrects);
extern void Wayland_DestroyWindowFramebuffer(_THIS, SDL_Window *window);

#endif
