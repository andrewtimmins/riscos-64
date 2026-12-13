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

/* v7rtest: the V3D 7.1 2D engine's render path (c.v7rnd, h.v7rshaders), with
 * the compute path (c.v7eng) for SCALE, run from a
 * program through the DRM device, on the Pi 5, against the CPU doing the
 * same (c.testengine's arithmetic): fill in two clips, blend at 50%,
 * blend with the source's alpha, copy (and with red and blue swapped),
 * scale 60x16 to 112x56 (and swapped), a shadow round a rectangle.  So
 * the shaders and their streams are proved before the kernel's engine
 * (c.v7engine) uses them.  Output to argv[1] (or stdout). */

#include <errno.h>
#include <stdarg.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "engine.h"
#include "v7eng.h"
#include "v7rnd.h"

#define W 128u
#define H 128u

struct create_bo { uint32_t size, flags, handle, offset; };
struct mmap_bo   { uint32_t handle, flags; uint64_t offset; };
struct wait_bo   { uint32_t handle, pad; uint64_t timeout_ns; };
struct submit_cl {
	uint32_t bcl_start, bcl_end, rcl_start, rcl_end, in_sync_bcl, in_sync_rcl, out_sync;
	uint32_t qma, qms, qts;
	uint64_t bo_handles;
	uint32_t bo_handle_count, flags, perfmon_id, pad;
	uint64_t extensions;
};
struct submit_csd {
	uint32_t cfg[7], coef[4];
	uint64_t bo_handles;
	uint32_t bo_handle_count, in_sync, out_sync, perfmon_id;
	uint64_t extensions;
};
#define IOWR(nr, t) ((3ul << 30) | ((unsigned long)sizeof(t) << 16) | ('d' << 8) | (0x40u + (nr)))
#define IOW(nr, t)  ((1ul << 30) | ((unsigned long)sizeof(t) << 16) | ('d' << 8) | (0x40u + (nr)))

static FILE *out;
static int   fd;
static unsigned passed, failed;

typedef struct {
	uint32_t handle, gpu, size;
	uint8_t *cpu;
} bo_t;

static int bo_new(uint32_t size, bo_t *b)
{
	struct create_bo c = { size, 0, 0, 0 };
	struct mmap_bo   m = { 0, 0, 0 };
	void            *p;

	if (ioctl(fd, IOWR(0x02, struct create_bo), &c) != 0)
		return -errno;
	m.handle = c.handle;
	if (ioctl(fd, IOWR(0x03, struct mmap_bo), &m) != 0)
		return -errno;
	p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)m.offset);
	if (p == MAP_FAILED)
		return -errno;
	b->handle = c.handle;
	b->gpu = c.offset;
	b->size = size;
	b->cpu = p;
	return 0;
}

static bo_t code, unif, dst, src, rcode, rjobs, talloc, tsda;
static v7r_ctx_t rx;
static uint32_t code_va[V7E_SHADERS];

static void check(int ok, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	fprintf(out, "%s: ", ok ? "ok" : "FAILED");
	vfprintf(out, fmt, ap);
	fprintf(out, "\n");
	va_end(ap);
	if (ok)
		passed++;
	else
		failed++;
	fflush(out);
}

static double now_us(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e6 + t.tv_nsec / 1e3;
}

/* d drawn into dst from src (either surface may be NULL): each piece one
 * CSD job; 0, or the errno that stopped it. */
static int draw_compute(const v3d_draw_t *d, const v7e_surface_t *ds, const v7e_surface_t *ss,
			double *us)
{
	int32_t  pieces[V3DE_CLIPS + 1][4];
	unsigned n = v7e_pieces(d, ds, pieces);
	double   t0 = now_us();

	if (v7e_check(d, ds, ss) != 0)
		return EINVAL;
	for (unsigned k = 0; k < n; k++) {
		struct submit_csd s;
		uint32_t          handles[4] = { code.handle, unif.handle, dst.handle, src.handle };
		uint32_t         *u = (uint32_t *)(unif.cpu + k * 256u);
		uint32_t          cfg[7];
		unsigned          which;

		memset(&s, 0, sizeof s);
		which = v7e_piece(d, ds, ss, pieces[k], u, cfg, 0, unif.gpu + k * 256u);
		if (which == 0)
			return EINVAL;
		(void)v7e_piece(d, ds, ss, pieces[k], u, cfg, code_va[which - 1], unif.gpu + k * 256u);
		memcpy(s.cfg, cfg, sizeof cfg);
		s.bo_handles = (uint64_t)(uintptr_t)handles;
		s.bo_handle_count = 4;
		if (ioctl(fd, IOW(0x07, struct submit_csd), &s) != 0)
			return errno;
	}
	{
		struct wait_bo w = { dst.handle, 0, 1000000000ull };

		if (ioctl(fd, IOWR(0x01, struct wait_bo), &w) != 0)
			return errno;
	}
	*us = now_us() - t0;
	return 0;
}

