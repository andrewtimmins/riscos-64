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

/* The host test of RP1Sound's c.axidma and c.dwi2s: the cyclic ring's
 * descriptors checked field by field against Linux's dw_axi_dma_set_hw_desc
 * arithmetic (worked out here by hand for RP1's parameters, not from
 * c.axidma's code), the channel's configuration words, the service's
 * restart, and the I2S block's registers after a start and stop. */

#include <stdio.h>
#include <string.h>

#include "rp1sound.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

static uint32_t dmac[0x1000 / 4];
static uint32_t i2s[0x1000 / 4];
static axi_lli_t lli[8] __attribute__((aligned(64)));

static uint32_t ch(unsigned n, uint32_t reg)
{
  return dmac[(AXI_CH(n) + reg) / 4u];
}

static void test_tx(void)
{
  axi_cyclic_t c = {
    .dmac = dmac, .channel = 0, .to_dev = true, .handshake = 0x20, .dev_width_log2 = 1,
    .dev_burst = 4, .dev = 0xC0400A01C8ull, .lli = lli, .lli_bus = 0x10000ull,
    .ring_bus = 0x20000ull, .block = 1024, .blocks = 4,
  };
  uint32_t st;

  memset(dmac, 0, sizeof dmac);
  check(axidma_prepare(&c), "tx: prepared");
  for (unsigned i = 0; i < 4; i++) {
    /* MEM_TO_DEV: mem_width = __ffs(16 | addr | 1024) = 4, so block_ts =
     * 1024 >> 4 = 64; ctl_lo = 1 << 11 (16-bit destination) | 4 << 8
     * (128-bit source) | 1 << 18 (destination msize, bursts of 4) | 3 << 14
     * (source msize, 16) | 1 << 6 (the destination not incremented). */
    uint32_t want_lo = (1u << 11) | (4u << 8) | (1u << 18) | (3u << 14) | (1u << 6);
    uint32_t want_hi = (1u << 31) | (1u << 30) | (1u << 6) | (1u << 15) | (4u << 7) | (4u << 16);
    check(lli[i].sar == 0x20000ull + 1024u * i, "tx: sar the ring's block");
    check(lli[i].dar == 0xC0400A01C8ull, "tx: dar the FIFO");
    check(lli[i].block_ts_lo == 63u, "tx: block_ts 64 items less one");
    check(lli[i].ctl_lo == want_lo, "tx: ctl_lo");
    check(lli[i].ctl_hi == want_hi, "tx: ctl_hi valid, last, bursts of 4");
    check(lli[i].llp == 0x10000ull + 64u * ((i + 1u) % 4u), "tx: llp the next, the last the first");
  }
  axidma_start(&c);
  check(ch(0, AXI_CH_CFG_L) == ((3u << 2) | 3u | (0x20u << 11)), "tx: cfg_lo lists both sides, dst per &20");
  check(ch(0, AXI_CH_CFG_H) == (1u << 0), "tx: cfg_hi memory to peripheral, priority 0");
  check(ch(0, AXI_CH_LLP) == 0x10000u && ch(0, AXI_CH_LLP + 4u) == 0, "tx: LLP the first");
  check(ch(0, AXI_CH_INTSIGNAL_ENA) == ((1u << 1) | 0x3F7FE0u), "tx: DMA_TRF and errors signalled");
  check(dmac[AXI_DMAC_CHEN / 4u] == ((1u << 0) | (1u << 8)), "tx: enabled with its write-enable");

  /* A block's end: the controller has stopped (CHEN clear), DMA_TRF set,
   * and the write-back cleared a descriptor's valid bit. */
  dmac[AXI_DMAC_CHEN / 4u] = 0;
  dmac[(AXI_CH(0) + AXI_CH_INTSTATUS) / 4u] = 1u << 1;
  lli[1].ctl_hi &= ~(1u << 31);
  check(axidma_service(&c, &st) == 1u && st == (1u << 1), "tx: the service counts the block");
  check((lli[1].ctl_hi & (1u << 31)) != 0, "tx: valid again");
  check(dmac[(AXI_CH(0) + AXI_CH_INTCLEAR) / 4u] == (1u << 1), "tx: status cleared");
  check(dmac[AXI_DMAC_CHEN / 4u] == ((1u << 0) | (1u << 8)), "tx: enabled again");

  /* An error: disabled, not counted. */
  dmac[(AXI_CH(0) + AXI_CH_INTSTATUS) / 4u] = 1u << 7;
  check(axidma_service(&c, &st) == 0u, "tx: an error is no block");
  check(dmac[AXI_DMAC_CHEN / 4u] == (1u << 8), "tx: disabled after an error");
}

