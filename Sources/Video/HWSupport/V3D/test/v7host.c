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

/* v7host.c: the V3D 7.1 backend's pure parts on the build machine
 * (Doc.Plans.Pi5GPU 7.1): c.v7enc's page table entries and job steps against
 * a recording model of the registers, in the order Linux's v3d driver
 * writes them (v3d_sched.c, v3d_gem.c), and h.v3d_drm's layouts against the
 * host's own <drm/v3d_drm.h> (v7uapi.c), which is what Mesa is built with.
 *
 *   gmake hosttest   (in this directory) */

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "v3d7.h"
#include "v3d_drm.h"

static unsigned passed, failed;

#define CHECK(c, ...) do {                                        \
	if (c) passed++;                                          \
	else { failed++; printf("FAILED: " __VA_ARGS__); printf("\n"); } \
} while (0)

/* --- the recording model ------------------------------------------------------- */

typedef struct { unsigned block; uint32_t off, value; } write_t;

static write_t  log_w[256];
static unsigned n_w;
static uint32_t l2tcactl;            /* what L2TCACTL reads back */
static unsigned l2t_reads_busy;      /* reads that still say busy */

static uint32_t m_rd(void *ctx, unsigned block, uint32_t off)
{
	(void)ctx;
	if (block == V7_BLOCK_CORE && off == V7_CTL_L2TCACTL) {
		if (l2t_reads_busy > 0) {
			l2t_reads_busy--;
			return l2tcactl;
		}
		return 0;
	}
	if (block == V7_BLOCK_CORE && off == V7_CLE_CT0CA)
		return 0x1111u;
	if (block == V7_BLOCK_CORE && off == V7_CLE_CT0RA)
		return 0x2222u;
	if (block == V7_BLOCK_CORE && off == V7_CSD_CURRENT_CFG4)
		return 0x3333u;
	return 0;
}

static void m_wr(void *ctx, unsigned block, uint32_t off, uint32_t v)
{
	(void)ctx;
	if (n_w < 256u)
		log_w[n_w++] = (write_t){ block, off, v };
	if (block == V7_BLOCK_CORE && off == V7_CTL_L2TCACTL) {
		l2tcactl = v;
		l2t_reads_busy = 3;
	}
}

static const v7_io_t model = { m_rd, m_wr, NULL };

static bool same(const write_t *want, unsigned n, const char *what)
{
	bool ok = n == n_w;

	for (unsigned i = 0; ok && i < n; i++)
		ok = want[i].block == log_w[i].block && want[i].off == log_w[i].off &&
		     want[i].value == log_w[i].value;
	if (!ok) {
		printf("%s: wrote %u registers, wanted %u\n", what, n_w, n);
		for (unsigned i = 0; i < n_w || i < n; i++)
			printf("  %2u  got %u:&%04X=&%08X  want %u:&%04X=&%08X\n", i,
			       i < n_w ? log_w[i].block : 9u, i < n_w ? (unsigned)log_w[i].off : 0u,
			       i < n_w ? (unsigned)log_w[i].value : 0u, i < n ? want[i].block : 9u,
			       i < n ? (unsigned)want[i].off : 0u, i < n ? (unsigned)want[i].value : 0u);
	}
	return ok;
}

#define H V7_BLOCK_HUB
#define C V7_BLOCK_CORE
#define INVAL { C, 0x30, 0x1 }, { C, 0x24, 0x0F0F0F0F }

/* --- the page table -------------------------------------------------------------- */

