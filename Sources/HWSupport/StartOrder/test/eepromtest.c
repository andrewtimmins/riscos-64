/* Host tests for c.eeprom (StartOrder): SHA-256 against FIPS 180-4's
 * examples, BOOT_ORDER both ways, the configuration's KEY=value, and
 * bootconf.txt replaced in a made-up image of the bootloader image's shape
 * (rpi-eeprom-config's format, as h.eeprom describes it). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "eeprom.h"

static int failed;

#define CHECK(what, cond)                                                                    \
  do {                                                                                       \
    if (!(cond)) {                                                                           \
      printf("FAIL %s\n", what);                                                             \
      failed++;                                                                              \
    } else                                                                                   \
      printf("ok   %s\n", what);                                                             \
  } while (0)

static void hex(const uint8_t *d, char *out)
{
  for (int i = 0; i < 32; i++)
    sprintf(out + 2 * i, "%02x", d[i]);
}

static void put_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v >> 24);
  p[1] = (uint8_t)(v >> 16);
  p[2] = (uint8_t)(v >> 8);
  p[3] = (uint8_t)v;
}

static uint32_t be32(const uint8_t *p)
{
  return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

int main(void)
{
  uint8_t  d[32];
  char     h[65], out[512];
  uint32_t v;

  eeprom_sha256("abc", 3, d);
  hex(d, h);
  CHECK("sha256 abc",
        strcmp(h, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
  eeprom_sha256("", 0, d);
  hex(d, h);
  CHECK("sha256 empty",
        strcmp(h, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0);
  {
    const char *m = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    eeprom_sha256(m, strlen(m), d);
    hex(d, h);
    CHECK("sha256 two blocks",
          strcmp(h, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0);
  }

  {
    uint8_t digits[3] = { 6, 1, 4 }, back[8];
    CHECK("BOOT_ORDER NVMe, SD, USB is 0xf416", eeprom_boot_order(digits, 3) == 0xF416u);
    CHECK("0xf41 is SD then USB",
          eeprom_boot_digits(0xF41u, back, 8) == 2 && back[0] == 1 && back[1] == 4);
  }

  {
    const char *c = "[all]\nBOOT_UART=1\nBOOT_ORDER=0xf41\nPOWER_OFF_ON_HALT=0\n";
    CHECK("BOOT_ORDER read", eeprom_config_number(c, "BOOT_ORDER", &v) && v == 0xF41u);
    CHECK("PCIE_PROBE absent", !eeprom_config_number(c, "PCIE_PROBE", &v));
    eeprom_config_set(c, "BOOT_ORDER", "0xf416", out, sizeof out);
    CHECK("BOOT_ORDER replaced",
          strcmp(out, "[all]\nBOOT_UART=1\nBOOT_ORDER=0xf416\nPOWER_OFF_ON_HALT=0\n") == 0);
    eeprom_config_set(c, "PCIE_PROBE", "1", out, sizeof out);
    CHECK("PCIE_PROBE added",
          strcmp(out,
                 "[all]\nBOOT_UART=1\nBOOT_ORDER=0xf41\nPOWER_OFF_ON_HALT=0\nPCIE_PROBE=1\n") == 0);
    CHECK("too small refused", eeprom_config_set(c, "X", "1", out, 8) == 0);
  }

  {
    /* Bootcode at 0, bootconf.txt at 64 KB, a padding section, then
     * pubkey.bin; the last 4 KB scratch. */
    static uint8_t img[512 * 1024];
    const char    *conf = "[all]\nBOOT_ORDER=0xf41\n";
    const char    *next = "[all]\nBOOT_ORDER=0xf461\nPCIE_PROBE=1\n";
    size_t         at, len, pad, key = 65536 + 8192;
    memset(img, 0xFF, sizeof img);
    put_be32(img, 0x55AAF00Fu);
    put_be32(img + 4, 1000);
    put_be32(img + 1008, 0x55AAFEEFu);          /* padding to 64 KB */
    put_be32(img + 1012, 65536 - 1008 - 8);
    put_be32(img + 65536, 0x55AAF11Fu);
    put_be32(img + 65536 + 4, (uint32_t)strlen(conf) + 16);
    memcpy(img + 65536 + 8, "bootconf.txt", 12);
    memset(img + 65536 + 20, 0, 4);
    memcpy(img + 65536 + 24, conf, strlen(conf));
    pad = (65536 + 8 + strlen(conf) + 16 + 7) & ~(size_t)7;
    put_be32(img + pad, 0x55AAFEEFu);
    put_be32(img + pad + 4, (uint32_t)(key - pad - 8));
    put_be32(img + key, 0x55AAF11Fu);
    put_be32(img + key + 4, 20);
    memcpy(img + key + 8, "pubkey.bin\0\0", 12);
    CHECK("bootconf.txt found", eeprom_find_config(img, sizeof img, &at, &len) &&
                                    at == 65536 + 24 && len == strlen(conf));
    CHECK("bootconf.txt replaced", eeprom_set_config(img, sizeof img, next, strlen(next)));
    CHECK("and read back", eeprom_find_config(img, sizeof img, &at, &len) &&
                               len == strlen(next) && memcmp(img + at, next, len) == 0);
    pad = (65536 + 24 + strlen(next) + 7) & ~(size_t)7;
    CHECK("padding section up to pubkey.bin",
          be32(img + pad) == 0x55AAFEEFu && be32(img + pad + 4) == key - pad - 8);
    CHECK("pubkey.bin untouched", be32(img + key) == 0x55AAF11Fu &&
                                      memcmp(img + key + 8, "pubkey.bin", 10) == 0);
    CHECK("too long refused", !eeprom_set_config(img, sizeof img, (char *)img, 5000));
    CHECK("signature", eeprom_signature(img, sizeof img, 1765500000u, out, sizeof out) ==
                               64 + 16 &&
                           strstr(out, "\nts: 1765500000\n") != NULL);
  }
  printf("%s\n", failed != 0 ? "eepromtest: FAILED" : "eepromtest: all passed");
  return failed != 0;
}