/* The render path where it applies (each piece a job), else compute. */
static int draw(const v3d_draw_t *d, const v7e_surface_t *ds, const v7e_surface_t *ss, double *us)
{
	int32_t  pieces[V3DE_CLIPS + 1][4];
	unsigned n;
	double   t0 = now_us();
	uint32_t at = 0;

	if (!v7r_handles(d))
		return draw_compute(d, ds, ss, us);
	if (v7e_check(d, ds, ss) != 0)
		return EINVAL;
	n = v7e_pieces(d, ds, pieces);
	for (unsigned k = 0; k < n; k++) {
		struct submit_cl s;
		v7r_job_t        j;
		uint32_t         handles[6] = { rcode.handle, rjobs.handle, talloc.handle, tsda.handle,
					        dst.handle, src.handle };

		if (v7r_piece(d, ds, ss, pieces[k], &rx, rjobs.cpu + at, rjobs.gpu + at,
			      rjobs.size - at, &j) != 0)
			return EINVAL;
		memset(&s, 0, sizeof s);
		s.bcl_start = j.bcl_start; s.bcl_end = j.bcl_end;
		s.rcl_start = j.rcl_start; s.rcl_end = j.rcl_end;
		s.qma = j.qma; s.qms = j.qms; s.qts = j.qts;
		s.bo_handles = (uint64_t)(uintptr_t)handles;
		s.bo_handle_count = 6;
		s.flags = 1;                            /* FLUSH_CACHE */
		if (ioctl(fd, IOW(0x00, struct submit_cl), &s) != 0)
			return errno;
		at = (at + j.bytes + 255u) & ~255u;
	}
	{
		struct wait_bo w = { dst.handle, 0, 1000000000ull };

		if (ioctl(fd, IOWR(0x01, struct wait_bo), &w) != 0)
			return errno;
	}
	*us = now_us() - t0;
	return 0;
}

/* --- the CPU's (c.testengine) ------------------------------------------ */

static uint32_t muld(uint32_t a, uint32_t b)
{
	return (a * b + 127u) / 255u;
}

static uint32_t over(uint32_t s, uint32_t d, uint32_t a)
{
	uint32_t o = 0;

	for (unsigned sh = 0; sh < 32; sh += 8) {
		uint32_t v = muld(s >> sh & 0xFFu, a) + muld(d >> sh & 0xFFu, 255u - a);

		o |= (v > 255u ? 255u : v) << sh;
	}
	return o;
}

static uint32_t swap_rb(uint32_t p)
{
	return (p & 0xFF00FF00u) | (p >> 16 & 0xFFu) | (p & 0xFFu) << 16;
}

static uint32_t pattern(uint32_t x, uint32_t y)
{
	return 0xFF000000u | ((x * 3u) & 0xFFu) << 16 | ((y * 2u) & 0xFFu) << 8 | ((x ^ y) & 0xFFu);
}

static uint32_t image(uint32_t i, uint32_t j)
{
	return (((i * 37u + j * 11u) & 0xFFu) << 24) | (((i * 7u + j * 13u) * 5u) & 0xFFu) << 16 |
	       ((j * 16u + 8u) & 0xFFu) << 8 | ((i * 4u + 2u) & 0xFFu);
}

static unsigned diff4(uint32_t a, uint32_t b)
{
	unsigned most = 0;

	for (unsigned sh = 0; sh < 32; sh += 8) {
		int d = (int)(a >> sh & 0xFFu) - (int)(b >> sh & 0xFFu);

		d = d < 0 ? -d : d;
		most = (unsigned)d > most ? (unsigned)d : most;
	}
	return most;
}

static int inside(const int32_t *r, int32_t x, int32_t y)
{
	return x >= r[0] && x < r[2] && y >= r[1] && y < r[3];
}

