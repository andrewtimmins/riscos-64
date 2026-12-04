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

/* evtest: a pad's /dev/input/eventN asked as SDL asks it, on the machine
 * (gmake evtest: a native program on the SDK's CLib).  Opens the device
 * O_RDONLY | O_NONBLOCK, asks EVIOCGVERSION, GID, GNAME, GBIT(0, KEY,
 * ABS) and GABS for each axis, then polls for seconds (default 10) and
 * prints every event read.  The ioctl numbers are Linux's (uapi
 * linux/input.h), written out here since the SDK has no Linux headers.
 *
 *   evtest [device] [seconds] */

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define IOC(dir, nr, size) ((unsigned long)(dir) << 30 | (unsigned long)(size) << 16 | 0x45ul << 8 | (nr))
#define EVIOCGVERSION      IOC(2, 0x01, 4)
#define EVIOCGID           IOC(2, 0x02, 8)
#define EVIOCGNAME(len)    IOC(2, 0x06, len)
#define EVIOCGBIT(ev, len) IOC(2, 0x20 + (ev), len)
#define EVIOCGABS(abs)     IOC(2, 0x40 + (abs), 24)

struct event {
  int64_t  sec, usec;
  uint16_t type, code;
  int32_t  value;
};

static int bit(const uint8_t *b, unsigned n)
{
  return (b[n / 8] >> (n % 8)) & 1;
}

int main(int argc, char *argv[])
{
  const char *dev = argc > 1 ? argv[1] : "/dev/input/event0";
  int         seconds = argc > 2 ? atoi(argv[2]) : 10;
  int         fd, version = 0, n, events = 0;
  uint16_t    id[4];
  char        name[128];
  uint8_t     evbits[8], keys[96], abs[8];
  struct stat st;
  time_t      end;

  if (stat("/dev/input", &st) == 0)
    printf("/dev/input: a directory, time %lld\n", (long long)st.st_mtime);
  else
    printf("/dev/input: stat failed (%s)\n", strerror(errno));
  if ((fd = open(dev, O_RDONLY | O_NONBLOCK)) < 0) {
    printf("%s: open failed (%s)\n", dev, strerror(errno));
    return 1;
  }
  if (fstat(fd, &st) == 0)
    printf("%s: rdev %u:%u\n", dev, (unsigned)(st.st_rdev >> 8) & 0xFFFu,
           (unsigned)(st.st_rdev & 0xFFu));
  if (ioctl(fd, EVIOCGVERSION, &version) == 0)
    printf("EVIOCGVERSION: &%06X\n", (unsigned)version);
  else
    printf("EVIOCGVERSION failed (%s)\n", strerror(errno));
  if (ioctl(fd, EVIOCGID, id) == 0)
    printf("EVIOCGID: bus %u, %04X:%04X, version &%04X\n", id[0], id[1], id[2], id[3]);
  memset(name, 0, sizeof name);
  n = ioctl(fd, EVIOCGNAME(sizeof name), name);
  printf("EVIOCGNAME: %d, \"%s\"\n", n, name);
  memset(evbits, 0, sizeof evbits);
  n = ioctl(fd, EVIOCGBIT(0, sizeof evbits), evbits);
  printf("EVIOCGBIT(0): %d, types%s%s%s\n", n, bit(evbits, 0) ? " SYN" : "",
         bit(evbits, 1) ? " KEY" : "", bit(evbits, 3) ? " ABS" : "");
  memset(keys, 0, sizeof keys);
  n = ioctl(fd, EVIOCGBIT(1, sizeof keys), keys);
  printf("EVIOCGBIT(EV_KEY): %d, keys", n);
  for (unsigned k = 0; k < sizeof keys * 8; k++)
    if (bit(keys, k))
      printf(" &%X", k);
  printf("\n");
  memset(abs, 0, sizeof abs);
  n = ioctl(fd, EVIOCGBIT(3, sizeof abs), abs);
  printf("EVIOCGBIT(EV_ABS): %d, axes", n);
  for (unsigned a = 0; a < 64; a++)
    if (bit(abs, a)) {
      int32_t info[6];
      if (ioctl(fd, EVIOCGABS(a), info) == 0)
        printf(" &%X(value %d, %d..%d, fuzz %d, flat %d)", a, info[0], info[1], info[2], info[3],
               info[4]);
    }
  printf("\n");
  n = (int)read(fd, (struct event[1]){ { 0 } }, sizeof(struct event));
  printf("read with nothing waiting: %d (%s)\n", n, n < 0 ? strerror(errno) : "");
  fflush(stdout);
  end = time(NULL) + seconds;
  while (time(NULL) < end) {
    struct pollfd p = { fd, POLLIN, 0 };
    struct event  e[16];
    if (poll(&p, 1, 500) <= 0)
      continue;
    n = (int)read(fd, e, sizeof e);
    if (n < 0) {
      printf("read: %s\n", strerror(errno));
      break;
    }
    for (int i = 0; i < n / (int)sizeof e[0]; i++, events++)
      printf("event %lld.%06lld type %u code &%X value %d\n", (long long)e[i].sec,
             (long long)e[i].usec, e[i].type, e[i].code, e[i].value);
    fflush(stdout);
  }
  printf("%d events\n", events);
  close(fd);
  return 0;
}
