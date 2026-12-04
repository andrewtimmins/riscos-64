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

/* uaudiotest: c.uaudio's descriptor reader on configuration descriptors
 * written out by hand.
 *
 *   mic1   ADC1 appendix B, "USB Microphone": every byte as the example's
 *          tables B-1 to B-14 give it (8 kHz mono 16-bit, no feature unit)
 *   head1  a typical UAC1 headset: speaker path IT -> FU -> OT and mic path
 *          IT -> FU -> OT, 16-bit 44.1/48 kHz and 24-bit 48 kHz playback
 *          settings, an adaptive OUT and a continuous-rate mono IN
 *   head2  a typical UAC2 headset: interface association, clock source,
 *          17-byte terminals, 4-byte feature controls, asynchronous OUT
 *          with its feedback endpoint, and a RANGE answer for the rates
 *
 * Each is also cut at every length and read again, which must never read
 * past what it was given (built with the address sanitiser).
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "uaudio.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* ADC1 appendix B.2 to B.5, the USB microphone's configuration. */
static const uint8_t mic1[] = {
  /* B.2.2 configuration: wTotalLength &0064, 2 interfaces */
  0x09, 0x02, 0x64, 0x00, 0x02, 0x01, 0x00, 0x80, 0x0A,
  /* B.3.1 standard AC interface: 0, alt 0, no endpoints, class 1/1 */
  0x09, 0x04, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x00,
  /* B.3.2 class-specific AC header: ADC 1.00, wTotalLength &001E, one
   * streaming interface, number 1 */
  0x09, 0x24, 0x01, 0x00, 0x01, 0x1E, 0x00, 0x01, 0x01,
  /* B.3.3 input terminal 1: microphone &0201, mono */
  0x0C, 0x24, 0x02, 0x01, 0x01, 0x02, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
  /* B.3.4 output terminal 2: USB streaming &0101, source 1 */
  0x09, 0x24, 0x03, 0x02, 0x01, 0x01, 0x00, 0x01, 0x00,
  /* B.4.1 AS interface 1 alt 0: zero bandwidth */
  0x09, 0x04, 0x01, 0x00, 0x00, 0x01, 0x02, 0x00, 0x00,
  /* B.4.2 AS interface 1 alt 1: one endpoint */
  0x09, 0x04, 0x01, 0x01, 0x01, 0x01, 0x02, 0x00, 0x00,
  /* B.4.3 AS general: terminal link 2, delay 1, PCM */
  0x07, 0x24, 0x01, 0x02, 0x01, 0x01, 0x00,
  /* B.4.4 type I format: mono, 2-byte subframe, 16 bits, one rate 8000 */
  0x0B, 0x24, 0x02, 0x01, 0x01, 0x02, 0x10, 0x01, 0x40, 0x1F, 0x00,
  /* B.5.1 standard endpoint: &81 IN, isochronous none, 16 bytes, 1 ms */
  0x09, 0x05, 0x81, 0x01, 0x10, 0x00, 0x01, 0x00, 0x00,
  /* B.5.2 class-specific endpoint: no controls */
  0x07, 0x25, 0x01, 0x00, 0x00, 0x00, 0x00,
};

