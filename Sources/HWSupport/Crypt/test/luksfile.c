/* Copyright 2026 RISC OS Developments Ltd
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

/* luksfile: the LUKS2 engine (c.luks2) on an image file on the host, for
 * test/interop's interchange with Linux's cryptsetup.
 *
 *   luksfile IMG open PASS                  the volume key, in hex, and the slot
 *   luksfile IMG format aes|adiantum SECTOR PASS [-recovery]
 *   luksfile IMG addkey PASS NEWPASS
 *   luksfile IMG kill SLOT
 *   luksfile IMG read PASS OUT              the data area decrypted into OUT
 *   luksfile IMG write PASS IN              IN encrypted into the data area
 *   luksfile IMG dump                       what the header says */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cipher.h"
#include "luks2.h"

static FILE *img;

static bool rd(void *arg, uint64_t sector, uint32_t count, void *buf)
{
  (void)arg;
  return fseeko(img, (off_t)(sector * 512), SEEK_SET) == 0 && fread(buf, 512, count, img) == count;
}

static bool wr(void *arg, uint64_t sector, uint32_t count, const void *buf)
{
  (void)arg;
  return fseeko(img, (off_t)(sector * 512), SEEK_SET) == 0 && fwrite(buf, 512, count, img) == count;
}

static bool rnd(void *arg, void *out, size_t n)
{
  FILE *f = fopen("/dev/urandom", "rb");
  bool  ok = f != NULL && fread(out, 1, n, f) == n;

  (void)arg;
  if (f != NULL)
    fclose(f);
  return ok;
}

static void *alloc(void *arg, size_t n)
{
  (void)arg;
  return aligned_alloc(64, (n + 63) / 64 * 64);
}

static void release(void *arg, void *p, size_t n)
{
  (void)arg;
  (void)n;
  free(p);
}

/* The data area in units of the segment's sector size, each numbered as
 * dm-crypt's plain64 numbers it for LUKS2: in 512-byte sectors. */
static void data_crypt(const luks_t *l, const uint8_t *key, bool decrypt, uint64_t first_byte, uint8_t *buf,
                       size_t n)
{
  static adiantum_t a;
  static xts_t      x;

  if (l->cipher == LUKS_CIPHER_ADIANTUM)
    adiantum_setkey(&a, key);
  else
    xts_setkey(&x, key, l->key_bytes);
  for (size_t off = 0; off < n; off += l->sector_size) {
    uint64_t iv = (first_byte + off) / 512 + l->iv_tweak;

    if (l->cipher == LUKS_CIPHER_ADIANTUM) {
      uint8_t tweak[32];

      memset(tweak, 0, sizeof tweak);
      for (int i = 0; i < 8; i++)
        tweak[i] = (uint8_t)(iv >> (8 * i));
      adiantum_crypt(&a, decrypt, tweak, buf + off, l->sector_size);
    } else
      xts_crypt(&x, decrypt, iv, buf + off, l->sector_size);
  }
}

/* Argon2id's memory for new slots: 64 MiB, as the module's, or LUKSFILE_KIB. */
static uint32_t kib(void)
{
  const char *e = getenv("LUKSFILE_KIB");

  return e != NULL ? (uint32_t)atoi(e) : 65536u;
}

