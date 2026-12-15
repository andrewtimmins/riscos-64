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

/* udpsweep HOST PORT COUNT [FILE]: UDP round trips to udpecho.py on HOST, timed
 * in nanoseconds, for datagrams of 1, 4, 8, 16, 32 and 60 KB each way:
 * "out" sends the size and has 16 bytes back (this machine's fragments
 * out), "in" sends 16 bytes and has the size back (the host's fragments
 * in).  Each request carries its sequence number and the size wanted
 * back; a reply with an older number is a late one and is not counted.
 * For each: min, median, 99th, max (microseconds), how many took over
 * 20 ms, and how many had no answer within a second.  To FILE if given
 * (each line written and closed as it comes), else standard output. */

#include <arpa/inet.h>
#include <errno.h>
#include <stdarg.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static uint64_t now_ns(void)
{
  struct timespec t;

  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

static int cmp(const void *a, const void *b)
{
  uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;

  return x < y ? -1 : x > y;
}

static uint8_t     buf[65536], got[65536];
static const char *out_file;

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...)
{
  va_list ap;
  FILE   *f = out_file != NULL ? fopen(out_file, "a") : stdout;

  if (f == NULL)
    return;
  va_start(ap, fmt);
  vfprintf(f, fmt, ap);
  va_end(ap);
  if (f != stdout)
    fclose(f);
  else
    fflush(f);
}

int main(int argc, char **argv)
{
  static const unsigned sizes[] = { 1024, 4096, 8192, 16384, 32768, 61440 };
  struct sockaddr_in to;
  int                s, count;
  uint32_t           seq = 0;
  uint64_t          *t;

  if (argc < 4) {
    fprintf(stderr, "udpsweep HOST PORT COUNT [FILE]\n");
    return 2;
  }
  count = atoi(argv[3]);
  if (argc > 4)
    out_file = argv[4];
  t = calloc((size_t)count, sizeof *t);
  s = socket(AF_INET, SOCK_DGRAM, 0);
  if (s < 0 || t == NULL) {
    say("udpsweep: socket: %s\n", strerror(errno));
    return 1;
  }
  {
    int            big = 1 << 20;
    struct timeval tv = { 1, 0 };
    (void)setsockopt(s, SOL_SOCKET, SO_RCVBUF, &big, sizeof big);
    (void)setsockopt(s, SOL_SOCKET, SO_SNDBUF, &big, sizeof big);
    (void)setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  }
  memset(&to, 0, sizeof to);
  to.sin_family = AF_INET;
  to.sin_port = htons((uint16_t)atoi(argv[2]));
  to.sin_addr.s_addr = inet_addr(argv[1]);
  for (unsigned i = 0; i < sizeof buf; i++)
    buf[i] = (uint8_t)(i * 7u + 3u);
  for (int way = 0; way < 2; way++)
    for (unsigned z = 0; z < sizeof sizes / sizeof sizes[0]; z++) {
      unsigned out = way == 0 ? sizes[z] : 16, back = way == 0 ? 16 : sizes[z];
      int      n = 0, lost = 0, slow = 0, senderr = 0;

      for (int i = 0; i < count; i++) {
        uint64_t start, end;
        ssize_t  r;
        seq++;
        memcpy(buf, &seq, 4);
        memcpy(buf + 4, &back, 4);
        start = now_ns();
        if (sendto(s, buf, out, 0, (struct sockaddr *)&to, sizeof to) != (ssize_t)out) {
          if (senderr++ == 0)
            say("  %s %u: sendto: %s\n", way == 0 ? "out" : "in", sizes[z], strerror(errno));
          continue;
        }
        for (;;) {
          uint32_t was;
          r = recv(s, got, sizeof got, 0);
          if (r < 4)
            break;
          memcpy(&was, got, 4);
          if (was == seq)
            break;
        }
        end = now_ns();
        if (r < 4 || (unsigned)r != back) {
          lost++;
          continue;
        }
        t[n] = end - start;
        if (t[n] > 20000000u)
          slow++;
        n++;
      }
      qsort(t, (size_t)n, sizeof *t, cmp);
      if (n > 0)
        say("%-3s %5u: %4d done, min %6llu us, median %6llu, 99th %6llu, max %7llu; "
               "over 20 ms %d, lost %d, send errors %d\n",
               way == 0 ? "out" : "in", sizes[z], n, (unsigned long long)(t[0] / 1000),
               (unsigned long long)(t[n / 2] / 1000), (unsigned long long)(t[n * 99 / 100] / 1000),
               (unsigned long long)(t[n - 1] / 1000), slow, lost, senderr);
      else
        say("%-3s %5u: none done; lost %d, send errors %d\n", way == 0 ? "out" : "in",
               sizes[z], lost, senderr);
    }
  say("udpsweep: done\n");
  return 0;
}