static int in_clips(const v3d_draw_t *d, int32_t x, int32_t y)
{
	if (d->clip_count == 0)
		return 1;
	for (unsigned k = 0; k < d->clip_count; k++)
		if (inside(d->clips[k], x, y))
			return 1;
	return 0;
}

static uint32_t *T, ref[W * H];

static void fill_target(void)
{
	for (uint32_t y = 0; y < H; y++)
		for (uint32_t x = 0; x < W; x++)
			T[y * W + x] = ref[y * W + x] = pattern(x, y);
}

static uint32_t shadow_a(int32_t x, int32_t y, const v3d_draw_t *d)
{
	int64_t s = d->size, a = d->rect[0] + d->dx - s, b = d->rect[2] + d->dx + s;
	int64_t c = d->rect[1] + d->dy - s, e = d->rect[3] + d->dy + s;
	int64_t nx = 2 * x + 1 - 2 * a < 2 * b - (2 * x + 1) ? 2 * x + 1 - 2 * a : 2 * b - (2 * x + 1);
	int64_t ny = 2 * y + 1 - 2 * c < 2 * e - (2 * y + 1) ? 2 * y + 1 - 2 * c : 2 * e - (2 * y + 1);
	int64_t den = 16 * s * s;

	nx = nx < 0 ? 0 : nx > 4 * s ? 4 * s : nx;
	ny = ny < 0 ? 0 : ny > 4 * s ? 4 * s : ny;
	return (uint32_t)((nx * ny * (int64_t)d->alpha * 2 + den) / (2 * den));
}

static uint32_t bilinear(const uint32_t *img, uint32_t iw, uint32_t ih, int32_t u, int32_t v)
{
	int32_t  i0 = u >> 8, j0 = v >> 8, i1 = i0 + 1, j1 = j0 + 1;
	uint32_t fx = (uint32_t)u & 255u, fy = (uint32_t)v & 255u, o = 0;

	i0 = i0 < 0 ? 0 : i0 >= (int32_t)iw ? (int32_t)iw - 1 : i0;
	i1 = i1 < 0 ? 0 : i1 >= (int32_t)iw ? (int32_t)iw - 1 : i1;
	j0 = j0 < 0 ? 0 : j0 >= (int32_t)ih ? (int32_t)ih - 1 : j0;
	j1 = j1 < 0 ? 0 : j1 >= (int32_t)ih ? (int32_t)ih - 1 : j1;
	for (unsigned sh = 0; sh < 32; sh += 8) {
		uint32_t c00 = img[j0 * (int32_t)iw + i0] >> sh & 0xFFu;
		uint32_t c10 = img[j0 * (int32_t)iw + i1] >> sh & 0xFFu;
		uint32_t c01 = img[j1 * (int32_t)iw + i0] >> sh & 0xFFu;
		uint32_t c11 = img[j1 * (int32_t)iw + i1] >> sh & 0xFFu;
		uint32_t top = c00 * (256u - fx) + c10 * fx, bot = c01 * (256u - fx) + c11 * fx;

		o |= ((top * (256u - fy) + bot * fy + 32768u) >> 16) << sh;
	}
	return o;
}

static int32_t pos256(uint32_t d, uint32_t sz, uint32_t dsz)
{
	return (int32_t)(((2u * d + 1u) * sz * 256u) / (2u * dsz)) - 128;
}