static void test_pte(void)
{
	uint32_t *pt = calloc(V7_PT_ENTRIES, 4);

	CHECK(v7_pte(0x12345000ull, true) == (0x12345u | (1u << 28) | (1u << 29)), "PTE bits");
	CHECK(v7_pte(0x400000000ull, false) == (0x400000u | (1u << 28)), "PTE above 4 GB, read only");
	CHECK(v7_pt_map(pt, 0x01000000u, 0x40000000ull, 8192, true) == 0, "map two pages");
	CHECK(pt[0x1000] == (0x40000u | 0x30000000u) && pt[0x1001] == (0x40001u | 0x30000000u) &&
	      pt[0x0FFF] == 0 && pt[0x1002] == 0, "the two entries, and none beside them");
	CHECK(pt[0] == 0, "GPU address 0 unmapped");
	CHECK(v7_pt_map(pt, 0, 0x40000000ull, 4096, true) == -EINVAL, "GPU address 0 refused");
	CHECK(v7_pt_map(pt, 0x1800u, 0x40000000ull, 4096, true) == -EINVAL, "unaligned VA refused");
	CHECK(v7_pt_map(pt, 0x2000u, 0x40000800ull, 4096, true) == -EINVAL, "unaligned PA refused");
	CHECK(v7_pt_map(pt, 0xFFFFF000u, 0x40000000ull, 8192, true) == -EINVAL, "past 4 GB refused");
	CHECK(v7_pt_map(pt, 0x2000u, 0xFFFFFF000ull, 8192, true) == -EINVAL, "past 64 GB refused");
	CHECK(v7_pt_map(pt, 0x2000u, 0xFFFFFF000ull, 4096, true) == 0 &&
	      pt[2] == (0xFFFFFFu | 0x30000000u), "the last page below 64 GB");
	/* A 384 MB pool at 16 MB, as c.v7mem maps it. */
	CHECK(v7_pt_map(pt, V7_VA_POOL, 0x100000000ull, 384u << 20, true) == 0 &&
	      pt[V7_VA_POOL >> 12] == (0x100000u | 0x30000000u) &&
	      pt[(V7_VA_POOL >> 12) + (384u << 8) - 1u] == ((0x100000u + (384u << 8) - 1u) | 0x30000000u) &&
	      pt[(V7_VA_POOL >> 12) + (384u << 8)] == 0, "a 384 MB pool, first and last entries");
	free(pt);
}

/* --- the job steps ------------------------------------------------------------------ */

