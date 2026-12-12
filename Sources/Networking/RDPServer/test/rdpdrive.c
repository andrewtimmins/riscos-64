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

/* rdpdrive: a scripted RDP client on the build host, for the R5 test of
 * RDPServer in QEMU (Doc.Plans.RDPServer 17).  It is !Remote's own client
 * (Desktop.RemoteDesktop c.rdp: FreeRDP 3's client library, NLA) built for
 * the host, as RemoteDesktop.test's rdpgrab is, driven by a list of steps:
 *
 *   rdpdrive <host> <port> <user> <password> <width> <height> <step>...
 *
 *   wait:<seconds>          let the picture come
 *   shot:<file.ppm>         the picture as the client has it
 *   move:<x>,<y>            the pointer, in the client's pixels
 *   click:<x>,<y>[,<b>]     a click (b 1 left, 2 middle, 4 right; 1)
 *   down:<x>,<y>,<b> up:<x>,<y>   a button held and let go (drags)
 *   type:<text>             each character as the scan codes of a UK
 *                           keyboard (Shift where needed); \n is Return
 *   key:<code>[,e]          one scan code down and up (e: extended)
 *   uni:<text>              each character as a Unicode event
 *
 * It says what happened on standard output, ending with the number of
 * updates; the exit status is 0 only if every step was done connected.
 *
 * Build: cc -std=gnu11 -O1 -I<freerdp host build>/include -I<source>/include
 *   -I<build>/winpr/include -I<source>/winpr/include
 *   -I../../../Desktop/RemoteDesktop/h-as-rdp.h ... (test.GNUmakefile). */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "rdp.h"

static uint32_t *pic;
static int       pw, ph;
static rdp_t    *c;

static uint32_t *resize(void *owner, int w, int h)
{
  (void)owner;
  free(pic);
  pic = calloc((size_t)w * (size_t)h, 4);
  pw = w;
  ph = h;
  printf("resized to %d by %d\n", w, h);
  return pic;
}

static int verify(void *owner, const char *host, int port, const char *subject,
                  const char *issuer, const char *fingerprint, bool changed)
{
  (void)owner;
  printf("certificate %s:%d subject %s issuer %s %s%s\n", host, port, subject, issuer, fingerprint,
         changed ? " (changed)" : "");
  return RDP_CERT_ONCE;
}

static void logline(const char *l)
{
  fprintf(stderr, "%s\n", l);
}

