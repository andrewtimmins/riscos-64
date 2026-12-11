/* wl-clip: the clipboard from the Wayland side (Doc.Plans.Wayland 7.6).
 *
 *   wl-clip copy TEXT...   puts TEXT on the clipboard (wl_data_device
 *                          .set_selection) and serves it until something
 *                          else is copied; a RISC OS program's paste
 *                          (Ctrl-V in Edit, say) gets it through the server
 *   wl-clip paste          prints what is on the clipboard: a Wayland
 *                          client's selection, or what a RISC OS program
 *                          copied (Ctrl-C in Edit, say)
 *   wl-clip -o FILE ...    any of these, saying what it says into FILE
 *   wl-clip --test         checks itself: a child copies, this process
 *                          pastes and compares; with WL_CLIP_RISCOS set (the
 *                          host test's fake Wimp, which plays a RISC OS
 *                          program that pastes what it is offered and copies
 *                          "RISC OS got: " and that back), the round trip
 *                          through RISC OS's protocol too.  Exit 0 if right.
 *
 * Built for RiscOS-64 with the SDK (the server's Clients) and for Linux by
 * the host test (test/host). */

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
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <wayland-client.h>

#define TEXT_MIME "text/plain;charset=utf-8"

static struct wl_display             *display;
static struct wl_seat                *seat;
static struct wl_data_device_manager *manager;
static struct wl_data_device         *device;

/* --- the registry ---------------------------------------------------------- */

static void global(void *data, struct wl_registry *r, uint32_t name, const char *interface,
                   uint32_t version)
{
  (void)data;
  if (strcmp(interface, "wl_seat") == 0)
    seat = wl_registry_bind(r, name, &wl_seat_interface, 1);
  else if (strcmp(interface, "wl_data_device_manager") == 0)
    manager = wl_registry_bind(r, name, &wl_data_device_manager_interface,
                               version < 3 ? version : 3);
}

static void global_remove(void *data, struct wl_registry *r, uint32_t name)
{
  (void)data;
  (void)r;
  (void)name;
}

static const struct wl_registry_listener registry_listener = { global, global_remove };

static bool connect_display(void)
{
  struct wl_registry *registry;

  if ((display = wl_display_connect(NULL)) == NULL) {
    int e = errno;

    fprintf(stderr, "wl-clip: %s: can't connect to the Wayland server (WAYLAND_DISPLAY %s, "
            "XDG_RUNTIME_DIR %s): is it running? (*WaylandServer Status)\n", strerror(e),
            getenv("WAYLAND_DISPLAY") ? getenv("WAYLAND_DISPLAY") : "unset",
            getenv("XDG_RUNTIME_DIR") ? getenv("XDG_RUNTIME_DIR") : "unset");
    return false;
  }
  registry = wl_display_get_registry(display);
  wl_registry_add_listener(registry, &registry_listener, NULL);
  wl_display_roundtrip(display);
  if (seat == NULL || manager == NULL) {
    fprintf(stderr, "wl-clip: the server has no wl_seat or wl_data_device_manager\n");
    return false;
  }
  return true;
}

/* --- the offer: what paste receives ---------------------------------------- */

static struct wl_data_offer *selection;
static bool                  offer_has_text;

static void offer_offer(void *data, struct wl_data_offer *o, const char *mime)
{
  (void)data;
  (void)o;
  if (strcmp(mime, TEXT_MIME) == 0)
    offer_has_text = true;
}

static void offer_actions(void *data, struct wl_data_offer *o, uint32_t a)
{
  (void)data;
  (void)o;
  (void)a;
}

static const struct wl_data_offer_listener offer_listener = {
  offer_offer, offer_actions, offer_actions
};

static void dev_data_offer(void *data, struct wl_data_device *d, struct wl_data_offer *o)
{
  (void)data;
  (void)d;
  offer_has_text = false;
  wl_data_offer_add_listener(o, &offer_listener, NULL);
}

static void dev_enter(void *data, struct wl_data_device *d, uint32_t serial,
                      struct wl_surface *s, wl_fixed_t x, wl_fixed_t y, struct wl_data_offer *o)
{
  (void)data;
  (void)d;
  (void)serial;
  (void)s;
  (void)x;
  (void)y;
  (void)o;
}

static void dev_leave(void *data, struct wl_data_device *d)
{
  (void)data;
  (void)d;
}

static void dev_motion(void *data, struct wl_data_device *d, uint32_t t, wl_fixed_t x, wl_fixed_t y)
{
  (void)data;
  (void)d;
  (void)t;
  (void)x;
  (void)y;
}

static void dev_selection(void *data, struct wl_data_device *d, struct wl_data_offer *o)
{
  (void)data;
  (void)d;
  if (selection != NULL && selection != o)
    wl_data_offer_destroy(selection);
  selection = o;
}

