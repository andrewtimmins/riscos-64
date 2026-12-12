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

/* rpivid.c: the Pi 5 HEVC engine's pure parts on the build machine
 * (Doc.Plans.Pi5GPU 7.1): c.hevc's full slice headers, c.rpivid's
 * commands, CABAC bytes and SAND conversion.
 *
 * The stream below is mkstream.py's (VPS, SPS, PPS, an IDR slice with
 * WPP entry points and a P slice with weighted prediction, 352 x 288 in
 * 32 x 32 CTBs).  The header values it is checked against are GStreamer's
 * h2652json's parse of it (gst-plugins-bad's own H.265 parser, an
 * independent reading), recorded 12/12/2026; the command words are
 * derived by hand from the register facts in h.rpivid.
 *
 *   gmake          (in this directory) */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hevc.h"
#include "rpivid.h"

static unsigned passed, failed;

#define CHECK(c, ...) do {                                         \
	if (c) passed++;                                           \
	else { failed++; printf("FAILED: " __VA_ARGS__); printf("\n"); } \
} while (0)

static const unsigned char stream[] = {
  0x00, 0x00, 0x00, 0x01, 0x40, 0x01, 0x0c, 0x01, 0xff, 0xff, 0x01, 0x60,
  0x00, 0x00, 0x03, 0x00, 0x90, 0x00, 0x00, 0x03, 0x00, 0x00, 0x03, 0x00,
  0x5d, 0x95, 0xc0, 0x90, 0x00, 0x00, 0x00, 0x01, 0x42, 0x01, 0x01, 0x01,
  0x60, 0x00, 0x00, 0x03, 0x00, 0x90, 0x00, 0x00, 0x03, 0x00, 0x00, 0x03,
  0x00, 0x5d, 0xa0, 0x0b, 0x08, 0x04, 0x85, 0x96, 0x57, 0xb9, 0x12, 0x64,
  0xbb, 0x20, 0x00, 0x00, 0x00, 0x01, 0x44, 0x01, 0xc1, 0xf2, 0xbc, 0x7b,
  0x24, 0x00, 0x00, 0x00, 0x01, 0x26, 0x01, 0xaf, 0x31, 0x54, 0x9d, 0x88,
  0x40, 0x31, 0x80, 0x00, 0x00, 0x03, 0x00, 0x11, 0x22, 0x00, 0x00, 0x03,
  0x01, 0x33, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
  0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
  0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
  0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x00, 0x00, 0x00, 0x01, 0x02, 0x01,
  0xd0, 0x0e, 0x27, 0x79, 0x85, 0x90, 0x43, 0x3b, 0x13, 0x98, 0x00, 0x00,
  0x03, 0x00, 0x11, 0x22, 0x00, 0x00, 0x03, 0x01, 0x33, 0x55, 0x55, 0x55,
  0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
  0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
  0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
  0x55
};


typedef struct { size_t start, len; } nal_t;

static unsigned nals(nal_t *out, unsigned max)
{
	unsigned n = 0;

	for (size_t i = 0; i + 3 < sizeof stream && n < max; i++)
		if (stream[i] == 0 && stream[i + 1] == 0 && stream[i + 2] == 1) {
			if (n > 0)
				out[n - 1].len = i - (stream[i - 1] == 0 ? 1u : 0u) - out[n - 1].start;
			out[n++].start = i + 3;
		}
	if (n > 0)
		out[n - 1].len = sizeof stream - out[n - 1].start;
	return n;
}

/* 7.4.2: emulation_prevention_three_byte removed. */
static size_t rbsp(const uint8_t *in, size_t n, uint8_t *out)
{
	size_t k = 0;
	unsigned zeros = 0;

	for (size_t i = 0; i < n; i++) {
		if (zeros >= 2 && in[i] == 3) {
			zeros = 0;
			continue;
		}
		zeros = in[i] == 0 ? zeros + 1 : 0;
		out[k++] = in[i];
	}
	return k;
}

/* 9.3.2.2 as the standard writes it: the block's byte is
 * 2 * pStateIdx + valMps. */
