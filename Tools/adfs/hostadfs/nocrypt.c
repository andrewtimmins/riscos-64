/* Host stand-in (Tools.adfs testfilecore and testgdriver): what c.module and c.crypt
 * reach in KernelLib for encrypted G directories (c.crypt) and for
 * Service_FSExtension (KernelLib c.fsxformat).  None of it is used on the
 * discs the host harnesses make or read, so each does nothing; KernelLib's
 * own ciphers are built for AArch64 (c.aesce) and are tested by KernelLib's
 * own tests. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "kernel.h"
#include "cipher.h"
#include "fsxformat.h"

void cipher_wipe(void *p, size_t n) { memset(p, 0, n); }
void hkdf_sha512(const void *ikm, size_t ikmlen, const void *salt, size_t saltlen, const void *info,
                 size_t infolen, uint8_t *out, size_t outlen)
{
  (void)ikm; (void)ikmlen; (void)salt; (void)saltlen; (void)info; (void)infolen;
  memset(out, 0, outlen);
}
void aes_setkey(aes_t *a, const uint8_t *key, size_t keylen) { (void)a; (void)key; (void)keylen; }
void xts_setkey(xts_t *x, const uint8_t *key, size_t keylen) { (void)x; (void)key; (void)keylen; }
void xts_crypt(const xts_t *x, bool decrypt, uint64_t unit, uint8_t *buf, size_t n)
{
  (void)x; (void)decrypt; (void)unit; (void)buf; (void)n;
}
void cbc_cts_crypt(const aes_t *a, bool decrypt, const uint8_t iv[16], uint8_t *buf, size_t n)
{
  (void)a; (void)decrypt; (void)iv; (void)buf; (void)n;
}
void adiantum_setkey(adiantum_t *a, const uint8_t key[32]) { (void)a; (void)key; }
void adiantum_crypt(const adiantum_t *a, bool decrypt, const uint8_t tweak[32], uint8_t *buf, size_t n)
{
  (void)a; (void)decrypt; (void)tweak; (void)buf; (void)n;
}
void fsxf_register(const fsxf_t *f, uint32_t *handle) { (void)f; *handle = 0; }
void fsxf_deregister(uint32_t *handle) { *handle = 0; }
void fsxf_service(const fsxf_t *f, uint32_t *handle, _kernel_swi_regs *r)
{
  (void)f; (void)handle; (void)r;
}
