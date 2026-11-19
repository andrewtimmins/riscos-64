/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>
  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.
  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:
  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/
/* RiscOS-64 (Sources.Ports recipes/sdl2): a window framebuffer on wl_shm,
 * for a Wayland server with no GL or EGL.  Upstream SDL2 has none on
 * Wayland: a window surface (and the software renderer) there needs a
 * GL renderer to draw through.  The program draws into memory of ours;
 * an update copies the rectangles into a wl_shm buffer the server is not
 * reading (two, flipped by wl_buffer.release) and commits it. */
#include "../../SDL_internal.h"

#ifdef SDL_VIDEO_DRIVER_WAYLAND

#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#include "../SDL_sysvideo.h"
#include "SDL_waylandvideo.h"
#include "SDL_waylandwindow.h"
#include "SDL_waylandframebuffer.h"

#define WLFB_KEY "SDL.wayland.framebuffer"

typedef struct
{
    struct wl_buffer *buffer;
    void *data;
    int busy;
} WLFB_Buffer;

typedef struct
{
    int w, h, pitch, size;
    void *pixels;               /* what the program draws in */
    WLFB_Buffer buf[2];
    int fd;
    void *map;
    struct wl_shm_pool *pool;
} WLFB;

static void wlfb_release(void *data, struct wl_buffer *wl_buffer)
{
    ((WLFB_Buffer *)data)->busy = 0;
}

static const struct wl_buffer_listener wlfb_listener = { wlfb_release };

static void wlfb_free(WLFB *fb)
{
    int i;
    for (i = 0; i < 2; i++) {
        if (fb->buf[i].buffer) {
            wl_buffer_destroy(fb->buf[i].buffer);
        }
    }
    if (fb->pool) {
        wl_shm_pool_destroy(fb->pool);
    }
    if (fb->map && fb->map != MAP_FAILED) {
        munmap(fb->map, (size_t)fb->size * 2);
    }
    if (fb->fd >= 0) {
        close(fb->fd);
    }
    SDL_free(fb->pixels);
    SDL_free(fb);
}

void Wayland_DestroyWindowFramebuffer(_THIS, SDL_Window *window)
{
    WLFB *fb = SDL_SetWindowData(window, WLFB_KEY, NULL);
    if (fb) {
        wlfb_free(fb);
    }
}

int Wayland_CreateWindowFramebuffer(_THIS, SDL_Window *window, Uint32 *format, void **pixels, int *pitch)
{
    SDL_VideoData *data = _this->driverdata;
    WLFB *fb;
    int i, w, h;

    Wayland_DestroyWindowFramebuffer(_this, window);
    SDL_GetWindowSizeInPixels(window, &w, &h);
    if (w <= 0 || h <= 0) {
        return SDL_SetError("Wayland framebuffer: window has no size");
    }
    fb = SDL_calloc(1, sizeof(*fb));
    if (!fb) {
        return SDL_OutOfMemory();
    }
    fb->fd = -1;
    fb->w = w;
    fb->h = h;
    fb->pitch = w * 4;
    fb->size = fb->pitch * h;
    fb->pixels = SDL_calloc(1, fb->size);
    fb->fd = memfd_create("SDL-framebuffer", MFD_CLOEXEC);
    if (!fb->pixels || fb->fd < 0 || ftruncate(fb->fd, (off_t)fb->size * 2) < 0) {
        wlfb_free(fb);
        return SDL_SetError("Wayland framebuffer: no memory for %dx%d", w, h);
    }
    fb->map = mmap(NULL, (size_t)fb->size * 2, PROT_READ | PROT_WRITE, MAP_SHARED, fb->fd, 0);
    if (fb->map == MAP_FAILED) {
        wlfb_free(fb);
        return SDL_SetError("Wayland framebuffer: mmap failed (%d)", errno);
    }
    fb->pool = wl_shm_create_pool(data->shm, fb->fd, fb->size * 2);
    for (i = 0; i < 2; i++) {
        fb->buf[i].data = (Uint8 *)fb->map + (size_t)fb->size * i;
        fb->buf[i].buffer = wl_shm_pool_create_buffer(fb->pool, fb->size * i, w, h, fb->pitch,
                                                      WL_SHM_FORMAT_XRGB8888);
        wl_buffer_add_listener(fb->buf[i].buffer, &wlfb_listener, &fb->buf[i]);
    }
    SDL_SetWindowData(window, WLFB_KEY, fb);
    *format = SDL_PIXELFORMAT_RGB888;   /* XRGB8888, as wl_shm's */
    *pixels = fb->pixels;
    *pitch = fb->pitch;
    return 0;
}

int Wayland_UpdateWindowFramebuffer(_THIS, SDL_Window *window, const SDL_Rect *rects, int numrects)
{
    SDL_VideoData *data = _this->driverdata;
    SDL_WindowData *wind = window->driverdata;
    WLFB *fb = SDL_GetWindowData(window, WLFB_KEY);
    WLFB_Buffer *b = NULL;
    int i, tries;

    if (!fb || !wind || !wind->surface) {
        return SDL_SetError("Wayland framebuffer: none for this window");
    }
    /* A buffer the server has let go of; wait for one (a frame at most). */
    for (tries = 0; tries < 200; tries++) {
        for (i = 0; i < 2 && !b; i++) {
            if (!fb->buf[i].busy) {
                b = &fb->buf[i];
            }
        }
        if (b) {
            break;
        }
        if (WAYLAND_wl_display_dispatch(data->display) < 0) {
            return SDL_SetError("Wayland framebuffer: the connection was lost");
        }
    }
    if (!b) {
        return SDL_SetError("Wayland framebuffer: no buffer released");
    }
    /* The whole frame: the other buffer may hold an older one. */
    SDL_memcpy(b->data, fb->pixels, fb->size);
    b->busy = 1;
    wl_surface_attach(wind->surface, b->buffer, 0, 0);
    if (numrects <= 0 || !rects) {
        wl_surface_damage_buffer(wind->surface, 0, 0, fb->w, fb->h);
    } else {
        for (i = 0; i < numrects; i++) {
            wl_surface_damage_buffer(wind->surface, rects[i].x, rects[i].y, rects[i].w, rects[i].h);
        }
    }
    wl_surface_commit(wind->surface);
    WAYLAND_wl_display_flush(data->display);
    return 0;
}

#endif /* SDL_VIDEO_DRIVER_WAYLAND */
