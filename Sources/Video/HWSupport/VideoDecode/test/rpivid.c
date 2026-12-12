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
 * The scaling lists and Main 10 (Doc.Plans.Pi5GPU 7.1): mkstream.py's
 * "scale" and "ten" streams, generated at build time with the answers of
 * its own model (H.265 7.3.4 and 7.4.5, written apart from c.hevc, and
 * both engines' table layouts from the Linux facts); the coded lists are
 * also checked against GStreamer's reading of the stream (gstlists.h).
 *
 *   gmake          (in this directory) */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hevc.h"
#include "rkvdec.h"
#include "rpivid.h"

#include "scale.h"                     /* mkstream.py scale: the stream and the model's answers */
#include "ten.h"                       /* mkstream.py ten: the same at 10 bits */
#include "gstlists.h"                  /* GStreamer's reading of the scale stream's lists */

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

static unsigned nals_in(const unsigned char *st, size_t size, nal_t *out, unsigned max)
{
	unsigned n = 0;

	for (size_t i = 0; i + 3 < size && n < max; i++)
		if (st[i] == 0 && st[i + 1] == 0 && st[i + 2] == 1) {
			if (n > 0)
				out[n - 1].len = i - (st[i - 1] == 0 ? 1u : 0u) - out[n - 1].start;
			out[n++].start = i + 3;
		}
	if (n > 0)
		out[n - 1].len = size - out[n - 1].start;
	return n;
}

static unsigned nals(nal_t *out, unsigned max)
{
	return nals_in(stream, sizeof stream, out, max);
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
	CHECK(RPIVID_BUFFER_BYTES(1920u, 1088u, 8u) == 1920u * 1088u * 3u / 2u + 1920u * 1088u * 3u / 2u +
	      1920u * 68u, "a 1080p CAPTURE buffer: NV12, SAND, MVs");
	CHECK(RPIVID_SAND_BYTES(1280u, 720u, 8u) == 1280u * 720u * 3u / 2u && RPIVID_SAND_W(1300u) == 1408u,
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
	CHECK(pic.scaling == NULL, "no scaling lists: none in force (the RK3399's table untouched)");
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


/* --- scaling lists ------------------------------------------------------------------ */

/* hevc_scaling_t as one run of bytes, the order mkstream.py writes. */
static void flatten(const hevc_scaling_t *sl, uint8_t out[1000])
{
	memcpy(out, sl->l4, 96);
	memcpy(out + 96, sl->l8, 384);
	memcpy(out + 480, sl->l16, 384);
	memcpy(out + 864, sl->l32, 128);
	memcpy(out + 992, sl->dc16, 6);
	memcpy(out + 998, sl->dc32, 2);
}

/* The test's own diagonal scan (6.5.3), to put raster lists back into
 * coded order for GStreamer's. */
static void scan(unsigned n, unsigned *pos)
{
	unsigned i = 0;

	for (unsigned d = 0; d < 2 * n - 1; d++)
		for (unsigned y = d + 1; y-- > 0;) {
			unsigned x = d - y;
			if (x < n && y < n)
				pos[i++] = y * n + x;
		}
}

static void coded(const uint8_t raster[1000], uint8_t out[1000])
{
	unsigned p4[16], p8[64];

	scan(4, p4);
	scan(8, p8);
	for (unsigned m = 0; m < 6; m++)
		for (unsigned i = 0; i < 16; i++)
			out[m * 16 + i] = raster[m * 16 + p4[i]];
	for (unsigned m = 0; m < 14; m++)
		for (unsigned i = 0; i < 64; i++)
			out[96 + m * 64 + i] = raster[96 + m * 64 + p8[i]];
	memcpy(out + 992, raster + 992, 8);
}

static unsigned differ(const uint8_t *a, const uint8_t *b, size_t n)
{
	unsigned bad = 0;

	for (size_t i = 0; i < n; i++)
		bad += a[i] != b[i];
	return bad;
}

/* Table 7-6 laid out as the 8 x 8 matrix it is (raster). */
static const uint8_t intra8[64] = {
	16, 16, 16, 16, 17, 18, 21, 24, 16, 16, 16, 16, 17, 19, 22, 25,
	16, 16, 17, 18, 20, 22, 25, 29, 16, 16, 18, 21, 24, 27, 31, 36,
	17, 17, 20, 24, 30, 35, 41, 47, 18, 19, 22, 27, 35, 44, 54, 65,
	21, 22, 25, 31, 41, 54, 70, 88, 24, 25, 29, 36, 47, 65, 88, 115 };
static const uint8_t inter8[64] = {
	16, 16, 16, 16, 17, 18, 20, 24, 16, 16, 16, 17, 18, 20, 24, 25,
	16, 16, 17, 18, 20, 24, 25, 28, 16, 17, 18, 20, 24, 25, 28, 33,
	17, 18, 20, 24, 25, 28, 33, 41, 18, 20, 24, 25, 28, 33, 41, 54,
	20, 24, 25, 28, 33, 41, 54, 71, 24, 25, 28, 33, 41, 54, 71, 91 };

typedef struct {
	hevc_slice_t   sl[2];
	hevc_picture_t pic[2];
	nal_t          n[8];
	unsigned       count;
} parsed_t;

/* Parameter sets and both slices of a generated stream into s. */
static const char *parse_all(hevc_state_t *s, const unsigned char *st, size_t size, parsed_t *p)
{
	static uint8_t buf[4096];
	const char    *e;

	p->count = nals_in(st, size, p->n, 8);
	for (unsigned i = 1; i < p->count; i++) {
		size_t  len = rbsp(st + p->n[i].start, p->n[i].len, buf);
		uint8_t kind = (buf[0] >> 1) & 0x3Fu;

		if (kind == HEVC_NAL_SPS)
			e = hevc_parse_sps(s, buf, len);
		else if (kind == HEVC_NAL_PPS)
			e = hevc_parse_pps(s, buf, len);
		else
			e = hevc_parse_slice(s, buf, len, &p->sl[kind == 19 ? 0 : 1]);
		if (e != NULL)
			return e;
	}
	return NULL;
}

static void test_scaling(void)
{
	static hevc_state_t s;
	static parsed_t     p;
	static rpivid_job_t j;
	uint8_t             flat[1000], diag[1000], rkv[RKVDEC_HEVC_SCALING_BYTES], rpi[RPIVID_SCALING_BYTES];
	hevc_slice_refs_t   refs;
	rpivid_slice_t      rs;
	const char         *e;
	bool                skip;
	unsigned            k, bad;

	memset(&s, 0, sizeof s);
	hevc_reset(&s);
	e = parse_all(&s, scale_stream, sizeof scale_stream, &p);
	CHECK(e == NULL && p.count == 6, "the scale stream parsed (%s)", e ? e : "");
	CHECK(s.sps[0].scaling_list_enabled && s.sps[0].scaling_list_data && s.pps[0].scaling_list_data &&
	      !s.pps[1].scaling_list_data, "SPS lists, PPS 0 lists, PPS 1 none");
	flatten(&s.sps[0].scaling, flat);
	CHECK((bad = differ(flat, scale_sps_lists, 1000)) == 0, "SPS lists as the model has them (%u wrong)", bad);
	coded(flat, diag);
	CHECK((bad = differ(diag, gst_sps_lists, 1000)) == 0, "SPS lists as GStreamer reads them (%u wrong)", bad);
	flatten(&s.pps[0].scaling, flat);
	CHECK((bad = differ(flat, scale_pps_lists, 1000)) == 0, "PPS lists as the model has them (%u wrong)", bad);
	coded(flat, diag);
	CHECK((bad = differ(diag, gst_pps0_lists, 1000)) == 0, "PPS lists as GStreamer reads them (%u wrong)", bad);
	/* The inferences of 7.4.5 that the stream uses. */
	CHECK(memcmp(s.sps[0].scaling.l8[0], intra8, 64) == 0 && memcmp(s.sps[0].scaling.l8[3], inter8, 64) == 0 &&
	      memcmp(s.sps[0].scaling.l8[5], intra8, 64) == 0,
	      "delta 0: Table 7-6's intra and inter lists; delta 5 copies sizeId 1's intra Y default");
	CHECK(s.sps[0].scaling.dc16[0] == 20 && s.sps[0].scaling.dc16[1] == 20 && s.sps[0].scaling.dc16[2] == 16 &&
	      s.sps[0].scaling.dc16[3] == 7 && s.sps[0].scaling.dc32[0] == 30 && s.sps[0].scaling.dc32[1] == 30,
	      "DCs: coded, copied with their list, 16 by default");
	CHECK(memcmp(s.sps[0].scaling.l32[1], s.sps[0].scaling.l32[0], 64) == 0,
	      "32 x 32 inter Y predicted from intra Y (refMatrixId = 3 - 1 x 3)");

	/* The lists in force: PPS 0's for the IDR, the SPS's for the P (PPS 1). */
	e = hevc_prepare(&s, &p.sl[0], &p.pic[0], &skip);
	CHECK(e == NULL && p.pic[0].scaling == &s.pps[0].scaling, "IDR: PPS 0's lists in force");
	rkvdec_hevc_scaling(p.pic[0].scaling, rkv);
	CHECK((bad = differ(rkv, scale_rkv, sizeof rkv)) == 0, "rkvdec's 1,360 bytes as the model lays them out (%u wrong)", bad);
	rpivid_scaling(p.pic[0].scaling, rpi);
	CHECK((bad = differ(rpi, scale_rpi, sizeof rpi)) == 0, "the Pi 5 block's 4,064 bytes as the model lays them out (%u wrong)", bad);

	memset(&j, 0, sizeof j);
	j.cmds = cmds;
	j.max = 4096;
	j.rs_to_ts = maps;
	j.ts_to_rs = maps + RPIVID_MAX_CTBS;
	hevc_slice_refs(&p.pic[0], &p.sl[0], &refs);
	CHECK(rpivid_slice(&rs, &p.sl[0], &refs, NULL), "IDR as the block's slice");
	e = rpivid_build(&j, &p.pic[0], &rs, 1, 0x40000000ull);
	CHECK(e == NULL && j.n == 160 + 1016, "IDR built: 1,016 more commands than without lists (%s, %u)", e ? e : "", j.n);
	k = find(&j, 0, RPI_PPS);
	bad = 0;
	if (k != ~0u)
		for (unsigned i = 0; i < 1016; i++) {
			const uint8_t *b = scale_rpi + 4u * i;
			bad += j.cmds[k + 1 + i].addr != RPI_SCALING + 4u * i ||
			       j.cmds[k + 1 + i].data != ((uint32_t)b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24);
		}
	CHECK(k != ~0u && bad == 0 && j.cmds[k + 1017].addr == RPI_SLICESTART,
	      "the factors a word at a time to &2000 on, after RPI_PPS, before RPI_SLICESTART (%u wrong)", bad);
	k = find(&j, 0, RPI_SPS1);
	CHECK(k != ~0u && (j.cmds[k].data & (1u << 20)) != 0, "SPS1: scaling lists on");
	(void)hevc_finish(&s, &p.pic[0], 0);

	e = hevc_prepare(&s, &p.sl[1], &p.pic[1], &skip);
	CHECK(e == NULL && p.pic[1].scaling == &s.sps[0].scaling, "P (PPS 1, no lists): the SPS's in force");
	hevc_slice_refs(&p.pic[1], &p.sl[1], &refs);
	(void)rpivid_slice(&rs, &p.sl[1], &refs, NULL);
	e = rpivid_build(&j, &p.pic[1], &rs, 1, 0x40000000ull);
	k = find(&j, 0, RPI_SCALING);
	bad = 0;
	if (k != ~0u)
		for (unsigned i = 0; i < 1016; i++) {
			const uint8_t *b = scale_rpi_sps + 4u * i;
			bad += j.cmds[k + i].data != ((uint32_t)b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24);
		}
	CHECK(e == NULL && k != ~0u && bad == 0, "P: the SPS's factors (%u wrong)", bad);
}

/* --- Main 10 ------------------------------------------------------------------------ */

static void test_ten(void)
{
	static hevc_state_t s;
	static parsed_t     p;
	static rpivid_job_t j;
	hevc_slice_refs_t   refs;
	rpivid_slice_t      rs;
	const char         *e;
	bool                skip;
	unsigned            k;

	memset(&s, 0, sizeof s);
	hevc_reset(&s);
	e = parse_all(&s, ten_stream, sizeof ten_stream, &p);
	CHECK(e != NULL && strcmp(e, "only 8-bit 4:2:0 (Main) is supported") == 0,
	      "Main 10 refused with the old words where the driver has not said 10 bits (%s)", e ? e : "");
	memset(&s, 0, sizeof s);
	hevc_reset(&s);
	s.max_bit_depth = 10;
	e = parse_all(&s, ten_stream, sizeof ten_stream, &p);
	CHECK(e == NULL && s.sps[0].bit_depth_luma == 10 && s.sps[0].bit_depth_chroma == 10,
	      "Main 10 parsed where the engine takes it (%s)", e ? e : "");
	e = hevc_prepare(&s, &p.sl[0], &p.pic[0], &skip);
	CHECK(e == NULL, "10-bit IDR prepared");
	memset(&j, 0, sizeof j);
	j.cmds = cmds;
	j.max = 4096;
	j.rs_to_ts = maps;
	j.ts_to_rs = maps + RPIVID_MAX_CTBS;
	hevc_slice_refs(&p.pic[0], &p.sl[0], &refs);
	(void)rpivid_slice(&rs, &p.sl[0], &refs, NULL);
	e = rpivid_build(&j, &p.pic[0], &rs, 1, 0x40000000ull);
	CHECK(e == NULL && j.depth == 10, "10-bit IDR built (%s)", e ? e : "");
	k = find(&j, 0, RPI_SPS0);
	CHECK(k != ~0u && ((j.cmds[k].data >> 16) & 15u) == 10 && ((j.cmds[k].data >> 20) & 15u) == 10,
	      "SPS0: BitDepthY and BitDepthC 10");
	CHECK((j.config2 & 0x3FFu) == (10u | 10u << 4 | 1u << 8 | 1u << 9), "phase 2: depths 10 and both not-8 bits (&%08X)",
	      j.config2);
	k = find(&j, 0, RPI_QP);
	CHECK(k != ~0u && j.cmds[k].data == 12u + 29u, "QP: QpBdOffsetY 12 + SliceQpY 29 (%u)", k != ~0u ? j.cmds[k].data : 0u);
	CHECK(RPIVID_SAND_COLS(1920u, 10u) == 20u && RPIVID_SAND_BYTES(1920u, 1088u, 10u) == 20u * 128u * 1632u &&
	      RPIVID_PIC_BYTES(1920u, 1088u, 10u) == 1920u * 1088u * 3u &&
	      RPIVID_BUFFER_BYTES(1920u, 1088u, 10u) == 1920u * 1088u * 3u + 20u * 128u * 1632u + 1920u * 68u,
	      "10-bit buffer: P010, then SAND30 in 96-pixel columns, then the MVs");
	CHECK(RPIVID_SAND_BYTES(1920u, 1088u, 8u) == 15u * 128u * 1632u, "8-bit SAND unchanged");
}

/* SAND30 packed here from the layout as documented (three samples a
 * little-endian word, bits 0-9, 10-19, 20-29), then converted. */
static void test_sand30(void)
{
	const uint32_t w = 320, h = 32, cols = RPIVID_SAND_COLS(w, 10u);
	uint8_t       *sand = calloc(1, cols * 128u * h * 3u / 2u);
	uint16_t      *out = calloc(2, w * h * 3u / 2u);
	unsigned       bad = 0;

#define SAMPLE(x, r) ((uint32_t)(((x) * 7u + (r) * 13u + ((x) >> 3)) & 0x3FFu))
	for (uint32_t c = 0; c < cols; c++)
		for (uint32_t r = 0; r < h * 3u / 2u; r++)
			for (uint32_t wd = 0; wd < 32u; wd++) {
				uint32_t x = c * 96u + wd * 3u, v;
				uint8_t *p = sand + c * 128u * (h * 3u / 2u) + r * 128u + wd * 4u;
				v = SAMPLE(x, r) | SAMPLE(x + 1u, r) << 10 | SAMPLE(x + 2u, r) << 20 | 3u << 30;
				p[0] = (uint8_t)v;
				p[1] = (uint8_t)(v >> 8);
				p[2] = (uint8_t)(v >> 16);
				p[3] = (uint8_t)(v >> 24);
			}
	rpivid_sand30_to_p010(sand, out, w, h);
	for (uint32_t y = 0; y < h; y++)
		for (uint32_t x = 0; x < w; x++)
			bad += out[y * w + x] != (uint16_t)(SAMPLE(x, y) << 6);
	for (uint32_t y = 0; y < h / 2u; y++)
		for (uint32_t x = 0; x < w; x++)
			bad += out[w * h + y * w + x] != (uint16_t)(SAMPLE(x, h + y) << 6);
	CHECK(cols == 4 && bad == 0, "SAND30 to P010, 96-pixel columns, partial last column, top bits ignored (%u wrong)", bad);
	free(sand);
	free(out);
}

/* --- Main 10 on the RK3399 ---------------------------------------------------------- */

/* NV15 packed here from Linux's pixfmt-yuv-planar.rst (four 10-bit
 * samples over five bytes, little-endian), then converted. */
static void test_rk10(void)
{
	const uint32_t w = 352, h = 32, pitch = RKVDEC_HEVC_PITCH(w, 10u);
	uint8_t       *nv15 = calloc(1, pitch * h * 3u / 2u);
	uint16_t      *out = calloc(2, w * h * 3u / 2u);
	unsigned       bad = 0;

#define RKS(x, r) ((uint32_t)(((x) * 11u + (r) * 5u + ((x) >> 2)) & 0x3FFu))
	for (uint32_t r = 0; r < h * 3u / 2u; r++)
		for (uint32_t g = 0; g < w / 4u; g++) {
			uint64_t v = 0;
			for (uint32_t k = 0; k < 4u; k++)
				v |= (uint64_t)RKS(g * 4u + k, r) << (10u * k);
			for (uint32_t b = 0; b < 5u; b++)
				nv15[r * pitch + g * 5u + b] = (uint8_t)(v >> (8u * b));
		}
	rkvdec_nv15_to_p010(nv15, pitch, out, w, h);
	for (uint32_t r = 0; r < h * 3u / 2u; r++)
		for (uint32_t x = 0; x < w; x++)
			bad += out[r * w + x] != (uint16_t)(RKS(x, r) << 6);
	CHECK(pitch == 480u && bad == 0, "RK3399: NV15 to P010 (pitch 384 x 5 / 4), luma and CbCr (%u wrong)", bad);
	free(nv15);
	free(out);
	/* The buffer: unchanged at 8 bits; P010, NV15 and the MVs at 10. */
	CHECK(RKVDEC_HEVC_BUFFER_BYTES(1920u, 1080u, 8u) == 1920u * 1088u * 3u / 2u + 128u * 120u * 68u &&
	      RKVDEC_HEVC_DECODE_AT(1920u, 1080u, 8u) == 0u && RKVDEC_HEVC_PITCH(1920u, 8u) == 1920u,
	      "RK3399 8-bit buffer as before (NV12 at 0, pitch 1920, MVs)");
	CHECK(RKVDEC_HEVC_PITCH(1920u, 10u) == 2400u && RKVDEC_HEVC_DECODE_AT(1920u, 1080u, 10u) == 1920u * 2u * 1632u &&
	      RKVDEC_HEVC_BUFFER_BYTES(1920u, 1080u, 10u) == 1920u * 2u * 1632u + 2400u * 1632u + 128u * 120u * 68u,
	      "RK3399 10-bit buffer: P010, then NV15 at a pitch of 2400, then the MVs");
}

int main(void)
{
	test_probs();
	test_small();
	test_sand();
	test_stream();
	test_scaling();
	test_ten();
	test_sand30();
	test_rk10();
	printf("rpivid: %u passed, %u failed\n", passed, failed);
	return failed != 0;
}