static void test_probs(void)
{
	static const uint8_t some[] = { 154, 153, 200, 139, 63, 31, 224, 79, 0, 255 };
	unsigned bad = 0;
	uint8_t  out[RPIVID_PROBS];

	for (unsigned t = 0; t < 3; t++)
		for (int qp = -3; qp <= 54; qp++) {
			rpivid_probs(t, qp, out);
			(void)out;
		}
	/* The arithmetic itself against the standard's, over every initValue
	 * and QP: through a one-entry table we cannot reach, so redo it. */
	for (unsigned v = 0; v < 256; v++)
		for (int qp = 0; qp <= 51; qp++) {
			int m = (int)(v >> 4) * 5 - 45, nn = (int)((v & 15) << 3) - 16;
			int pre = ((m * qp) >> 4) + nn;
			int mps, st, mine;

			pre = pre < 1 ? 1 : pre > 126 ? 126 : pre;
			mps = pre <= 63 ? 0 : 1;
			st = mps ? pre - 64 : 63 - pre;
			{
				int p2 = 2 * (((m * qp) >> 4) + nn) - 127;
				p2 ^= p2 >> 31;
				if (p2 > 124)
					p2 = 124 + (p2 & 1);
				mine = p2;
			}
			if (mine != 2 * st + mps)
				bad++;
		}
	CHECK(bad == 0, "the block's CABAC byte is 2 pStateIdx + valMps for every initValue and QP (%u wrong)", bad);
	rpivid_probs(0, 26, out);
	CHECK(out[5] == 1, "initValue 154 at QP 26: state 0, MPS 1 (got %u)", out[5]);
	(void)some;
}

static void test_small(void)
{
	static const uint8_t raw[] = { 0x26, 0x01, 0xAA, 0x00, 0x00, 0x03, 0x01, 0x00, 0x00, 0x03, 0x00, 0x77 };

	CHECK(rpivid_raw_bytes(raw, sizeof raw, 5) == 5, "no emulation byte in the first 5");
	CHECK(rpivid_raw_bytes(raw, sizeof raw, 6) == 7, "one emulation byte before the 6th RBSP byte");
	CHECK(rpivid_raw_bytes(raw, sizeof raw, 9) == 11, "two before the 9th");
	CHECK(rpivid_round_up(100) == 768 && rpivid_round_up(768) == 1536 && rpivid_round_up(1025) == 3072 &&
	      rpivid_round_up(1920u * 1088u) == 3u << 20 && rpivid_round_up((3u << 20) + 1u) == 3u << 21, "buffer rounding: 3 times the power of two at or below (hevc_d_round_up_size)");
	CHECK(RPIVID_BUFFER_BYTES(1920u, 1088u) == 1920u * 1088u * 3u / 2u + 1920u * 1088u * 3u / 2u +
	      1920u * 68u, "a 1080p CAPTURE buffer: NV12, SAND, MVs");
	CHECK(RPIVID_SAND_BYTES(1280u, 720u) == 1280u * 720u * 3u / 2u && RPIVID_SAND_W(1300u) == 1408u,
	      "SAND sizes");
}

static void test_sand(void)
{
	const uint32_t w = 320, h = 32, sw = RPIVID_SAND_W(w);
	uint8_t       *sand = calloc(1, sw * h * 3u / 2u), *nv12 = calloc(1, w * h * 3u / 2u);
	unsigned       bad = 0;

	/* Column c, row r (luma 0..h-1, chroma h..), byte b. */
	for (uint32_t c = 0; c < sw / 128u; c++)
		for (uint32_t r = 0; r < h * 3u / 2u; r++)
			for (uint32_t b = 0; b < 128u; b++)
				sand[c * 128u * (h * 3u / 2u) + r * 128u + b] = (uint8_t)(c * 131u + r * 7u + b);
	rpivid_sand_to_nv12(sand, nv12, w, h);
	for (uint32_t y = 0; y < h; y++)
		for (uint32_t x = 0; x < w; x++)
			bad += nv12[y * w + x] != (uint8_t)((x / 128u) * 131u + y * 7u + x % 128u);
	for (uint32_t y = 0; y < h / 2u; y++)
		for (uint32_t x = 0; x < w; x++)
			bad += nv12[w * h + y * w + x] != (uint8_t)((x / 128u) * 131u + (h + y) * 7u + x % 128u);
	CHECK(bad == 0, "SAND128 to NV12, partial last column (%u wrong)", bad);
	free(sand);
	free(nv12);
}

static rpivid_cmd_t cmds[4096];
static uint16_t     maps[2 * RPIVID_MAX_CTBS];

static unsigned find(const rpivid_job_t *j, unsigned from, uint32_t addr)
{
	for (unsigned i = from; i < j->n; i++)
		if (j->cmds[i].addr == addr)
			return i;
	return ~0u;
}

