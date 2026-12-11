/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* wl-frames: a window that draws whenever the server says it may (a frame
 * callback), as every toolkit does, and counts the callbacks: for fast
 * user switching (Doc.Plans.FastUserSwitching 5.5, 5.7, phase 5), where
 * a session's server withholds them while another session is at the
 * screen, so its clients idle, and answers them all when it is shown
 * again.
 *
 *   wl-frames [-t seconds]   draw and count, a line a second on standard
 *                            output: "wl-frames: 12 s: 60 frame callbacks
 *                            (total 700)"; ten minutes unless told
 *   wl-frames --test         the host test (test/host/run): its fake Wimp
 *                            gives the server login session WL_FAKE_SESSION
 *                            and shows the session in the file WL_FAKE_SHOWN;
 *                            this shows another for 1.5 s and checks that no
 *                            callback came meanwhile, that the client is
 *                            still served (a roundtrip), and that callbacks
 *                            come again within half a second of its own
 *                            session being shown.  Exit 0 if right. */

#include "wl-common.h"

#define W 160
#define H 90

static unsigned long callbacks;
static bool          waiting;
static shm_buffer_t  b;

static void draw(void);

static void frame_done(void *data, struct wl_callback *cb, uint32_t time)
{
  (void)data;
  (void)time;
  wl_callback_destroy(cb);
  callbacks++;
  waiting = false;
  draw();
}

static const struct wl_callback_listener frame_listener = { frame_done };

static void draw(void)
{
  uint32_t colour = 0xFF000000u | (uint32_t)((callbacks * 7u) & 0xFFu) << 8 | 0x40u;

  for (int i = 0; i < W * H; i++)
    b.pixels[i] = colour;
  wl_callback_add_listener(wl_surface_frame(wl.surface), &frame_listener, NULL);
  wl_surface_attach(wl.surface, b.buffer, 0, 0);
  wl_surface_damage_buffer(wl.surface, 0, 0, W, H);
  wl_surface_commit(wl.surface);
  waiting = true;
}

/* Callbacks counted for ms milliseconds of dispatching. */
static unsigned long count_for(unsigned ms)
{
  unsigned long before = callbacks;
  uint64_t      end = now_ns() + (uint64_t)ms * 1000000u;

  while (now_ns() < end)
    if (wl_wait(20) < 0)
      wl_die("the connection");
  return callbacks - before;
}

static bool show(const char *path, int session)
{
  FILE *f = fopen(path, "w");

  if (f == NULL)
    return false;
  fprintf(f, "%d\n", session);
  fclose(f);
  return true;
}

static int test(void)
{
  const char   *path = getenv("WL_FAKE_SHOWN"), *own_text = getenv("WL_FAKE_SESSION");
  int           own = own_text != NULL ? atoi(own_text) : 0, failures = 0;
  unsigned long shown1, hidden, shown2 = 0;
  uint64_t      t0, first = 0;

  if (path == NULL || own == 0) {
    printf("wl-frames: no WL_FAKE_SHOWN or WL_FAKE_SESSION: nothing to check\n");
    return 0;
  }
  (void)show(path, own);
  draw();
  shown1 = count_for(800);
  if (shown1 < 3) {
    printf("wl-frames: FAILED: only %lu callbacks in 0.8 s while shown\n", shown1);
    failures++;
  }
  /* Another person at the screen: a tick (125 ms) for the server to see. */
  (void)show(path, own + 1);
  (void)count_for(400);
  hidden = count_for(1500);
  if (hidden != 0) {
    printf("wl-frames: FAILED: %lu callbacks in 1.5 s while another session was shown\n", hidden);
    failures++;
  }
  /* Still served while hidden: the server answers a roundtrip. */
  if (wl_display_roundtrip(wl.display) < 0) {
    printf("wl-frames: FAILED: no roundtrip while hidden\n");
    failures++;
  }
  (void)show(path, own);
  t0 = now_ns();
  while (now_ns() - t0 < 1000000000u) {
    unsigned long before = callbacks;

    if (wl_wait(10) < 0)
      wl_die("the connection");
    if (callbacks != before && first == 0)
      first = (now_ns() - t0) / 1000000u;
  }
  shown2 = callbacks;
  if (first == 0 || first > 500) {
    printf("wl-frames: FAILED: callbacks did not come again within 0.5 s of being shown (%llu ms)\n",
           (unsigned long long)first);
    failures++;
  }
  printf("wl-frames: %lu callbacks in 0.8 s shown, %lu in 1.5 s hidden, again %llu ms after "
         "being shown (total %lu): %s\n", shown1, hidden, (unsigned long long)first, shown2,
         failures ? "FAILED" : "passed");
  return failures ? 1 : 0;
}

int main(int argc, char *argv[])
{
  uint64_t limit = wl_limit(argc, argv, 600000000000ull), start;
  unsigned long last = 0;

  wl_start("wl-frames", "wl-frames");
  shm_buffer(&b, W, H, WL_SHM_FORMAT_XRGB8888);
  if (wl_testing)
    return test();
  draw();
  start = now_ns();
  for (unsigned second = 1; now_ns() - start < limit; second++) {
    while (now_ns() - start < (uint64_t)second * 1000000000u)
      if (wl_wait(50) < 0)
        wl_die("the connection");
    printf("wl-frames: %u s: %lu frame callbacks (total %lu)%s\n", second, callbacks - last,
           callbacks, waiting ? ", waiting for one" : "");
    fflush(stdout);
    last = callbacks;
  }
  return 0;
}