int main(int argc, char **argv)
{
  luks_io_t   io;
  luks_t      l;
  const char *why;
  uint8_t     key[64];
  int         slot = -1;

  if (argc < 3 || (img = fopen(argv[1], "r+b")) == NULL) {
    fprintf(stderr, "luksfile IMG open|format|addkey|kill|read|write|dump ...\n");
    return 2;
  }
  memset(&io, 0, sizeof io);
  fseeko(img, 0, SEEK_END);
  io.sectors = (uint64_t)ftello(img) / 512;
  io.read = rd;
  io.write = wr;
  io.random = rnd;
  io.alloc = alloc;
  io.release = release;
  if (strcmp(argv[2], "format") == 0 && argc >= 6) {
    luks_kdf_t kdf = { LUKS_KDF_ARGON2ID, 4, kib(), 4, 0 };
    char       rec[64];
    bool       with = argc >= 7 && strcmp(argv[6], "-recovery") == 0;

    if (with && !luks_recovery_make(&io, rec))
      return 1;
    why = luks_format(&io, &l, strcmp(argv[3], "adiantum") == 0 ? LUKS_CIPHER_ADIANTUM : LUKS_CIPHER_AES_XTS,
                      (uint32_t)atoi(argv[4]), "luksfile", argv[5], strlen(argv[5]), &kdf, with ? rec : NULL, key);
    if (why != NULL) {
      fprintf(stderr, "format: %s\n", why);
      return 1;
    }
    if (with)
      printf("recovery %s\n", rec);
    printf("uuid %s\n", l.uuid);
    return 0;
  }
  if ((why = luks_read(&io, &l)) != NULL) {
    fprintf(stderr, "read: %s\n", why);
    return 1;
  }
  if (strcmp(argv[2], "dump") == 0) {
    printf("uuid %s\nlabel %s\ncipher %s\nkey_bytes %u\nsector_size %u\ndata_offset %llu\nseqid %llu\n", l.uuid,
           l.label, luks_cipher_name(l.cipher), l.key_bytes, l.sector_size, (unsigned long long)l.data_offset,
           (unsigned long long)l.seqid);
    for (int k = 0; k < LUKS_SLOTS; k++)
      if (l.slot[k].used)
        printf("slot %d kdf %d role %d\n", k, l.slot[k].kdf, l.slot[k].role);
    return 0;
  }
  if (strcmp(argv[2], "kill") == 0 && argc >= 4) {
    why = luks_kill_slot(&io, &l, atoi(argv[3]));
    if (why != NULL)
      fprintf(stderr, "kill: %s\n", why);
    return why != NULL;
  }
  if (argc < 4)
    return 2;
  {
    char   digits[64];
    size_t n = luks_recovery_normal(argv[3], digits, sizeof digits);

    why = n != 0 ? luks_unlock(&io, &l, -1, digits, n, key, &slot) : "x";
    if (why != NULL)
      why = luks_unlock(&io, &l, -1, argv[3], strlen(argv[3]), key, &slot);
  }
  if (why != NULL) {
    fprintf(stderr, "open: %s\n", why);
    return 1;
  }
  if (strcmp(argv[2], "open") == 0) {
    printf("key ");
    for (uint32_t i = 0; i < l.key_bytes; i++)
      printf("%02x", key[i]);
    printf("\nslot %d\n", slot);
    return 0;
  }
  if (strcmp(argv[2], "addkey") == 0 && argc >= 5) {
    luks_kdf_t kdf = { LUKS_KDF_ARGON2ID, 4, kib(), 4, 0 };

    why = luks_add_slot(&io, &l, key, argv[4], strlen(argv[4]), &kdf, LUKS_ROLE_PASSPHRASE, &slot);
    if (why != NULL)
      fprintf(stderr, "addkey: %s\n", why);
    else
      printf("slot %d\n", slot);
    return why != NULL;
  }
  if ((strcmp(argv[2], "read") == 0 || strcmp(argv[2], "write") == 0) && argc >= 5) {
    bool     reading = argv[2][0] == 'r';
    FILE    *f = fopen(argv[4], reading ? "wb" : "rb");
    uint64_t size = io.sectors * 512 - l.data_offset;
    uint8_t *buf = malloc(1024 * 1024);

    if (f == NULL || buf == NULL)
      return 1;
    for (uint64_t off = 0; off < size; off += 1024 * 1024) {
      size_t n = size - off < 1024 * 1024 ? (size_t)(size - off) : 1024 * 1024;

      if (reading) {
        if (!rd(NULL, (l.data_offset + off) / 512, (uint32_t)(n / 512), buf))
          return 1;
        data_crypt(&l, key, true, off, buf, n);
        fwrite(buf, 1, n, f);
      } else {
        size_t got = fread(buf, 1, n, f);

        if (got == 0)
          break;
        memset(buf + got, 0, n - got);
        data_crypt(&l, key, false, off, buf, n);
        if (!wr(NULL, (l.data_offset + off) / 512, (uint32_t)(n / 512), buf))
          return 1;
      }
    }
    fclose(f);
    free(buf);
    return 0;
  }
  return 2;
}