/* A typical UAC1 headset. */
static const uint8_t head1[] = {
  0x09, 0x02, 0x00, 0x00, 0x03, 0x01, 0x00, 0x80, 0x32,
  0x09, 0x04, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x00,
  /* header: ADC 1.00, total 71 (&47), two streaming interfaces 1 and 2 */
  0x0A, 0x24, 0x01, 0x00, 0x01, 0x47, 0x00, 0x02, 0x01, 0x02,
  /* IT 1: USB streaming, 2 channels, L R */
  0x0C, 0x24, 0x02, 0x01, 0x01, 0x01, 0x00, 0x02, 0x03, 0x00, 0x00, 0x00,
  /* FU 2: source 1, control size 1: master mute+volume, L volume, R volume */
  0x0A, 0x24, 0x06, 0x02, 0x01, 0x01, 0x03, 0x02, 0x02, 0x00,
  /* OT 3: speaker, source 2 */
  0x09, 0x24, 0x03, 0x03, 0x01, 0x03, 0x00, 0x02, 0x00,
  /* IT 4: microphone, mono */
  0x0C, 0x24, 0x02, 0x04, 0x01, 0x02, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
  /* FU 5: source 4, master mute+volume, channel 1 none */
  0x09, 0x24, 0x06, 0x05, 0x04, 0x01, 0x03, 0x00, 0x00,
  /* OT 6: USB streaming, source 5 */
  0x09, 0x24, 0x03, 0x06, 0x01, 0x01, 0x00, 0x05, 0x00,
  /* AS 1 alt 0 */
  0x09, 0x04, 0x01, 0x00, 0x00, 0x01, 0x02, 0x00, 0x00,
  /* AS 1 alt 1: 16-bit stereo 44100 and 48000, adaptive OUT 192 bytes */
  0x09, 0x04, 0x01, 0x01, 0x01, 0x01, 0x02, 0x00, 0x00,
  0x07, 0x24, 0x01, 0x01, 0x01, 0x01, 0x00,
  0x0E, 0x24, 0x02, 0x01, 0x02, 0x02, 0x10, 0x02, 0x44, 0xAC, 0x00, 0x80, 0xBB, 0x00,
  0x09, 0x05, 0x01, 0x09, 0xC0, 0x00, 0x01, 0x00, 0x00,
  0x07, 0x25, 0x01, 0x01, 0x01, 0x01, 0x00,
  /* AS 1 alt 2: 24-bit stereo 48000 */
  0x09, 0x04, 0x01, 0x02, 0x01, 0x01, 0x02, 0x00, 0x00,
  0x07, 0x24, 0x01, 0x01, 0x01, 0x01, 0x00,
  0x0B, 0x24, 0x02, 0x01, 0x02, 0x03, 0x18, 0x01, 0x80, 0xBB, 0x00,
  0x09, 0x05, 0x01, 0x09, 0x20, 0x01, 0x01, 0x00, 0x00,
  0x07, 0x25, 0x01, 0x01, 0x00, 0x00, 0x00,
  /* AS 2 alt 0 */
  0x09, 0x04, 0x02, 0x00, 0x00, 0x01, 0x02, 0x00, 0x00,
  /* AS 2 alt 1: 16-bit mono 8000 to 48000 continuous, async IN 98 bytes */
  0x09, 0x04, 0x02, 0x01, 0x01, 0x01, 0x02, 0x00, 0x00,
  0x07, 0x24, 0x01, 0x06, 0x01, 0x01, 0x00,
  0x0E, 0x24, 0x02, 0x01, 0x01, 0x02, 0x10, 0x00, 0x40, 0x1F, 0x00, 0x80, 0xBB, 0x00,
  0x09, 0x05, 0x82, 0x05, 0x62, 0x00, 0x01, 0x00, 0x00,
  0x07, 0x25, 0x01, 0x01, 0x00, 0x00, 0x00,
};

