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

/* The MIDI module's packing on the host (c.midicore). */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned checks, failed;
#define CHECK(c, what) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, what); } } while (0)

static unsigned char got[8][300];
static size_t        len[8];
static unsigned      n;

static void emit(void *ctx, const uint8_t *p, size_t k)
{
  (void)ctx;
  if (n < 8) {
    memcpy(got[n], p, k);
    len[n++] = k;
  }
}

int main(void)
{
  uint8_t      b[3];
  midi_txasm_t a;

  CHECK(midi_command_bytes(0x7F3C90u | 1u << 28, b) == 3 && b[0] == 0x90 && b[1] == 0x3C && b[2] == 0x7F,
        "TxCommand: MakeIns's note on, port 1 in bits 28-29: three bytes");
  CHECK(midi_command_bytes(0x05C1u, b) == 2 && b[1] == 5, "TxCommand: a program change: two bytes");
  CHECK(midi_command_bytes(0xFAu, b) == 1, "TxCommand: Start: one byte");
  CHECK(midi_command_bytes(0x3C40u, b) == 0, "TxCommand: no status: nothing");
  CHECK(midi_command_bytes(0x02000090u | 0x3C00u, b) == 2, "TxCommand: its byte count field wins");
  b[0] = 0x80; b[1] = 0x3C; b[2] = 0x00;
  CHECK(midi_rx_word(b, 3, 2) == (0x003C80u | 3u << 24 | 2u << 28), "RxCommand: bytes, count and port");

  memset(&a, 0, sizeof a);
  n = 0;
  midi_tx_byte(&a, 0x90, emit, NULL);
  midi_tx_byte(&a, 0x3C, emit, NULL);
  CHECK(n == 0, "TxByte: part of a message: nothing yet");
  midi_tx_byte(&a, 0xF8, emit, NULL);
  CHECK(n == 1 && len[0] == 1 && got[0][0] == 0xF8, "TxByte: a clock goes at once, inside a message");
  midi_tx_byte(&a, 0x64, emit, NULL);
  CHECK(n == 2 && len[1] == 3 && got[1][0] == 0x90 && got[1][2] == 0x64, "TxByte: the note on whole");
  midi_tx_byte(&a, 0x40, emit, NULL);
  midi_tx_byte(&a, 0x00, emit, NULL);
  CHECK(n == 3 && got[2][0] == 0x90 && got[2][1] == 0x40, "TxByte: running status");
  midi_tx_byte(&a, 0xF0, emit, NULL);
  midi_tx_byte(&a, 0x7E, emit, NULL);
  midi_tx_byte(&a, 0x01, emit, NULL);
  midi_tx_byte(&a, 0xF7, emit, NULL);
  CHECK(n == 4 && len[3] == 4 && got[3][0] == 0xF0 && got[3][3] == 0xF7, "TxByte: System Exclusive at its F7");
  midi_tx_byte(&a, 0x40, emit, NULL);
  CHECK(n == 4, "TxByte: no running status after System Exclusive");
  printf("MIDI host tests: %u checks, %u failed\n", checks, failed);
  return failed != 0;
}