static void test_cl(void)
{
	struct drm_v3d_submit_cl a = { 0 };
	v7_work_t                w;
	unsigned                 block;

	a.bcl_start = 0x01001000u;
	a.bcl_end = 0x01001400u;
	a.rcl_start = 0x01002000u;
	a.rcl_end = 0x01002200u;
	a.qma = 0x01010000u;
	a.qms = 0x8000u;
	a.qts = 0x01020000u;
	a.flags = DRM_V3D_SUBMIT_CL_FLUSH_CACHE;
	CHECK(v7_work_cl(&w, &a) == 0 && w.nsteps == 3 && w.steps[0] == V7_STEP_BIN &&
	      w.steps[1] == V7_STEP_RENDER && w.steps[2] == V7_STEP_CLEAN, "CL: bin, render, clean");

	n_w = 0;
	CHECK(v7_step_start(&model, &w, V7_STEP_BIN) == 0, "bin waits for its interrupt");
	{
		static const write_t want[] = {
			{ C, 0x30C, 0 }, INVAL,
			{ C, 0x170, 0x01010000u }, { C, 0x174, 0x8000u },
			{ C, 0x15C, 0x01020000u | 2u },
			{ C, 0x160, 0x01001000u }, { C, 0x168, 0x01001400u },
		};
		CHECK(same(want, sizeof want / sizeof want[0], "bin"), "bin's writes, in Linux's order");
	}
	n_w = 0;
	CHECK(v7_step_start(&model, &w, V7_STEP_RENDER) == 0, "render waits for its interrupt");
	{
		static const write_t want[] = { INVAL, { C, 0x164, 0x01002000u }, { C, 0x16C, 0x01002200u } };
		CHECK(same(want, 4, "render"), "render's writes");
	}
	n_w = 0;
	CHECK(v7_step_start(&model, &w, V7_STEP_CLEAN) == 1, "the clean finishes at once");
	{
		static const write_t want[] = { { C, 0x30, 1u << 8 }, { C, 0x30, 1u | (2u << 1) } };
		CHECK(same(want, 2, "clean"), "clean's writes (TMUWCF, then L2TFLS with FLM clean)");
	}
	CHECK(v7_step_irq(V7_STEP_BIN, &block) == (1u << 1) && block == C, "bin ends on FLDONE");
	CHECK(v7_step_irq(V7_STEP_RENDER, &block) == 1u && block == C, "render ends on FRDONE");
	CHECK(v7_step_irq(V7_STEP_CSD, &block) == (1u << 6) && block == C, "CSD ends on CSDDONE (7.1)");
	CHECK(v7_step_irq(V7_STEP_TFU, &block) == (1u << 1) && block == H, "TFU ends on the hub's TFUC");
	CHECK(v7_step_irq(V7_STEP_CLEAN, &block) == 0, "the clean has no interrupt");
	{
		uint32_t pa, pb;

		v7_step_progress(&model, V7_STEP_BIN, &pa, &pb);
		CHECK(pa == 0x1111u && pb == 0x2222u, "bin's progress: CT0CA and CT0RA");
		v7_step_progress(&model, V7_STEP_CSD, &pa, &pb);
		CHECK(pa == 0x3333u && pb == 0, "CSD's progress: CURRENT_CFG4");
	}

	/* No binning, no qma or qts, no flush. */
	a.bcl_end = a.bcl_start;
	a.qma = a.qts = 0;
	a.flags = 0;
	CHECK(v7_work_cl(&w, &a) == 0 && w.nsteps == 1 && w.steps[0] == V7_STEP_RENDER,
	      "CL with an empty BCL: render only");
	a.bcl_end = a.bcl_start + 0x100u;
	CHECK(v7_work_cl(&w, &a) == 0 && w.nsteps == 2, "CL: bin and render");
	n_w = 0;
	(void)v7_step_start(&model, &w, V7_STEP_BIN);
	{
		static const write_t want[] = { { C, 0x30C, 0 }, INVAL, { C, 0x160, 0x01001000u },
						{ C, 0x168, 0x01001100u } };
		CHECK(same(want, 5, "bin without qma or qts"), "bin without tile memory: no QMA, QMS, QTS");
	}
	a.rcl_end = a.rcl_start;
	CHECK(v7_work_cl(&w, &a) == -EINVAL, "an empty RCL refused");
	a.rcl_end = a.rcl_start + 4u;
	a.flags = 4;
	CHECK(v7_work_cl(&w, &a) == -EINVAL, "an unknown flag refused");
	a.flags = 0;
	a.bcl_end = a.bcl_start - 4u;
	CHECK(v7_work_cl(&w, &a) == -EINVAL, "a BCL ending before it starts refused");
}