static void run(double seconds)
{
  struct timespec t0, t;
  char            why[300];

  clock_gettime(CLOCK_MONOTONIC, &t0);
  do {
    int  x, y, w, h;
    bool r;

    if (!rdpc_poll(c, why, sizeof why)) {
      printf("ended: %s\n", why);
      printf("updates %lu\n", rdpc_updates(c));
      exit(3);
    }
    (void)rdpc_changed(c, &x, &y, &w, &h, &r);
    nanosleep(&(struct timespec){ 0, 10000000 }, NULL);
    clock_gettime(CLOCK_MONOTONIC, &t);
  } while ((t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9 < seconds);
}

static void shot(const char *name)
{
  FILE *f = fopen(name, "wb");

  if (f == NULL)
    return;
  rdpc_lock(c);
  fprintf(f, "P6\n%d %d\n255\n", pw, ph);
  for (int i = 0; i < pw * ph; i++) {
    uint32_t p = pic[i];

    fputc(p & 0xFF, f);
    fputc((p >> 8) & 0xFF, f);
    fputc((p >> 16) & 0xFF, f);
  }
  rdpc_unlock(c);
  fclose(f);
  printf("shot %s\n", name);
}

/* A UK keyboard's scan code for a character, *shift if it needs Shift. */
static unsigned scancode(int ch, bool *shift)
{
  static const char row1[] = "qwertyuiop", row2[] = "asdfghjkl", row3[] = "zxcvbnm";
  static const char digits[] = "1234567890";
  static const struct { char c; unsigned sc; bool shift; } other[] = {
    { ' ', 0x39, false }, { '\n', 0x1C, false }, { '-', 0x0C, false }, { '_', 0x0C, true },
    { '=', 0x0D, false }, { '+', 0x0D, true }, { '.', 0x34, false }, { '>', 0x34, true },
    { ',', 0x33, false }, { '<', 0x33, true }, { '/', 0x35, false }, { '?', 0x35, true },
    { ';', 0x27, false }, { ':', 0x27, true }, { '\'', 0x28, false }, { '@', 0x28, true },
    { '!', 0x02, true }, { '"', 0x03, true }, { '$', 0x05, true }, { '%', 0x06, true },
    { '^', 0x07, true }, { '&', 0x08, true }, { '*', 0x09, true }, { '(', 0x0A, true },
    { ')', 0x0B, true }, { '#', 0x2B, false }, { '~', 0x2B, true }, { '[', 0x1A, false },
    { ']', 0x1B, false }, { '\b', 0x0E, false }, { '\t', 0x0F, false },
  };
  const char *k;
  int         lower = ch >= 'A' && ch <= 'Z' ? ch + 32 : ch;

  *shift = ch >= 'A' && ch <= 'Z';
  if ((k = strchr(row1, lower)) != NULL && lower != 0) return 0x10 + (unsigned)(k - row1);
  if ((k = strchr(row2, lower)) != NULL && lower != 0) return 0x1E + (unsigned)(k - row2);
  if ((k = strchr(row3, lower)) != NULL && lower != 0) return 0x2C + (unsigned)(k - row3);
  if ((k = strchr(digits, ch)) != NULL && ch != 0) return 0x02 + (unsigned)(k - digits);
  for (size_t i = 0; i < sizeof other / sizeof other[0]; i++)
    if (other[i].c == ch) {
      *shift = other[i].shift;
      return other[i].sc;
    }
  return 0;
}

static void type(const char *text)
{
  for (const char *p = text; *p != 0; p++) {
    int      ch = *p;
    bool     shift = false;
    unsigned sc;

    if (ch == '\\' && p[1] == 'n') {
      ch = '\n';
      p++;
    }
    if ((sc = scancode(ch, &shift)) == 0)
      continue;
    if (shift)
      rdpc_key(c, 0x2A, false, true);
    rdpc_key(c, sc, false, true);
    run(0.03);
    rdpc_key(c, sc, false, false);
    if (shift)
      rdpc_key(c, 0x2A, false, false);
    run(0.03);
  }
}

int main(int argc, char **argv)
{
  rdp_view_t v = { NULL, resize, verify, logline };
  char       why[300];

  if (argc < 8) {
    fprintf(stderr, "rdpdrive <host> <port> <user> <password> <width> <height> <step>...\n");
    return 2;
  }
  rdpc_init(getenv("RDPDRIVE_LOG") ? logline : NULL, getenv("RDPDRIVE_VERBOSE") != NULL);
  c = rdpc_new(&v);
  if (c == NULL || !rdpc_connect(c, argv[1], atoi(argv[2]), argv[3], argv[4], "", RDP_SEC_NLA,
                                atoi(argv[5]), atoi(argv[6]), why, sizeof why)) {
    printf("connect failed: %s\n", why);
    return 1;
  }
  printf("connected: %d by %d, security %s\n", rdpc_width(c), rdpc_height(c), rdpc_security(c));
  for (int i = 7; i < argc; i++) {
    const char *s = argv[i];
    int         x = 0, y = 0, b = 1;

    printf("step %s\n", s);
    fflush(stdout);
    if (strncmp(s, "wait:", 5) == 0)
      run(atof(s + 5));
    else if (strncmp(s, "shot:", 5) == 0)
      shot(s + 5);
    else if (sscanf(s, "move:%d,%d", &x, &y) == 2) {
      rdpc_pointer(c, x, y, 0);
      run(0.1);
    } else if (sscanf(s, "click:%d,%d,%d", &x, &y, &b) >= 2) {
      rdpc_pointer(c, x, y, 0);
      run(0.1);
      rdpc_pointer(c, x, y, (unsigned)b);
      run(0.1);
      rdpc_pointer(c, x, y, 0);
      run(0.2);
    } else if (sscanf(s, "down:%d,%d,%d", &x, &y, &b) == 3) {
      rdpc_pointer(c, x, y, (unsigned)b);
      run(0.2);
    } else if (sscanf(s, "up:%d,%d", &x, &y) == 2) {
      rdpc_pointer(c, x, y, 0);
      run(0.2);
    } else if (strncmp(s, "type:", 5) == 0)
      type(s + 5);
    else if (strncmp(s, "uni:", 4) == 0) {
      for (const char *p = s + 4; *p != 0; p++) {
        rdpc_unicode(c, (unsigned char)*p);
        run(0.03);
      }
    } else if (strncmp(s, "key:", 4) == 0) {
      unsigned sc = (unsigned)strtoul(s + 4, NULL, 0);
      bool     e = strstr(s + 4, ",e") != NULL;

      rdpc_key(c, sc, e, true);
      run(0.05);
      rdpc_key(c, sc, e, false);
      run(0.05);
    }
  }
  printf("updates %lu, %d by %d\n", rdpc_updates(c), pw, ph);
  rdpc_free(c);
  return 0;
}
