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

/* wl-framelate: frame callbacks the Wimp does not answer are answered by
 * the server (c.server, frame_timer_fired).  The host test's fake Wimp
 * never answers this window's frames (its title), so every callback here
 * comes from the server's own timer: three commits, each with a frame
 * callback, each answered after the server's 250 ms and well inside two
 * seconds.  As a client a frozen GTK 3 is: it draws nothing until "done". */

#include "wl-common.h"

#define W 200
#define H 100

static bool done;

static void frame_done(void *data, struct wl_callback *cb, uint32_t time)
{
  (void)data;
  (void)time;
  wl_callback_destroy(cb);
  done = true;
}

static const struct wl_callback_listener frame_listener = { frame_done };

int main(int argc, char *argv[])
{
  shm_buffer_t b;
  uint64_t     worst = 0, best = ~0ull;


  (void)wl_limit(argc, argv, 0);
  wl_start("wl-framelate", "wl-framelate");
  shm_buffer(&b, W, H, WL_SHM_FORMAT_XRGB8888);
  for (int i = 0; i < 3; i++) {
    uint64_t t0, t;

    memset(b.pixels, 0x40 * (i + 1), (size_t)W * H * 4);
    done = false;
    wl_callback_add_listener(wl_surface_frame(wl.surface), &frame_listener, NULL);
    wl_surface_attach(wl.surface, b.buffer, 0, 0);
    wl_surface_damage_buffer(wl.surface, 0, 0, W, H);
    wl_surface_commit(wl.surface);
    t0 = now_ns();
    while (!done && now_ns() - t0 < 3000000000ull)
      if (wl_wait(50) < 0)
        wl_die("the connection");
    t = (now_ns() - t0) / 1000000u;
    if (!done) {
      fprintf(stderr, "wl-framelate: frame %d never answered (3 s)\n", i);
      return 1;
    }
    if (t < best) best = t;
    if (t > worst) worst = t;
    if (t < 200 || t > 2000) {
      fprintf(stderr, "wl-framelate: frame %d answered after %llu ms\n", i, (unsigned long long)t);
      return 1;
    }
  }
  printf("wl-framelate: 3 unanswered frame callbacks answered by the server in %llu to %llu ms\n",
         (unsigned long long)best, (unsigned long long)worst);
  return 0;
}