static void test_tfu_csd(void)
{
	struct drm_v3d_submit_tfu t = { 0 };
	struct drm_v3d_submit_csd c = { 0 };
	v7_work_t                 w;

	t.icfg = 29u << 16;
	t.iia = 0x01001000u;
	t.iis = 16;
	t.ica = 0x11;
	t.iua = 0x22;
	t.ioa = 0x01002000u;
	t.ios = (4u << 16) | 16u;
	t.coef[0] = 0xA0;
	t.coef[1] = 0xA1;
	t.coef[2] = 0xA2;
	t.coef[3] = 0xA3;
	t.v71.ioc = 3u << 12;
	CHECK(v7_work_tfu(&w, &t) == 0 && w.nsteps == 1 && w.steps[0] == V7_STEP_TFU, "TFU: one step");
	n_w = 0;
	CHECK(v7_step_start(&model, &w, V7_STEP_TFU) == 0, "TFU waits for TFUC");
	{
		static const write_t want[] = {
			{ H, 0x70C, 0x01001000u }, { H, 0x714, 16 }, { H, 0x710, 0x11 }, { H, 0x718, 0x22 },
			{ H, 0x720, 0x01002000u }, { H, 0x71C, 3u << 12 }, { H, 0x724, (4u << 16) | 16u },
			{ H, 0x728, 0xA0 }, { H, 0x72C, 0xA1 }, { H, 0x730, 0xA2 }, { H, 0x734, 0xA3 },
			{ H, 0x708, (29u << 16) | 1u },
		};
		CHECK(same(want, 12, "TFU"), "TFU's writes: IIA IIS ICA IUA IOA IOC IOS COEF0-3, ICFG|IOC last");
	}
	t.flags = 1;
	CHECK(v7_work_tfu(&w, &t) == -EINVAL, "TFU flags refused");
	t.flags = 0;
	t.ioa = 0;
	CHECK(v7_work_tfu(&w, &t) == -EINVAL, "TFU without an output refused");

	for (unsigned i = 0; i < 7; i++)
		c.cfg[i] = 0xC0u + i;
	CHECK(v7_work_csd(&w, &c) == 0 && w.nsteps == 2 && w.steps[0] == V7_STEP_CSD &&
	      w.steps[1] == V7_STEP_CLEAN, "CSD: CSD then clean");
	n_w = 0;
	CHECK(v7_step_start(&model, &w, V7_STEP_CSD) == 0, "CSD waits for CSDDONE");
	{
		static const write_t want[] = {
			INVAL,
			{ C, 0x934, 0xC1 }, { C, 0x938, 0xC2 }, { C, 0x93C, 0xC3 }, { C, 0x940, 0xC4 },
			{ C, 0x944, 0xC5 }, { C, 0x948, 0xC6 }, { C, 0x94C, 0 }, { C, 0x930, 0xC0 },
		};
		CHECK(same(want, 10, "CSD"), "CSD's writes: CFG1-6, CFG7 0, CFG0 last");
	}
}

/* --- the layouts --------------------------------------------------------------------- */

extern const size_t host_sizes[8];

static void test_layouts(void)
{
	const size_t ours[8] = {
		sizeof(struct drm_v3d_submit_cl), sizeof(struct drm_v3d_wait_bo),
		sizeof(struct drm_v3d_create_bo), sizeof(struct drm_v3d_mmap_bo),
		sizeof(struct drm_v3d_get_param), sizeof(struct drm_v3d_get_bo_offset),
		sizeof(struct drm_v3d_submit_tfu), sizeof(struct drm_v3d_submit_csd),
	};
	static const char *const names[8] = { "submit_cl", "wait_bo", "create_bo", "mmap_bo",
					      "get_param", "get_bo_offset", "submit_tfu", "submit_csd" };

	for (unsigned i = 0; i < 8; i++)
		CHECK(ours[i] == host_sizes[i], "struct drm_v3d_%s: %zu bytes here, %zu in <drm/v3d_drm.h>",
		      names[i], ours[i], host_sizes[i]);
	CHECK(offsetof(struct drm_v3d_submit_cl, bo_handles) == 40 &&
	      offsetof(struct drm_v3d_submit_cl, flags) == 52 &&
	      offsetof(struct drm_v3d_submit_cl, extensions) == 64, "submit_cl's offsets");
	CHECK(offsetof(struct drm_v3d_submit_tfu, bo_handles) == 44 &&
	      offsetof(struct drm_v3d_submit_tfu, out_sync) == 64 &&
	      offsetof(struct drm_v3d_submit_tfu, v71) == 80, "submit_tfu's offsets");
	CHECK(offsetof(struct drm_v3d_submit_csd, bo_handles) == 48 &&
	      offsetof(struct drm_v3d_submit_csd, out_sync) == 64 &&
	      offsetof(struct drm_v3d_submit_csd, flags) == 80, "submit_csd's offsets");
}

int main(void)
{
	test_pte();
	test_cl();
	test_tfu_csd();
	test_layouts();
	printf("v7host: %u passed, %u failed\n", passed, failed);
	return failed != 0;
}