/* The CPU's result of d into ref, for the pixels d writes. */
static void cpu(const v3d_draw_t *d, const uint32_t *s, uint32_t sw_px, uint32_t sh_px)
{
	int32_t a[4];

	memcpy(a, d->rect, sizeof a);
	if (d->op == V3DE_SHADOW) {
		a[0] += d->dx - d->size; a[2] += d->dx + d->size;
		a[1] += d->dy - d->size; a[3] += d->dy + d->size;
	}
	for (int32_t y = a[1] < 0 ? 0 : a[1]; y < a[3] && y < (int32_t)H; y++)
		for (int32_t x = a[0] < 0 ? 0 : a[0]; x < a[2] && x < (int32_t)W; x++) {
			uint32_t *t = &ref[y * W + x], p, al;

			if (!in_clips(d, x, y))
				continue;
			switch (d->op) {
			case V3DE_FILL:
				*t = over(d->colour, *t, d->alpha);
				break;
			case V3DE_BLEND:
				p = s[(d->sy + y - d->rect[1]) * sw_px + d->sx + x - d->rect[0]];
				if (d->alpha >= 255u && !(d->flags & V3DE_SRC_ALPHA)) {
					*t = (d->flags & V3DE_SWAP_RB) ? swap_rb(p) : p;
					break;
				}
				al = muld((d->flags & V3DE_SRC_ALPHA) ? p >> 24 : 255u, d->alpha);
				*t = over(p, *t, al);
				break;
			case V3DE_SCALE: {
				uint32_t dw = (uint32_t)(d->rect[2] - d->rect[0]);
				uint32_t dh = (uint32_t)(d->rect[3] - d->rect[1]);

				p = bilinear(s, sw_px, sh_px,
					     pos256((uint32_t)(x - d->rect[0]), (uint32_t)(d->sw >> 16), dw),
					     pos256((uint32_t)(y - d->rect[1]), (uint32_t)(d->sh >> 16), dh));
				if (d->flags & V3DE_SWAP_RB)
					p = swap_rb(p);
				al = muld((d->flags & V3DE_SRC_ALPHA) ? p >> 24 : 255u, d->alpha);
				*t = over(p, *t, al);
				break;
			}
			case V3DE_SHADOW:
				if (inside(d->rect, x, y) && d->clip_count == 0)
					break;
				al = shadow_a(x, y, d);
				*t = over(0, *t, al > 255u ? 255u : al);
				break;
			}
		}
}

static void compare(const char *what, const v3d_draw_t *d, int ret, double us, unsigned tol)
{
	unsigned worst = 0, over_tol = 0, fx = 0, fy = 0;

	for (uint32_t y = 0; y < H; y++)
		for (uint32_t x = 0; x < W; x++) {
			unsigned e = diff4(T[y * W + x], ref[y * W + x]);

			if (e > tol && over_tol++ == 0) {
				fx = x;
				fy = y;
			}
			worst = e > worst ? e : worst;
		}
	check(ret == 0 && over_tol == 0,
	      "%s: %d in %.0f us; largest difference %u (tolerance %u), %u over, first at (%u, %u): "
	      "GPU &%08X CPU &%08X", what, ret, us, worst, tol, over_tol, fx, fy,
	      (unsigned)T[fy * W + fx], (unsigned)ref[fy * W + fx]);
	(void)d;
}