static const struct wl_data_device_listener device_listener = {
  dev_data_offer, dev_enter, dev_leave, dev_motion, dev_leave, dev_selection
};

/* The selection's text, malloc'd, or NULL if there is none. */
static char *paste(size_t *size)
{
  int    p[2];
  char  *text = NULL;
  size_t used = 0, room = 0;

  /* A data device of its own each time: the server gives a client's
   * further devices the selection as it is now (a client with no window
   * never has the keyboard, which is when it would hear of a change; its
   * first device hears nothing until then, as wl_data_device says). */
  if (device == NULL) {
    device = wl_data_device_manager_get_data_device(manager, seat);
    wl_data_device_add_listener(device, &device_listener, NULL);
  }
  if (device != NULL) {
    /* Its events read first: one for a device already let go would carry
     * an offer the client library never hears of. */
    wl_display_roundtrip(display);
    wl_data_device_release(device);
  }
  if (selection != NULL)
    wl_data_offer_destroy(selection);
  selection = NULL;
  device = wl_data_device_manager_get_data_device(manager, seat);
  wl_data_device_add_listener(device, &device_listener, NULL);
  wl_display_roundtrip(display);
  wl_display_roundtrip(display);
  if (selection == NULL || !offer_has_text)
    return NULL;
  if (pipe(p) != 0)
    return NULL;
  wl_data_offer_receive(selection, TEXT_MIME, p[1]);
  close(p[1]);
  wl_display_flush(display);
  for (;;) {
    struct pollfd fds[2] = { { p[0], POLLIN, 0 }, { wl_display_get_fd(display), POLLIN, 0 } };
    ssize_t       n;

    /* The server's events are read meanwhile: a server that is waiting on
     * a RISC OS program may be sending us nothing else. */
    if (poll(fds, 2, 5000) <= 0)
      break;
    if (fds[1].revents & POLLIN)
      if (wl_display_dispatch(display) < 0)
        break;
    if (!(fds[0].revents & (POLLIN | POLLHUP)))
      continue;
    if (used + 4096 > room) {
      char *more = realloc(text, room + 65536);

      if (more == NULL)
        break;
      text = more;
      room += 65536;
    }
    n = read(p[0], text + used, room - used - 1);
    if (n <= 0)
      break;
    used += (size_t)n;
  }
  close(p[0]);
  if (text == NULL)
    text = calloc(1, 1);
  else
    text[used] = 0;
  *size = used;
  return text;
}

/* --- the source: what copy serves -------------------------------------------- */

static const char            *copied;
static bool                   cancelled;      /* the current source */
static struct wl_data_source *current;
static int         served;

static void source_target(void *data, struct wl_data_source *s, const char *mime)
{
  (void)data;
  (void)s;
  (void)mime;
}

static void source_send(void *data, struct wl_data_source *s, const char *mime, int32_t fd)
{
  size_t n = strlen(copied), done = 0;

  (void)data;
  (void)s;
  (void)mime;
  while (done < n) {
    ssize_t w = write(fd, copied + done, n - done);

    if (w <= 0)
      break;
    done += (size_t)w;
  }
  close(fd);
  served++;
}

static void source_cancelled(void *data, struct wl_data_source *s)
{
  (void)data;
  if (s == current) {
    cancelled = true;
    current = NULL;
  }
  wl_data_source_destroy(s);
}

static void source_dnd(void *data, struct wl_data_source *s)
{
  (void)data;
  (void)s;
}

static void source_action(void *data, struct wl_data_source *s, uint32_t a)
{
  (void)data;
  (void)s;
  (void)a;
}

static const struct wl_data_source_listener source_listener = {
  source_target, source_send, source_cancelled, source_dnd, source_dnd, source_action
};

static void copy(const char *text)
{
  struct wl_data_source *src = wl_data_device_manager_create_data_source(manager);

  if (device == NULL) {
    device = wl_data_device_manager_get_data_device(manager, seat);
    wl_data_device_add_listener(device, &device_listener, NULL);
  }

  copied = text;
  current = src;
  wl_data_source_add_listener(src, &source_listener, NULL);
  wl_data_source_offer(src, TEXT_MIME);
  wl_data_source_offer(src, "text/plain");
  wl_data_device_set_selection(device, src, 0);
  wl_display_flush(display);
}

/* --- --test ------------------------------------------------------------------- */