static void test_rx(void)
{
  axi_cyclic_t c = {
    .dmac = dmac, .channel = 1, .to_dev = false, .handshake = 0x1F, .dev_width_log2 = 1,
    .dev_burst = 4, .dev = 0xC0400A01C0ull, .lli = lli, .lli_bus = 0x10040ull,
    .ring_bus = 0x30000ull, .block = 3840, .blocks = 8,
  };
  axi_cyclic_t bad;

  memset(dmac, 0, sizeof dmac);
  check(axidma_prepare(&c), "rx: prepared");
  /* DEV_TO_MEM: block_ts = 3840 >> 1 = 1920; mem_width min(__ffs(16 |
   * addr | 3840) = 4, 2) = 2; ctl_lo = 1 << 8 (16-bit source) | 2 << 11
   * (32-bit destination) | 3 << 18 (destination msize) | 1 << 14 (source
   * msize) | 1 << 4 (the source not incremented). */
  check(lli[0].sar == 0xC0400A01C0ull && lli[0].dar == 0x30000ull, "rx: from the FIFO to the ring");
  check(lli[3].dar == 0x30000ull + 3u * 3840u, "rx: block 3's place");
  check(lli[0].block_ts_lo == 1919u, "rx: block_ts 1920 samples less one");
  check(lli[0].ctl_lo == ((1u << 8) | (2u << 11) | (3u << 18) | (1u << 14) | (1u << 4)), "rx: ctl_lo");
  check(lli[7].llp == 0x10040ull, "rx: the last links to the first");
  axidma_start(&c);
  check(ch(1, AXI_CH_CFG_L) == ((3u << 2) | 3u | (0x1Fu << 4)), "rx: cfg_lo src per &1F");
  check(ch(1, AXI_CH_CFG_H) == ((2u << 0) | (1u << 20)), "rx: cfg_hi peripheral to memory, priority 1");
  check(dmac[AXI_DMAC_CHEN / 4u] == ((1u << 1) | (1u << 9)), "rx: channel 1 enabled");
  bad = c;
  bad.block = 0x100000u;
  check(!axidma_prepare(&bad), "rx: a block over &40000 items refused");
  bad = c;
  bad.lli_bus = 0x10020ull;
  check(!axidma_prepare(&bad), "rx: misaligned descriptors refused");
}

static void test_i2s(void)
{
  dwi2s_t d;

  memset(i2s, 0, sizeof i2s);
  i2s[I2S_COMP_PARAM_1 / 4u] = (2u << 2) | (1u << 4) | (1u << 5) | (1u << 6);   /* FIFO 8 */
  dwi2s_init(&d, i2s, 4);
  check(d.fifo_depth == 8u && d.fifo_th == 4u, "i2s: FIFO 8, threshold 4");
  dwi2s_start(&d, true);
  check(i2s[I2S_TCR(0) / 4u] == 2u, "i2s: 16-bit transmit");
  check(i2s[I2S_TFCR(0) / 4u] == 3u, "i2s: TFCR depth - threshold - 1");
  check(i2s[I2S_TER(0) / 4u] == 1u && i2s[I2S_ITER / 4u] == 1u, "i2s: transmit on");
  check(i2s[I2S_CCR / 4u] == 0x10u, "i2s: 64 bit clocks a frame");
  check(i2s[I2S_DMACR / 4u] == ((1u << 17) | (1u << 8)), "i2s: transmit DMA on");
  check(i2s[I2S_IER / 4u] == 1u && i2s[I2S_CER / 4u] == 1u, "i2s: block and clock on");
  dwi2s_start(&d, false);
  check(i2s[I2S_RFCR(0) / 4u] == 3u && i2s[I2S_RCR(0) / 4u] == 2u, "i2s: receive 16-bit, RFCR");
  check(i2s[I2S_DMACR / 4u] == ((1u << 17) | (1u << 16) | (1u << 8) | 1u), "i2s: both DMA on");
  dwi2s_stop(&d, true);
  check(i2s[I2S_CER / 4u] == 1u, "i2s: the clock kept for the receiver");
  check(i2s[I2S_DMACR / 4u] == ((1u << 16) | 1u) && i2s[I2S_RTXDMA / 4u] == 1u, "i2s: transmit DMA off");
  dwi2s_stop(&d, false);
  check(i2s[I2S_CER / 4u] == 0u && i2s[I2S_IER / 4u] == 0u, "i2s: all off");
}

int main(void)
{
  test_tx();
  test_rx();
  test_i2s();
  printf("rp1soundtest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