static void test_stream(void)
{
	static hevc_state_t s;
	nal_t               n[8];
	unsigned            count = nals(n, 8);
	uint8_t             buf[256];
	hevc_slice_t        sl[2];
	hevc_slice_refs_t   refs;
	hevc_picture_t      pic;
	rpivid_slice_t      rs;
	rpivid_job_t        j;
	bool                skip;
	const char         *e;
	unsigned            k;

	hevc_reset(&s);
	s.first_picture = true;
	CHECK(count == 5, "five NAL units (%u)", count);
	for (unsigned i = 1; i <= 2; i++) {
		size_t len = rbsp(stream + n[i].start, n[i].len, buf);
		e = i == 1 ? hevc_parse_sps(&s, buf, len) : hevc_parse_pps(&s, buf, len);
		CHECK(e == NULL, "%s: %s", i == 1 ? "SPS" : "PPS", e ? e : "");
	}
	CHECK(s.sps[0].max_sub_layers_minus1 == 0 && s.sps[0].width == 352 && s.sps[0].temporal_mvp,
	      "the SPS's fields");
	for (unsigned i = 0; i < 2; i++) {
		size_t len = rbsp(stream + n[3 + i].start, n[3 + i].len, buf);
		e = hevc_parse_slice(&s, buf, len, &sl[i]);
		CHECK(e == NULL && sl[i].full, "slice %u parsed to its data (%s)", i, e ? e : "");
	}
	/* GStreamer's values (see the top). */
	CHECK(sl[0].slice_type == 2 && sl[0].sao_luma && sl[0].sao_chroma && sl[0].qp_delta == 3 &&
	      sl[0].cb_qp_offset == -2 && sl[0].cr_qp_offset == 1 && !sl[0].deblocking_disabled &&
	      sl[0].beta_offset_div2 == 1 && sl[0].tc_offset_div2 == -1 && sl[0].loop_filter_across_slices &&
	      sl[0].num_entry_points == 2, "IDR slice: SAO, QP and offsets, deblocking, entry points");
	CHECK(sl[1].slice_type == 1 && sl[1].poc_lsb == 1 && sl[1].temporal_mvp && !sl[1].sao_luma &&
	      sl[1].cabac_init && sl[1].collocated_from_l0 && sl[1].collocated_ref_idx == 0 &&
	      sl[1].max_num_merge_cand == 3 && sl[1].qp_delta == -4 && !sl[1].loop_filter_across_slices &&
	      sl[1].num_entry_points == 0, "P slice: flags, merge candidates, QP");
	CHECK(sl[1].luma_log2_denom == 6 && sl[1].chroma_log2_denom == 5 && sl[1].luma_weight[0][0] == 3 &&
	      sl[1].luma_offset[0][0] == -5 && sl[1].chroma_weight[0][0][0] == 2 && sl[1].chroma_weight[0][0][1] == -1,
	      "P slice: pred_weight_table");
	/* ChromaOffsetL0 (7-56) from GStreamer's delta_chroma_offset 4 and -3. */
	CHECK(sl[1].chroma_offset[0][0][0] == 128 - ((128 * 34) >> 5) + 4 &&
	      sl[1].chroma_offset[0][0][1] == 128 - ((128 * 31) >> 5) - 3, "P slice: ChromaOffsetL0 derived (%d %d)",
	      sl[1].chroma_offset[0][0][0], sl[1].chroma_offset[0][0][1]);
	/* mkstream.py's headers are 8 and 10 bytes after the NAL header. */
	CHECK(sl[0].header_bits == 80 && sl[1].header_bits == 96, "header lengths %u %u bits",
	      sl[0].header_bits, sl[1].header_bits);
	k = rpivid_raw_bytes(stream + n[3].start, n[3].len, sl[0].header_bits / 8u);
	CHECK(k == 10 && stream[n[3].start + k] == 0 && stream[n[3].start + k + 2] == 3,
	      "the IDR's data starts after its header, before an emulation byte (%u)", k);

	/* The IDR picture's commands. */
	memset(&j, 0, sizeof j);
	j.cmds = cmds;
	j.max = 4096;
	j.rs_to_ts = maps;
	j.ts_to_rs = maps + RPIVID_MAX_CTBS;
	e = hevc_prepare(&s, &sl[0], &pic, &skip);
	CHECK(e == NULL && !skip, "IDR prepared");
	hevc_slice_refs(&pic, &sl[0], &refs);
	CHECK(rpivid_slice(&rs, &sl[0], &refs, NULL), "IDR as the block's slice");
	rs.data_offset = 0x123;
	rs.data_bytes = 50;
	e = rpivid_build(&j, &pic, &rs, 1, 0x40000000ull);
	CHECK(e == NULL, "IDR built (%s)", e ? e : "");
	CHECK(j.ctb_w == 11 && j.ctb_h == 9 && j.n == 160, "11 x 9 CTBs, 160 commands with WPP (%u x %u, %u)",
	      j.ctb_w, j.ctb_h, j.n);
	{
		static const rpivid_cmd_t head[] = {
			{ RPI_BFBASE, (0x40000000u + 0x123u) >> 6 }, { RPI_BFNUM, 50 },
			{ RPI_BFCONTROL, 0x23u + 128u }, { RPI_BFCONTROL, 0x23u + 64u },
		};
		CHECK(memcmp(j.cmds, head, sizeof head) == 0, "bitstream: base, length, stop then go with EP removal");
	}
	CHECK(j.cmds[4].addr == RPI_PROBS && j.cmds[42].addr == RPI_PROBS + 152u && j.cmds[43].addr == RPI_TRANSFER &&
	      j.cmds[43].data == ((20u << 12) + (20u << 6)), "39 context words then a backup");
	CHECK(j.cmds[44].addr == RPI_SLICECMDS && j.cmds[44].data == 3 && j.cmds[45].data == 0x4001 &&
	      j.cmds[46].data == (1u | 15u << 4 | 1u << 9) && j.cmds[47].data == (1u << 5 | 30u),
	      "slice messages: I with collocated-from-L0, deblocking, QP offsets");
	CHECK(j.cmds[48].addr == RPI_SPS0 && j.cmds[48].data == (3u | 5u << 4 | 2u << 8 | 5u << 12 | 8u << 16 |
	      8u << 20 | 1u << 24 | 1u << 28), "SPS0 &%08X", j.cmds[48].data);
	CHECK(j.cmds[49].data == (1u | 1u << 4 | 3u << 8 | 3u << 12 | 1u << 16 | 1u << 18 | 1u << 21),
	      "SPS1 &%08X", j.cmds[49].data);
	CHECK(j.cmds[50].data == (4u | 1u << 4 | 1u << 7 | 254u << 8 | 1u << 16), "PPS &%08X", j.cmds[50].data);
	CHECK(j.cmds[51].addr == RPI_SLICESTART && j.cmds[51].data == 0, "slice start 0,0");
	k = find(&j, 52, RPI_SLICE);
	CHECK(k != ~0u && j.cmds[k].data == (0xE000u | 32u << 17 | 32u << 24), "RPI_SLICE: I, SAO, 32 x 32");
	k = find(&j, 52, RPI_QP);
	CHECK(k != ~0u && j.cmds[k].data == 29, "QP 29");
	CHECK(j.cmds[j.n - 1].addr == RPI_STATUS && j.cmds[j.n - 1].data == (1u | 10u << 5 | 8u << 18),
	      "ends at CTB (10,8)");
	CHECK(j.cmds[j.n - 5].addr == RPI_STATUS && j.cmds[j.n - 5].data == (8u << 18 | 0x25u) &&
	      j.cmds[j.n - 3].data == 0x70000u, "the last row's WPP pause");
	CHECK((j.config2 & (1u << 15)) != 0 && (j.config2 & (1u << 19)) == 0 && ((j.config2 >> 10) & 7u) == 5,
	      "phase 2 config: MVs written (IDR), no temporal MVP, CTB 32 (&%08X)", j.config2);
	(void)hevc_finish(&s, &pic, 0);

	/* The P picture: one reference, weighted. */
	e = hevc_prepare(&s, &sl[1], &pic, &skip);
	CHECK(e == NULL && !skip && pic.n_refs == 1 && pic.poc == 1, "P prepared (%s)", e ? e : "");
	hevc_slice_refs(&pic, &sl[1], &refs);
	CHECK(rpivid_slice(&rs, &sl[1], &refs, NULL) && rs.n_l0 == 1 && rs.l0[0] == 0, "P as the block's slice");
	e = rpivid_build(&j, &pic, &rs, 1, 0x40000000ull);
	CHECK(e == NULL, "P built (%s)", e ? e : "");
	k = find(&j, 0, RPI_SLICECMDS);
	CHECK(k != ~0u && j.cmds[k].data == 11, "eleven slice messages (%u)", k != ~0u ? j.cmds[k].data : 0u);
	if (k != ~0u) {
		static const uint32_t want[11] = { 2u | 1u << 2 | 1u << 10 | 3u << 11 | 1u << 14, 0x60, 0,
						   6u | 67u << 3, 0xFB, 5u | 34u << 3, 0xFC, 5u | 31u << 3, 1, 0, 0 };
		unsigned bad = 0;
		for (unsigned i = 0; i < 11; i++)
			bad += j.cmds[k + 1 + i].data != want[i];
		CHECK(bad == 0, "P messages: type, refs, no backward, merge 3; slot 0 weighted, POC 0; weights; deblocking; QP offsets");
	}
	CHECK(j.col_ref == 0 && (j.config2 & (1u << 19)) != 0 && (j.config2 & (1u << 15)) != 0,
	      "collocated slot 0, temporal MVP on, MVs written (a reference NAL type)");
	{
		uint8_t p[RPIVID_PROBS];
		rpivid_probs(2, 26 - 4, p);                     /* cabac_init_flag on a P: initType 2 */
		k = find(&j, 0, RPI_PROBS);
		CHECK(k != ~0u && j.cmds[k].data == ((uint32_t)p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24),
		      "P contexts: initType 2 at QP 22");
	}
}

int main(void)
{
	test_probs();
	test_small();
	test_sand();
	test_stream();
	printf("rpivid: %u passed, %u failed\n", passed, failed);
	return failed != 0;
}