static int test(void)
{
  static const char text[] = "wl-clip test: \xc2\xa3" "5 caf\xc3\xa9";    /* "£5 café": in Latin-1 */
  int   to_child[2], failures = 0;
  pid_t pid;
  char *got;
  size_t n = 0;

  if (pipe(to_child) != 0)
    return 1;
  pid = fork();
  if (pid == 0) {
    /* The copier: serves until cancelled or told to stop; a byte from
     * the parent copies again (the fake Wimp's RISC OS program pastes at
     * the second claim, so the first is Wayland to Wayland alone). */
    close(to_child[1]);
    if (!connect_display())
      _exit(2);
    copy(text);
    while (!cancelled) {
      struct pollfd fds[2] = { { wl_display_get_fd(display), POLLIN, 0 }, { to_child[0], POLLIN, 0 } };

      wl_display_flush(display);
      if (poll(fds, 2, 10000) <= 0)
        break;
      if (fds[1].revents & (POLLIN | POLLHUP)) {
        char c;

        if (read(to_child[0], &c, 1) != 1)
          break;
        copy(text);
        continue;
      }
      if (wl_display_dispatch(display) < 0)
        break;
    }
    printf("wl-clip: copier: served %d, %s\n", served, cancelled ? "cancelled" : "stopped");
    _exit(0);
  }
  close(to_child[0]);
  if (!connect_display())
    return 1;
  /* Wayland to Wayland. */
  for (int i = 0; i < 20; i++) {
    struct timespec ts = { 0, 50000000L };

    if ((got = paste(&n)) != NULL && strcmp(got, text) == 0)
      break;
    free(got);
    got = NULL;
    nanosleep(&ts, NULL);
  }
  if (got == NULL) {
    printf("wl-clip: FAILED: Wayland to Wayland: nothing pasted\n");
    failures++;
  } else {
    printf("wl-clip: Wayland to Wayland: \"%s\"\n", got);
    free(got);
  }
  /* Through RISC OS: the fake's program pasted the copier's text and
   * copied it back, prefixed. */
  if (getenv("WL_CLIP_RISCOS") != NULL) {
    char expect[128];

    snprintf(expect, sizeof expect, "RISC OS got: %s", text);
    if (write(to_child[1], "c", 1) != 1)
      failures++;
    got = NULL;
    for (int i = 0; i < 40; i++) {
      struct timespec ts = { 0, 50000000L };

      free(got);
      if ((got = paste(&n)) != NULL && strcmp(got, expect) == 0)
        break;
      nanosleep(&ts, NULL);
    }
    if (got == NULL || strcmp(got, expect) != 0) {
      printf("wl-clip: FAILED: through RISC OS: got \"%s\", wanted \"%s\"\n",
             got != NULL ? got : "(nothing)", expect);
      failures++;
    } else {
      printf("wl-clip: through RISC OS and back: \"%s\"\n", got);
    }
    free(got);
  }
  close(to_child[1]);
  (void)waitpid(pid, NULL, 0);
  printf("wl-clip: %s\n", failures ? "FAILED" : "passed");
  return failures ? 1 : 0;
}

int main(int argc, char *argv[])
{
  /* -o FILE: what it says goes to FILE (a program started by *RunAs or
   * in another login session has no window of the caller's to say it in;
   * Doc.Plans.FastUserSwitching phase 5's test). */
  if (argc > 2 && strcmp(argv[1], "-o") == 0) {
    if (freopen(argv[2], "w", stdout) == NULL || dup2(fileno(stdout), 2) < 0)
      return 1;
    setvbuf(stdout, NULL, _IONBF, 0);
    argv[2] = argv[0];
    argv += 2;
    argc -= 2;
  }
  if (argc > 1 && strcmp(argv[1], "--test") == 0)
    return test();
  if (argc > 2 && strcmp(argv[1], "copy") == 0) {
    static char text[4096];
    size_t      n = 0;

    for (int i = 2; i < argc && n < sizeof text - 2; i++)
      n += (size_t)snprintf(text + n, sizeof text - n, "%s%s", i > 2 ? " " : "", argv[i]);
    if (!connect_display())
      return 1;
    copy(text);
    printf("wl-clip: on the clipboard until something else is copied: %s\n", text);
    fflush(stdout);
    while (!cancelled && wl_display_dispatch(display) >= 0)
      ;
    printf("wl-clip: something else was copied (served %d paste%s)\n", served,
           served == 1 ? "" : "s");
    return 0;
  }
  if (argc > 1 && strcmp(argv[1], "paste") == 0) {
    size_t n = 0;
    char  *text;

    if (!connect_display())
      return 1;
    if ((text = paste(&n)) == NULL) {
      fprintf(stderr, "wl-clip: the clipboard has no text\n");
      return 1;
    }
    fwrite(text, 1, n, stdout);
    if (n == 0 || text[n - 1] != '\n')
      putchar('\n');
    free(text);
    return 0;
  }
  fprintf(stderr, "Syntax: wl-clip copy TEXT... | paste | --test\n");
  return 1;
}