/* A typical UAC2 headset, high speed. */
static const uint8_t head2[] = {
  0x09, 0x02, 0x00, 0x00, 0x03, 0x01, 0x00, 0x80, 0x32,
  /* interface association: first 0, three, class 1, protocol &20 */
  0x08, 0x0B, 0x00, 0x03, 0x01, 0x00, 0x20, 0x00,
  0x09, 0x04, 0x00, 0x00, 0x00, 0x01, 0x01, 0x20, 0x00,
  /* header: ADC 2.00, category headset (4), total 107 (&6B) */
  0x09, 0x24, 0x01, 0x00, 0x02, 0x04, 0x6B, 0x00, 0x00,
  /* clock source 10: internal programmable, frequency host-settable */
  0x08, 0x24, 0x0A, 0x0A, 0x03, 0x07, 0x00, 0x00,
  /* IT 1: USB streaming, clock 10, 2 channels */
  0x11, 0x24, 0x02, 0x01, 0x01, 0x01, 0x00, 0x0A, 0x02, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00,
  /* FU 2: source 1; master mute+volume, L volume, R volume (0b11 each) */
  0x12, 0x24, 0x06, 0x02, 0x01, 0x0F, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x0C, 0x00,
  0x00, 0x00, 0x00,
  /* OT 3: headphones, source 2, clock 10 */
  0x0C, 0x24, 0x03, 0x03, 0x02, 0x03, 0x00, 0x02, 0x0A, 0x00, 0x00, 0x00,
  /* IT 4: microphone, clock 10, mono */
  0x11, 0x24, 0x02, 0x04, 0x01, 0x02, 0x00, 0x0A, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00,
  /* FU 5: source 4; master mute read-only (0b01), volume host-settable */
  0x0E, 0x24, 0x06, 0x05, 0x04, 0x0D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  /* OT 6: USB streaming, source 5, clock 10 */
  0x0C, 0x24, 0x03, 0x06, 0x01, 0x01, 0x00, 0x05, 0x0A, 0x00, 0x00, 0x00,
  /* AS 1 alt 0 */
  0x09, 0x04, 0x01, 0x00, 0x00, 0x01, 0x02, 0x20, 0x00,
  /* AS 1 alt 1: 16-bit stereo, async OUT 32 bytes every microframe, and
   * its feedback IN endpoint */
  0x09, 0x04, 0x01, 0x01, 0x02, 0x01, 0x02, 0x20, 0x00,
  0x10, 0x24, 0x01, 0x01, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x02, 0x03, 0x00, 0x00, 0x00,
  0x00,
  0x06, 0x24, 0x02, 0x01, 0x02, 0x10,
  0x07, 0x05, 0x01, 0x05, 0x20, 0x00, 0x01,
  0x08, 0x25, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x07, 0x05, 0x81, 0x11, 0x04, 0x00, 0x04,
  /* AS 1 alt 2: 24 bits in 4 bytes, stereo */
  0x09, 0x04, 0x01, 0x02, 0x02, 0x01, 0x02, 0x20, 0x00,
  0x10, 0x24, 0x01, 0x01, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x02, 0x03, 0x00, 0x00, 0x00,
  0x00,
  0x06, 0x24, 0x02, 0x01, 0x04, 0x18,
  0x07, 0x05, 0x01, 0x05, 0x40, 0x00, 0x01,
  0x08, 0x25, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x07, 0x05, 0x81, 0x11, 0x04, 0x00, 0x04,
  /* AS 2 alt 0 */
  0x09, 0x04, 0x02, 0x00, 0x00, 0x01, 0x02, 0x20, 0x00,
  /* AS 2 alt 1: 16-bit mono, async IN 16 bytes every microframe */
  0x09, 0x04, 0x02, 0x01, 0x01, 0x01, 0x02, 0x20, 0x00,
  0x10, 0x24, 0x01, 0x06, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
  0x00,
  0x06, 0x24, 0x02, 0x01, 0x02, 0x10,
  0x07, 0x05, 0x82, 0x05, 0x10, 0x00, 0x01,
  0x08, 0x25, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* A copy with wTotalLength filled in, as a device would send it. */
static uint8_t *config(const uint8_t *d, unsigned n)
{
  uint8_t *c = malloc(n);
  memcpy(c, d, n);
  c[2] = (uint8_t)n;
  c[3] = (uint8_t)(n >> 8);
  return c;
}

/* The AC header's wTotalLength must agree with the class-specific
 * descriptors that follow it, as the spec's own examples do: a check on
 * the hand-written arrays themselves. */
static unsigned ac_total(const uint8_t *d, unsigned n)
{
  unsigned at = d[0], total = 0;
  bool     in = false;

  for (; at + 2 <= n; at += d[at]) {
    if (d[at + 1] == 4)
      in = d[at + 6] == 1;
    else if (d[at + 1] == 0x24 && in)
      total += d[at];
  }
  return total;
}

static void test_mic1(void)
{
  ua_function_t f;
  uint32_t      rate = 0;
  int           r;
  char          line[300];

  check(sizeof mic1 == 0x64, "mic1: appendix B's 100 bytes");
  check(ac_total(mic1, sizeof mic1) == 0x1E, "mic1: AC total &1E");
  r = ua_parse(mic1, sizeof mic1, 0, &f);
  check(r == UA_OK, "mic1: read");
  check(f.version == 1 && f.adc == 0x0100, "mic1: UAC 1.00");
  check(f.entities == 2, "mic1: two terminals");
  check(ua_entity(&f, 1) != NULL && ua_entity(&f, 1)->terminal_type == UA_TT_MICROPHONE,
        "mic1: IT 1 microphone");
  check(ua_entity(&f, 2) != NULL && ua_entity(&f, 2)->source[0] == 1, "mic1: OT 2 from 1");
  check(f.streams == 1 && f.stream[0].interface == 1 && f.stream[0].in, "mic1: capture on 1");
  check(f.stream[0].alts == 1 && f.stream[0].alt[0].alternate == 1, "mic1: alt 1 only");
  {
    const ua_alt_t *a = &f.stream[0].alt[0];
    check(a->pcm && a->channels == 1 && a->subframe == 2 && a->bits == 16, "mic1: 16-bit mono");
    check(!a->continuous && a->nrates == 1 && a->rates[0] == 8000, "mic1: 8000 Hz");
    check(a->ep_address == 0x81 && a->ep_max_packet == 16 && a->ep_interval == 1 &&
              a->ep_sync == UA_SYNC_NONE && !a->ep_sampling_freq,
          "mic1: endpoint &81, 16 bytes");
    check(ua_packet_bytes(a, 8000, 1000) == 16, "mic1: 16 bytes a ms");
  }
  check(ua_choose(&f.stream[0], &rate) == 0 && rate == 8000, "mic1: chooses its one, 8000");
  check(ua_feature_for(&f, &f.stream[0], &f.stream[0].alt[0]) == NULL, "mic1: no feature unit");
  check(ua_far_terminal(&f, &f.stream[0], &f.stream[0].alt[0]) == UA_TT_MICROPHONE,
        "mic1: far end is the microphone");
  check(ua_clock_for(&f, &f.stream[0].alt[0]) == 0, "mic1: no clock (UAC1)");
  ua_describe_stream(&f, &f.stream[0], 0, rate, line, sizeof line);
  printf("  mic1:  %s\n", line);
  check(strstr(line, "capture from microphone") != NULL, "mic1: described");
  check(ua_parse(mic1, sizeof mic1, 1, &f) == UA_NOT_AUDIO, "mic1: 1 is not AudioControl");
}

static void test_head1(void)
{
  ua_function_t      f;
  uint8_t           *c = config(head1, sizeof head1);
  uint32_t           rate = 0;
  const ua_entity_t *fu;
  char               line[300];

  check(ac_total(head1, sizeof head1) == 0x47, "head1: AC total &47");
  check(ua_parse(c, sizeof head1, 0, &f) == UA_OK, "head1: read");
  check(f.entities == 6 && f.streams == 2, "head1: six entities, two streams");
  check(!f.stream[0].in && f.stream[0].interface == 1 && f.stream[0].alts == 2,
        "head1: playback on 1, two settings");
  check(f.stream[1].in && f.stream[1].interface == 2 && f.stream[1].alts == 1,
        "head1: capture on 2");
  check(f.stream[0].alt[0].nrates == 2 && f.stream[0].alt[0].rates[1] == 48000,
        "head1: 44100 and 48000");
  check(f.stream[0].alt[0].ep_sync == UA_SYNC_ADAPTIVE && f.stream[0].alt[0].ep_sampling_freq,
        "head1: adaptive OUT with a sampling frequency control");
  check(f.stream[0].alt[1].bits == 24 && f.stream[0].alt[1].subframe == 3, "head1: 24-bit");
  check(ua_choose(&f.stream[0], &rate) == 0 && rate == 48000, "head1: 16-bit 48000 first");
  check(f.stream[1].alt[0].continuous && f.stream[1].alt[0].rate_min == 8000 &&
            f.stream[1].alt[0].rate_max == 48000,
        "head1: mic 8000-48000 continuous");
  check(ua_choose(&f.stream[1], &rate) == 0 && rate == 48000, "head1: mic at 48000");
  check(f.stream[1].alt[0].ep_sync == UA_SYNC_ASYNC && f.stream[1].alt[0].ep_max_packet == 98,
        "head1: async IN 98 bytes");
  fu = ua_feature_for(&f, &f.stream[0], &f.stream[0].alt[0]);
  check(fu != NULL && fu->id == 2 && fu->volume_mask == 7 && fu->mute_mask == 1 &&
            fu->fu_channels == 2,
        "head1: playback FU 2, volume master+L+R, mute master");
  fu = ua_feature_for(&f, &f.stream[1], &f.stream[1].alt[0]);
  check(fu != NULL && fu->id == 5 && fu->volume_mask == 1 && fu->mute_mask == 1,
        "head1: capture FU 5");
  check(ua_far_terminal(&f, &f.stream[0], &f.stream[0].alt[0]) == UA_TT_SPEAKER,
        "head1: playback to the speaker");
  ua_describe_stream(&f, &f.stream[0], 0, 48000, line, sizeof line);
  printf("  head1: %s\n", line);
  ua_describe_stream(&f, &f.stream[1], 0, 48000, line, sizeof line);
  printf("  head1: %s\n", line);
  free(c);
}

static void test_head2(void)
{
  ua_function_t      f;
  uint8_t           *c = config(head2, sizeof head2);
  uint32_t           rate = 0;
  const ua_entity_t *fu;
  char               line[300];
  /* RANGE answers: {44100}, {48000..96000 by 48000}; and 8000..96000 by 1 */
  static const uint8_t range[] = { 0x02, 0x00,
                                   0x44, 0xAC, 0x00, 0x00, 0x44, 0xAC, 0x00, 0x00, 0, 0, 0, 0,
                                   0x80, 0xBB, 0x00, 0x00, 0x00, 0x77, 0x01, 0x00,
                                   0x80, 0xBB, 0x00, 0x00 };
  static const uint8_t wide[] = { 0x01, 0x00, 0x40, 0x1F, 0, 0, 0x00, 0x77, 0x01, 0x00,
                                  0x01, 0, 0, 0 };

  check(ac_total(head2, sizeof head2) == 0x6B, "head2: AC total &6B");
  check(ua_parse(c, sizeof head2, 0, &f) == UA_OK, "head2: read");
  check(f.version == 2 && f.adc == 0x0200, "head2: UAC 2.00");
  check(f.entities == 7 && f.streams == 2, "head2: seven entities, two streams");
  check(ua_entity(&f, 10) != NULL && ua_entity(&f, 10)->subtype == UA2_AC_CLOCK_SOURCE &&
            ua_entity(&f, 10)->clock_controls == 7,
        "head2: clock source 10");
  check(ua_entity(&f, 1)->channels == 2 && ua_entity(&f, 1)->clock == 10, "head2: IT 1");
  check(!f.stream[0].in && f.stream[0].alts == 2 && f.stream[1].in && f.stream[1].alts == 1,
        "head2: playback 1 (two), capture 2 (one)");
  {
    const ua_alt_t *a = &f.stream[0].alt[0];
    check(a->pcm && a->channels == 2 && a->subframe == 2 && a->bits == 16, "head2: 16-bit stereo");
    check(a->ep_address == 0x01 && a->ep_sync == UA_SYNC_ASYNC && a->feedback_address == 0x81,
          "head2: async OUT &01, feedback &81");
    check(a->nrates == 0 && !a->continuous, "head2: no rates before RANGE");
    check(f.stream[0].alt[1].subframe == 4 && f.stream[0].alt[1].bits == 24,
          "head2: 24 in 4 bytes");
  }
  check(ua_choose(&f.stream[0], &rate) < 0, "head2: nothing chosen without rates");
  check(ua_clock_for(&f, &f.stream[0].alt[0]) == 10 && ua_clock_for(&f, &f.stream[1].alt[0]) == 10,
        "head2: both on clock 10");
  for (unsigned i = 0; i < f.stream[0].alts; i++)
    check(ua_parse_range(range, sizeof range, &f.stream[0].alt[i]) == 2, "head2: RANGE read");
  check(f.stream[0].alt[0].nrates == 3 && f.stream[0].alt[0].rates[0] == 44100 &&
            f.stream[0].alt[0].rates[1] == 48000 && f.stream[0].alt[0].rates[2] == 96000,
        "head2: 44100, 48000, 96000");
  check(ua_choose(&f.stream[0], &rate) == 0 && rate == 48000, "head2: 16-bit 48000 chosen");
  check(ua_parse_range(wide, sizeof wide, &f.stream[1].alt[0]) == 1 &&
            f.stream[1].alt[0].continuous && f.stream[1].alt[0].rate_min == 8000 &&
            f.stream[1].alt[0].rate_max == 96000,
        "head2: 8000-96000 by 1 is continuous");
  check(ua_parse_range(range, 10, &f.stream[1].alt[0]) == 0, "head2: a short RANGE reads none");
  check(ua_parse_range(wide, sizeof wide, &f.stream[1].alt[0]) == 1, "head2: again");
  check(ua_choose(&f.stream[1], &rate) == 0 && rate == 48000, "head2: mic at 48000");
  fu = ua_feature_for(&f, &f.stream[0], &f.stream[0].alt[0]);
  check(fu != NULL && fu->id == 2 && fu->volume_mask == 7 && fu->mute_mask == 1,
        "head2: playback FU 2");
  fu = ua_feature_for(&f, &f.stream[1], &f.stream[1].alt[0]);
  check(fu != NULL && fu->id == 5 && fu->volume_mask == 1 && fu->mute_mask == 0,
        "head2: capture FU 5, read-only mute left out");
  check(ua_far_terminal(&f, &f.stream[0], &f.stream[0].alt[0]) == UA_TT_HEADPHONES,
        "head2: playback to headphones");
  ua_describe_stream(&f, &f.stream[0], 0, 48000, line, sizeof line);
  printf("  head2: %s\n", line);
  free(c);
}

/* Choosing among settings made up here. */
static void test_choose(void)
{
  ua_stream_t s;
  uint32_t    rate;

  memset(&s, 0, sizeof s);
  s.alts = 2;
  s.alt[0] = (ua_alt_t){ .alternate = 1, .pcm = true, .channels = 2, .subframe = 3, .bits = 24,
                         .nrates = 1, .rates = { 48000 } };
  s.alt[1] = (ua_alt_t){ .alternate = 2, .pcm = true, .channels = 2, .subframe = 2, .bits = 16,
                         .nrates = 2, .rates = { 32000, 44100 } };
  check(ua_choose(&s, &rate) == 1 && rate == 44100, "choose: 16-bit 44100 before 24-bit 48000");
  s.alt[1].pcm = false;
  check(ua_choose(&s, &rate) == 0 && rate == 48000, "choose: only PCM");
  s.alt[1] = (ua_alt_t){ .alternate = 2, .pcm = true, .channels = 1, .subframe = 3, .bits = 24,
                         .nrates = 1, .rates = { 48000 } };
  check(ua_choose(&s, &rate) == 0, "choose: stereo before mono");
  s.alt[0].rates[0] = 96000;
  s.alt[1].rates[0] = 32000;
  check(ua_choose(&s, &rate) == 1 && rate == 32000, "choose: 32000 nearer 48000 than 96000");
  s.alts = 1;
  s.alt[0].nrates = 2;
  s.alt[0].rates[0] = 32000;
  s.alt[0].rates[1] = 64000;
  check(ua_choose(&s, &rate) == 0 && rate == 64000, "choose: the higher on a tie");
}

static void test_volume(void)
{
  check(ua_db16_from_volume(0) == 0, "volume: 0 dB");
  check(ua_db16_from_volume(256) == 16, "volume: +1 dB");
  check(ua_db16_from_volume(-256 * 40) == -640, "volume: -40 dB");
  check(ua_db16_from_volume(-8) == -1 && ua_db16_from_volume(7) == 0, "volume: rounding");
  check(ua_db16_from_volume(UA_VOLUME_SILENCE) == -32768, "volume: silence");
  check(ua_volume_from_db16(-640) == -10240, "volume: back to -40 dB");
  check(ua_volume_from_db16(5000) == 32767, "volume: clamped");
  check(ua_volume_from_db16(-40000) == -32767, "volume: floor, not silence");
}

/* Every prefix of each configuration read: no crash, no read beyond. */
static void test_cut(const uint8_t *d, unsigned n, const char *name)
{
  unsigned ok = 0;
  char     what[64];

  for (unsigned len = 0; len <= n; len++) {
    ua_function_t f;
    uint8_t      *c = malloc(len ? len : 1);
    memcpy(c, d, len);
    if (ua_parse(len ? c : NULL, len, 0, &f) == UA_OK)
      ok++;
    free(c);
  }
  snprintf(what, sizeof what, "%s: cut short at every length", name);
  check(ok >= 1, what);
}

int main(void)
{
  test_mic1();
  test_head1();
  test_head2();
  test_choose();
  test_volume();
  test_cut(mic1, sizeof mic1, "mic1");
  test_cut(head1, sizeof head1, "head1");
  test_cut(head2, sizeof head2, "head2");
  printf("uaudiotest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