int main(int argc, char **argv)
{
	v7e_surface_t ds, ss;
	v3d_draw_t    d;
	uint32_t     *S;
	double        us = 0;
	int           ret;

	out = argc > 1 ? fopen(argv[1], "w") : stdout;
	if (out == NULL)
		return 1;
	if ((fd = open("/dev/dri/renderD128", O_RDWR)) < 0) {
		fprintf(out, "no /dev/dri/renderD128 (%d)\n", errno);
		return 1;
	}
	if ((ret = bo_new(V7R_CODE_BYTES, &rcode)) != 0 || (ret = bo_new(1024u * 1024u, &rjobs)) != 0 ||
	    (ret = bo_new(V7R_TALLOC, &talloc)) != 0 || (ret = bo_new(V7R_TSDA, &tsda)) != 0) {
		fprintf(out, "render BOs not made (%d)\n", ret);
		return 1;
	}
	v7r_code_copy(rcode.cpu);
	rx = (v7r_ctx_t){ rcode.gpu, talloc.gpu, V7R_TALLOC, tsda.gpu };
	if ((ret = bo_new(65536, &code)) != 0 || (ret = bo_new(65536, &unif)) != 0 ||
	    (ret = bo_new(W * H * 4, &dst)) != 0 || (ret = bo_new(W * H * 4, &src)) != 0) {
		fprintf(out, "BOs not made (%d)\n", ret);
		return 1;
	}
	{
		uint32_t at = 0;

		for (unsigned i = 0; i < V7E_SHADERS; i++) {
			const v7e_shader_t *s = v7e_shader(i);

			memcpy(code.cpu + at, s->code, s->instructions * 8u);
			code_va[i] = code.gpu + at;
			at = (at + s->instructions * 8u + 255u) & ~255u;
		}
	}
	T = (uint32_t *)dst.cpu;
	S = (uint32_t *)src.cpu;
	ds = (v7e_surface_t){ dst.gpu, W * 4u, W, H };
	ss = (v7e_surface_t){ src.gpu, W * 4u, W, H };
	for (uint32_t j = 0; j < H; j++)
		for (uint32_t i = 0; i < W; i++)
			S[j * W + i] = image(i, j);

	/* fill, &C0, two clips */
	fill_target();
	memset(&d, 0, sizeof d);
	d.op = V3DE_FILL; d.colour = 0xFF3060C0u; d.alpha = 0xC0u;
	d.rect[0] = 10; d.rect[1] = 10; d.rect[2] = 110; d.rect[3] = 100;
	d.clip_count = 2;
	d.clips[0][0] = 0; d.clips[0][1] = 0; d.clips[0][2] = 60; d.clips[0][3] = 50;
	d.clips[1][0] = 70; d.clips[1][1] = 40; d.clips[1][2] = 128; d.clips[1][3] = 128;
	ret = draw(&d, &ds, NULL, &us);
	cpu(&d, NULL, 0, 0);
	compare("fill &C0 in two clips", &d, ret, us, 0);

	/* blend at 50%, the source's alpha ignored */
	fill_target();
	memset(&d, 0, sizeof d);
	d.op = V3DE_BLEND; d.alpha = 0x80u; d.sx = 5; d.sy = 7;
	d.rect[0] = 30; d.rect[1] = 30; d.rect[2] = 90; d.rect[3] = 46;
	ret = draw(&d, &ds, &ss, &us);
	cpu(&d, S, W, H);
	compare("blend 60x16 at 50%", &d, ret, us, 0);

	/* blend with the source's alpha at &E0 */
	fill_target();
	d.flags = V3DE_SRC_ALPHA; d.alpha = 0xE0u;
	ret = draw(&d, &ds, &ss, &us);
	cpu(&d, S, W, H);
	compare("blend with the source's alpha at &E0", &d, ret, us, 0);

	/* copy, and copy with red and blue swapped */
	fill_target();
	memset(&d, 0, sizeof d);
	d.op = V3DE_BLEND; d.alpha = 255u; d.sx = 3; d.sy = 2;
	d.rect[0] = 1; d.rect[1] = 1; d.rect[2] = 120; d.rect[3] = 120;
	ret = draw(&d, &ds, &ss, &us);
	cpu(&d, S, W, H);
	compare("copy 119x119", &d, ret, us, 0);
	fill_target();
	d.flags = V3DE_SWAP_RB;
	ret = draw(&d, &ds, &ss, &us);
	cpu(&d, S, W, H);
	compare("copy 119x119, red and blue swapped", &d, ret, us, 0);

	/* scale 60x16 to 112x56, and swapped */
	{
		static uint32_t img[60 * 16];
		v7e_surface_t   is = { src.gpu, 240u, 60u, 16u };

		for (uint32_t j = 0; j < 16; j++)
			for (uint32_t i = 0; i < 60; i++)
				img[j * 60 + i] = S[j * 60 + i] = 0xFF000000u | (image(i, j) & 0xFFFFFFu);
		for (int swap = 0; swap < 2; swap++) {
			fill_target();
			memset(&d, 0, sizeof d);
			d.op = V3DE_SCALE; d.alpha = 255u; d.sw = 60 << 16; d.sh = 16 << 16;
			d.flags = swap ? V3DE_SWAP_RB : 0;
			d.rect[0] = 8; d.rect[1] = 8; d.rect[2] = 120; d.rect[3] = 64;
			ret = draw(&d, &ds, &is, &us);
			cpu(&d, img, 60, 16);
			compare(swap ? "scale 60x16 to 112x56, swapped" : "scale 60x16 to 112x56", &d,
				ret, us, 4);
		}
	}

	/* shadow, 8 px, &80, offset (4, 4), round the rectangle */
	fill_target();
	memset(&d, 0, sizeof d);
	d.op = V3DE_SHADOW; d.size = 8; d.dx = 4; d.dy = 4; d.alpha = 0x80u;
	d.rect[0] = 40; d.rect[1] = 40; d.rect[2] = 80; d.rect[3] = 70;
	d.clip_count = 4;
	d.clips[0][0] = 0;  d.clips[0][1] = 0;  d.clips[0][2] = 128; d.clips[0][3] = 40;
	d.clips[1][0] = 0;  d.clips[1][1] = 70; d.clips[1][2] = 128; d.clips[1][3] = 128;
	d.clips[2][0] = 0;  d.clips[2][1] = 40; d.clips[2][2] = 40;  d.clips[2][3] = 70;
	d.clips[3][0] = 80; d.clips[3][1] = 40; d.clips[3][2] = 128; d.clips[3][3] = 70;
	ret = draw(&d, &ds, NULL, &us);
	cpu(&d, NULL, 0, 0);
	compare("shadow 8 px &80 offset 4 round the rectangle", &d, ret, us, 2);

	/* speed by size and operation, in a 1024x1024 pair of BOs */
	{
		bo_t big_d, big_s;

		if (bo_new(1024u * 1024u * 4u, &big_d) == 0 && bo_new(1024u * 1024u * 4u, &big_s) == 0) {
			v7e_surface_t bd = { big_d.gpu, 4096u, 1024u, 1024u }, bs = { big_s.gpu, 4096u, 1024u, 1024u };
			static const unsigned sizes[] = { 32, 128, 256, 512, 1024 };
			static const char *const names[] = { "fill", "blend 50%", "copy", "scale x1", "shadow" };
			bo_t keep_d = dst, keep_s = src;

			dst = big_d;
			src = big_s;
			for (unsigned op = 0; op < 5; op++)
				for (unsigned k = 0; k < 5; k++) {
					unsigned n = sizes[k], reps = n <= 128 ? 50 : n <= 512 ? 10 : 4;
					double   t0 = now_us(), best = 1e12;

					memset(&d, 0, sizeof d);
					d.rect[2] = (int32_t)n; d.rect[3] = (int32_t)n;
					d.alpha = op == 2 ? 255u : 0x80u; d.colour = 0xFF102030u;
					d.op = op == 0 ? V3DE_FILL : op == 1 || op == 2 ? V3DE_BLEND :
					       op == 3 ? V3DE_SCALE : V3DE_SHADOW;
					if (op == 3) { d.sw = (int32_t)n << 16; d.sh = (int32_t)n << 16; }
					if (op == 4) { d.size = 8; d.rect[0] = 16; d.rect[1] = 16;
						       d.rect[2] = (int32_t)n - 16; d.rect[3] = (int32_t)n - 16; }
					for (unsigned i = 0; i < reps; i++) {
						double u = 0;

						ret = draw(&d, &bd, &bs, &u);
						best = u < best ? u : best;
					}
					fprintf(out, "%-10s %4ux%-4u: best %7.0f us, mean %7.0f us (%.1f Mpixel/s best)%s\n",
						names[op], n, n, best, (now_us() - t0) / reps,
						(double)n * n / best, ret ? " FAILED" : "");
				}
			dst = keep_d;
			src = keep_s;
		}
	}
	/* The CPU on the same work, cached memory, for comparison. */
	{
		uint32_t *a = malloc(1024u * 1024u * 4u), *b = malloc(1024u * 1024u * 4u);

		if (a != NULL && b != NULL) {
			for (uint32_t i = 0; i < 1024u * 1024u; i++)
				a[i] = i * 2654435761u, b[i] = i ^ 0x12345678u;
			for (unsigned n = 128; n <= 1024; n *= 2) {
				double t0 = now_us();

				for (unsigned r = 0; r < 4; r++)
					for (unsigned y = 0; y < n; y++)
						for (unsigned x = 0; x < n; x++)
							a[y * 1024u + x] = over(b[y * 1024u + x], a[y * 1024u + x], 0x80u);
				fprintf(out, "CPU blend %4ux%-4u: %7.0f us (%.1f Mpixel/s)\n", n, n,
					(now_us() - t0) / 4, (double)n * n * 4 / (now_us() - t0));
				t0 = now_us();
				for (unsigned r = 0; r < 4; r++)
					for (unsigned y = 0; y < n; y++)
						memcpy(&a[y * 1024u], &b[y * 1024u], n * 4u);
				fprintf(out, "CPU copy  %4ux%-4u: %7.0f us (%.1f Mpixel/s)\n", n, n,
					(now_us() - t0) / 4, (double)n * n * 4 / (now_us() - t0));
			}
		}
	}
	/* speed: a 128x128 copy, 100 times */
	{
		double t0 = now_us();

		memset(&d, 0, sizeof d);
		d.op = V3DE_BLEND; d.alpha = 0x80u;
		d.rect[2] = W; d.rect[3] = H;
		for (unsigned i = 0; i < 100; i++)
			(void)draw(&d, &ds, &ss, &us);
		fprintf(out, "100 blends of 128x128: %.0f us each\n", (now_us() - t0) / 100);
	}
	fprintf(out, "v7rtest: %u passed, %u failed\n", passed, failed);
	fclose(out);
	return failed != 0;
}
