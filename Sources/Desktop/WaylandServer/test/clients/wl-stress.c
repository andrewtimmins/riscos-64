/* wl-stress: clients connecting and going, to prove the server outlives
 * them (Doc.Plans.Wayland 8, test 5).
 *
 *   wl-stress [rounds]     (default 20)
 *
 * Each round forks a client that opens a toplevel and draws frames on its
 * frame callbacks: an even round's ends by itself after ten frames
 * (wl_display_disconnect), an odd round's is killed with SIGKILL while it
 * is drawing (mid-frame, its buffers attached and callbacks owed).  After
 * each round this process connects and makes a round trip: if the server
 * has gone, that fails and the test says so.  Exit 0 if every round
 * passed.  Built for RiscOS-64 with the SDK (the server's Clients) and
 * for Linux by the host test (test/host). */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"

#define W 160
#define H 100

static struct wl_compositor *compositor;
static struct wl_shm        *shm;
static struct xdg_wm_base   *wm;
static bool                  configured;
static int                   frames;

static void registry_global(void *data, struct wl_registry *r, uint32_t name,
                            const char *interface, uint32_t version)
{
  (void)data;
  (void)version;
  if (strcmp(interface, "wl_compositor") == 0)
    compositor = wl_registry_bind(r, name, &wl_compositor_interface, 4);
  else if (strcmp(interface, "wl_shm") == 0)
    shm = wl_registry_bind(r, name, &wl_shm_interface, 1);
  else if (strcmp(interface, "xdg_wm_base") == 0)
    wm = wl_registry_bind(r, name, &xdg_wm_base_interface, 1);
}

static void registry_remove(void *data, struct wl_registry *r, uint32_t name)
{
  (void)data;
  (void)r;
  (void)name;
}

static const struct wl_registry_listener registry_listener = { registry_global, registry_remove };

static void wm_ping(void *data, struct xdg_wm_base *b, uint32_t serial)
{
  (void)data;
  xdg_wm_base_pong(b, serial);
}

static const struct xdg_wm_base_listener wm_listener = { wm_ping };

static void xs_configure(void *data, struct xdg_surface *xs, uint32_t serial)
{
  (void)data;
  xdg_surface_ack_configure(xs, serial);
  configured = true;
}

static const struct xdg_surface_listener xs_listener = { xs_configure };

static struct wl_buffer *make_buffer(uint32_t **pixels)
{
  int                 fd = memfd_create("wl-stress", MFD_CLOEXEC);
  struct wl_shm_pool *pool;
  struct wl_buffer   *b;

  if (fd < 0 || ftruncate(fd, W * H * 4) != 0)
    return NULL;
  *pixels = mmap(NULL, W * H * 4, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (*pixels == MAP_FAILED)
    return NULL;
  pool = wl_shm_create_pool(shm, fd, W * H * 4);
  b = wl_shm_pool_create_buffer(pool, 0, W, H, W * 4, WL_SHM_FORMAT_XRGB8888);
  wl_shm_pool_destroy(pool);
  close(fd);
  return b;
}

static struct wl_surface *surface;
static struct wl_buffer  *buffers[2];
static uint32_t          *pixels[2];

static void draw(void);

static void frame_done(void *data, struct wl_callback *cb, uint32_t time)
{
  (void)data;
  (void)time;
  wl_callback_destroy(cb);
  frames++;
  draw();
}

static const struct wl_callback_listener frame_listener = { frame_done };

static void draw(void)
{
  int       i = frames & 1;
  uint32_t  colour = 0xFF000000u | (uint32_t)(frames * 0x0A0503);

  for (int p = 0; p < W * H; p++)
    pixels[i][p] = colour;
  wl_surface_attach(surface, buffers[i], 0, 0);
  wl_surface_damage(surface, 0, 0, W, H);
  wl_callback_add_listener(wl_surface_frame(surface), &frame_listener, NULL);
  wl_surface_commit(surface);
}

/* The client of one round: -1 to draw until killed. */
static int client(int most)
{
  struct wl_display   *d = wl_display_connect(NULL);
  struct wl_registry  *r;
  struct xdg_surface  *xs;
  struct xdg_toplevel *top;

  if (d == NULL)
    return 2;
  r = wl_display_get_registry(d);
  wl_registry_add_listener(r, &registry_listener, NULL);
  if (wl_display_roundtrip(d) < 0 || compositor == NULL || shm == NULL || wm == NULL)
    return 3;
  xdg_wm_base_add_listener(wm, &wm_listener, NULL);
  surface = wl_compositor_create_surface(compositor);
  xs = xdg_wm_base_get_xdg_surface(wm, surface);
  xdg_surface_add_listener(xs, &xs_listener, NULL);
  top = xdg_surface_get_toplevel(xs);
  xdg_toplevel_set_title(top, "wl-stress");
  wl_surface_commit(surface);
  while (!configured)
    if (wl_display_dispatch(d) < 0)
      return 4;
  if ((buffers[0] = make_buffer(&pixels[0])) == NULL || (buffers[1] = make_buffer(&pixels[1])) == NULL)
    return 5;
  draw();
  while (most < 0 || frames < most)
    if (wl_display_dispatch(d) < 0)
      return 6;
  wl_display_disconnect(d);
  return 0;
}

/* Whether the server answers: a connection and a round trip, within two
 * seconds. */
static bool server_alive(void)
{
  struct wl_display *d = wl_display_connect(NULL);
  bool               ok;

  if (d == NULL)
    return false;
  wl_callback_destroy(wl_display_sync(d));
  wl_display_flush(d);
  {
    struct pollfd p = { wl_display_get_fd(d), POLLIN, 0 };

    ok = poll(&p, 1, 2000) == 1 && wl_display_dispatch(d) >= 0;
  }
  wl_display_disconnect(d);
  return ok;
}

int main(int argc, char *argv[])
{
  int rounds = argc > 1 ? atoi(argv[1]) : 20, passed = 0;

  if (!server_alive()) {
    fprintf(stderr, "wl-stress: can't connect to the Wayland server (WAYLAND_DISPLAY %s): "
            "is it running? (*WaylandServer Status)\n",
            getenv("WAYLAND_DISPLAY") ? getenv("WAYLAND_DISPLAY") : "unset");
    return 1;
  }
  for (int i = 1; i <= rounds; i++) {
    bool  killed = (i & 1) != 0;
    pid_t pid = fork();
    int   status = 0;

    if (pid < 0) {
      perror("wl-stress: fork");
      return 1;
    }
    if (pid == 0)
      _exit(client(killed ? -1 : 10));
    if (killed) {
      struct timespec ts = { 0, (20 + (i * 37) % 80) * 1000000L };

      nanosleep(&ts, NULL);
      kill(pid, SIGKILL);
    }
    (void)waitpid(pid, &status, 0);
    if (!killed && !(WIFEXITED(status) && WEXITSTATUS(status) == 0)) {
      printf("wl-stress: round %d: the client failed (status %d)\n", i, status);
    } else if (!server_alive()) {
      printf("wl-stress: round %d (%s): the server has gone\n", i, killed ? "killed" : "ended");
      return 1;
    } else {
      passed++;
      printf("wl-stress: round %d (%s): server alive\n", i, killed ? "killed mid-frame" : "ended");
    }
    fflush(stdout);
  }
  printf("wl-stress: %d of %d rounds passed\n", passed, rounds);
  return passed == rounds ? 0 : 1;
}
