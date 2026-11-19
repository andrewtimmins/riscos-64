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

/* wl-presentation: wp_presentation (Doc.Plans.Wayland 11.4).  A white bar
 * moving across a 400 by 100 window, one step a frame, drawn on each frame
 * callback with presentation feedback asked for every commit.  Each second
 * it says how many frames were presented and discarded, the mean time
 * between presentations, the refresh period and flags the compositor gave,
 * and how many vblanks were skipped (gaps in the sequence count).  Stops
 * after -t <seconds> (10 by default) with the whole run's figures. */

#include "wl-common.h"

#define W 400
#define H 100

static shm_buffer_t buf[3];
static bool         frame_due = true;
static unsigned     presented, discarded, skipped, flags_seen = 0xFFFFFFFFu, refresh;
static uint64_t     last_ns, sum_interval, last_seq, latency_sum;
static unsigned     intervals, latencies;
static unsigned     total_presented, total_discarded, total_skipped;

typedef struct {
  uint64_t committed;
} fb_t;

static void fb_sync_output(void *data, struct wp_presentation_feedback *f, struct wl_output *o)
{
  (void)data;
  (void)f;
  (void)o;
}

static void fb_presented(void *data, struct wp_presentation_feedback *f, uint32_t sec_hi,
                         uint32_t sec_lo, uint32_t nsec, uint32_t refresh_ns, uint32_t seq_hi,
                         uint32_t seq_lo, uint32_t flags)
{
  fb_t    *fb = data;
  uint64_t ns = ((uint64_t)sec_hi << 32 | sec_lo) * 1000000000u + nsec;
  uint64_t seq = (uint64_t)seq_hi << 32 | seq_lo;

  if (last_ns != 0 && ns > last_ns) {
    sum_interval += ns - last_ns;
    intervals++;
  }
  if (last_seq != 0 && seq > last_seq + 1u)
    skipped += (unsigned)(seq - last_seq - 1u);
  if (ns >= fb->committed) {
    latency_sum += ns - fb->committed;
    latencies++;
  }
  last_ns = ns;
  last_seq = seq;
  refresh = refresh_ns;
  flags_seen &= flags;
  presented++;
  free(fb);
  wp_presentation_feedback_destroy(f);
}

static void fb_discarded(void *data, struct wp_presentation_feedback *f)
{
  free(data);
  discarded++;
  wp_presentation_feedback_destroy(f);
}

static const struct wp_presentation_feedback_listener fb_listener = {
  fb_sync_output, fb_presented, fb_discarded
};

static void frame_done(void *data, struct wl_callback *cb, uint32_t t)
{
  (void)data;
  (void)t;
  wl_callback_destroy(cb);
  frame_due = true;
}

static const struct wl_callback_listener frame_listener = { frame_done };

static void draw(uint32_t *p, unsigned n)
{
  int bar = (int)(n * 4u % W);

  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++)
      p[y * W + x] = x >= bar && x < bar + 8 ? 0xFFFFFFFFu : 0xFF203040u;
}

static void report(const char *when)
{
  printf("wl-presentation: %s: %u presented, %u discarded, %u vblanks skipped; every %.2f ms "
         "(refresh %.2f ms), %.2f ms from commit to the screen; flags%s%s%s\n", when, presented,
         discarded, skipped, intervals ? (double)sum_interval / intervals / 1e6 : 0.0,
         refresh / 1e6, latencies ? (double)latency_sum / latencies / 1e6 : 0.0,
         flags_seen != 0xFFFFFFFFu && (flags_seen & 1u) ? " vsync" : "",
         flags_seen != 0xFFFFFFFFu && (flags_seen & 2u) ? " hw-clock" : "",
         flags_seen != 0xFFFFFFFFu && (flags_seen & 4u) ? " hw-completion" : "");
  fflush(stdout);
}

int main(int argc, char *argv[])
{
  unsigned n = 0;
  uint64_t start, second, limit = 10u * 1000000000u;

  if (argc > 2 && strcmp(argv[1], "-t") == 0)
    limit = (uint64_t)atoi(argv[2]) * 1000000000u;
  wl_start("wl-presentation", "wl-presentation: wp_presentation");
  if (wl.presentation == NULL)
    wl_die("the compositor has no wp_presentation");
  printf("wl-presentation: clock %u (CLOCK_MONOTONIC is %d)\n", wl.clock_id, CLOCK_MONOTONIC);
  for (unsigned i = 0; i < 3; i++)
    shm_buffer(&buf[i], W, H, WL_SHM_FORMAT_XRGB8888);
  start = second = now_ns();
  while (!wl.closed && now_ns() - start < limit) {
    if (frame_due) {
      shm_buffer_t *b = NULL;

      for (unsigned i = 0; i < 3 && b == NULL; i++)
        if (!buf[i].busy)
          b = &buf[i];
      if (b != NULL) {
        fb_t *fb = calloc(1, sizeof *fb);

        draw(b->pixels, n++);
        wl_surface_attach(wl.surface, b->buffer, 0, 0);
        wl_surface_damage_buffer(wl.surface, 0, 0, W, H);
        wl_callback_add_listener(wl_surface_frame(wl.surface), &frame_listener, NULL);
        if (fb != NULL)
          wp_presentation_feedback_add_listener(wp_presentation_feedback(wl.presentation,
                                                                          wl.surface),
                                                &fb_listener, fb);
        if (fb != NULL)
          fb->committed = now_ns();
        wl_surface_commit(wl.surface);
        b->busy = true;
        frame_due = false;
      }
    }
    if (wl_wait(50) < 0)
      break;
    if (now_ns() - second >= 1000000000u) {
      second = now_ns();
      report("this second");
      total_presented += presented;
      total_discarded += discarded;
      total_skipped += skipped;
      presented = discarded = skipped = 0;
    }
  }
  presented += total_presented;
  discarded += total_discarded;
  skipped += total_skipped;
  report("the whole run");
  return 0;
}
