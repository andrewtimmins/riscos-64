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

/* drmtri: the V3D module's DRM device as Mesa's vc4 driver uses it, from
 * a program, through libdrm (Doc.Plans.GPU, "DRM device for Mesa").  The
 * device found by drmGetDevices2, opened, named by drmGetVersion; three
 * shaders and two BOs made, the BOs mapped with mmap; a clear and one
 * shaded triangle submitted with VC4_SUBMIT_CL (the module's own b2
 * self-test job, c.selftest), waited for (2 s at most), and the pixels
 * read back and counted; a PRIME descriptor made and imported again; the
 * BOs closed.  Each check prints "ok" or "FAILED"; the exit status is the
 * number failed.
 *
 *   drmtri [-v] [-o <file>]     (-o: the lines to that file, not stdout)
 *
 * Built against the SDK and libdrm (V3D test/GNUmakefile). */

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <time.h>
#include <unistd.h>

#include <xf86drm.h>
#include <vc4_drm.h>
#include <vc4_packet.h>

#include "qpu.h"
#include "vc4_qpu_defines.h"

#define WIDTH   128u
#define HEIGHT  128u
#define CLEAR   0xFF202020u
#define COLOUR  0xFF20C040u
#define PATTERN 0x5A5A5A5Au
#define INSIDE  4656u

static unsigned passed, failed;

static void check(bool ok, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void check(bool ok, const char *fmt, ...)
{
	va_list args;

	printf("drmtri: %s: ", ok ? "ok" : "FAILED");
	va_start(args, fmt);
	vprintf(fmt, args);
	va_end(args);
	putchar('\n');
	fflush(stdout);
	if (ok)
		passed++;
	else
		failed++;
}

static unsigned fragment_shader(uint64_t *code)
{
	unsigned n = 0;

	code[n++] = qpu_mov(QPU_W_ACC0, false, QPU_MUX_A, QPU_R_UNIF, QPU_SIG_NONE);
	code[n++] = qpu_nop(QPU_SIG_NONE);
	code[n++] = qpu_nop(QPU_SIG_WAIT_FOR_SCOREBOARD);
	code[n++] = qpu_mov(QPU_W_TLB_COLOR_ALL, false, QPU_MUX_R0, QPU_R_NOP, QPU_SIG_NONE);
	code[n++] = qpu_nop(QPU_SIG_PROG_END);
	code[n++] = qpu_nop(QPU_SIG_NONE);
	code[n++] = qpu_nop(QPU_SIG_SCOREBOARD_UNLOCK);
	return n;
}

typedef struct {
	uint8_t  b[256];
	unsigned n;
} cl_t;

static void u8(cl_t *c, uint32_t v)  { c->b[c->n++] = (uint8_t)v; }
static void u16(cl_t *c, uint32_t v) { u8(c, v & 0xFFu); u8(c, v >> 8); }
static void u32(cl_t *c, uint32_t v) { u16(c, v & 0xFFFFu); u16(c, v >> 16); }

/* The bin list (c.selftest bin_list): tile binning config, the clip
 * window, configuration, viewport, clipper scaling, one shader state and
 * a three-vertex triangle array, then the semaphore and flush. */
static void bin_list(cl_t *c)
{
	c->n = 0;
	u8(c, VC4_PACKET_TILE_BINNING_MODE_CONFIG);
	u32(c, 0);
	u32(c, 0);
	u32(c, 0);
	u8(c, WIDTH / 64u);
	u8(c, HEIGHT / 64u);
	u8(c, VC4_BIN_CONFIG_AUTO_INIT_TSDA);
	u8(c, VC4_PACKET_START_TILE_BINNING);
	u8(c, VC4_PACKET_PRIMITIVE_LIST_FORMAT);
	u8(c, VC4_PRIMITIVE_LIST_FORMAT_16_INDEX | VC4_PRIMITIVE_LIST_FORMAT_TYPE_TRIANGLES);
	u8(c, VC4_PACKET_CLIP_WINDOW);
	u16(c, 0);
	u16(c, 0);
	u16(c, WIDTH);
	u16(c, HEIGHT);
	u8(c, VC4_PACKET_CONFIGURATION_BITS);
	u8(c, VC4_CONFIG_BITS_ENABLE_PRIM_FRONT | VC4_CONFIG_BITS_ENABLE_PRIM_BACK);
	u8(c, 7u << VC4_CONFIG_BITS_DEPTH_FUNC_SHIFT);
	u8(c, 0);
	u8(c, VC4_PACKET_VIEWPORT_OFFSET);
	u16(c, (WIDTH / 2u) * 16u);
	u16(c, (HEIGHT / 2u) * 16u);
	u8(c, VC4_PACKET_CLIPPER_XY_SCALING);
	u32(c, qpu_f32((int32_t)(WIDTH / 2u * 16u), 0));
	u32(c, qpu_f32((int32_t)(HEIGHT / 2u * 16u), 0));
	u8(c, VC4_PACKET_CLIPPER_Z_SCALING);
	u32(c, qpu_f32(1, 1));
	u32(c, qpu_f32(1, 1));
	u8(c, VC4_PACKET_GL_SHADER_STATE);
	u32(c, 2);
	u8(c, VC4_PACKET_GL_ARRAY_PRIMITIVE);
	u8(c, 4);
	u32(c, 3);
	u32(c, 0);
	u8(c, VC4_PACKET_INCREMENT_SEMAPHORE);
	u8(c, VC4_PACKET_FLUSH);
}

/* The shader record (c.selftest v3d_t_shader_record): BO indices 0 to 4,
 * then Table 45's record, two attribute arrays of the vertex BO. */
static unsigned shader_record(uint8_t *rec)
{
	uint32_t h[5] = { 0, 1, 2, 3, 3 }, offset = 0, second = 16;
	uint8_t *r = rec + 20;

	memcpy(rec, h, sizeof h);
	memset(r, 0, 52);
	r[0] = VC4_SHADER_FLAG_FS_SINGLE_THREAD | VC4_SHADER_FLAG_ENABLE_CLIPPING;
	r[14] = 0x03;
	r[15] = 28;
	r[26] = 0x03;
	r[27] = 28;
	memcpy(r + 36, &offset, 4);
	r[40] = 16 - 1;
	r[41] = 28;
	memcpy(r + 44, &second, 4);
	r[48] = 12 - 1;
	r[49] = 28;
	r[50] = 16;
	r[51] = 16;
	return 20 + 52;
}

static uint64_t now_ns(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

static int ioctl_(int fd, unsigned long request, void *arg)
{
	return drmIoctl(fd, request, arg) == 0 ? 0 : -errno;
}

static void *map_bo(int fd, uint32_t handle, uint32_t size)
{
	struct drm_vc4_mmap_bo map = { .handle = handle };
	void *p;

	if (ioctl_(fd, DRM_IOCTL_VC4_MMAP_BO, &map) != 0)
		return NULL;
	p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)map.offset);
	return p == MAP_FAILED ? NULL : p;
}

int main(int argc, char **argv)
{
	static uint64_t code[3][32];
	static cl_t     bcl;
	static uint8_t  rec[80];
	static uint32_t uniforms[1];
	uint32_t        handles[5] = { 0 };
	unsigned        n[3];
	drmDevicePtr    devices[4];
	drmVersionPtr   version;
	const char     *node = "/dev/dri/renderD128";
	struct stat     st;
	uint64_t        value = 0, t0, t1;
	uint32_t       *vertices = NULL, *target = NULL, inside = 0, clear = 0, other = 0, first = 0;
	int             fd, ndev, ret;
	bool            verbose = false;

	for (int a = 1; a < argc; a++) {
		if (strcmp(argv[a], "-v") == 0)
			verbose = true;
		else if (strcmp(argv[a], "-o") == 0 && a + 1 < argc &&
			 freopen(argv[++a], "w", stdout) == NULL)
			return 1;
	}

	ndev = drmGetDevices2(0, devices, 4);
	check(ndev == 1 && devices[0]->bustype == DRM_BUS_PLATFORM &&
	      (devices[0]->available_nodes & (1 << DRM_NODE_RENDER)) != 0,
	      "drmGetDevices2: %d device(s), a platform device with a render node %s", ndev,
	      ndev >= 1 ? devices[0]->nodes[DRM_NODE_RENDER] : "-");
	if (ndev >= 1)
		node = devices[0]->nodes[DRM_NODE_RENDER];
	fd = open(node, O_RDWR | O_CLOEXEC);
	check(fd >= 0, "open(\"%s\") gives descriptor %d%s%s", node, fd, fd < 0 ? ": " : "",
	      fd < 0 ? strerror(errno) : "");
	if (ndev > 0)
		drmFreeDevices(devices, ndev);
	if (fd < 0)
		return 1;
	ret = fstat(fd, &st);
	check(ret == 0 && S_ISCHR(st.st_mode) && major(st.st_rdev) == 226 &&
	      minor(st.st_rdev) == 128 && drmGetNodeTypeFromFd(fd) == DRM_NODE_RENDER,
	      "fstat: a character device %u:%u, drmGetNodeTypeFromFd says render",
	      (unsigned)major(st.st_rdev), (unsigned)minor(st.st_rdev));
	version = drmGetVersion(fd);
	check(version != NULL && strcmp(version->name, "vc4") == 0, "drmGetVersion: \"%s\" (%s, %s)",
	      version ? version->name : "-", version ? version->desc : "-",
	      version ? version->date : "-");
	drmFreeVersion(version);
	check(drmGetCap(fd, DRM_CAP_PRIME, &value) == 0 &&
	      value == (DRM_PRIME_CAP_IMPORT | DRM_PRIME_CAP_EXPORT),
	      "drmGetCap(DRM_CAP_PRIME) %llu", (unsigned long long)value);
	{
		struct drm_vc4_get_param p = { .param = DRM_VC4_PARAM_V3D_IDENT0 };

		ret = ioctl_(fd, DRM_IOCTL_VC4_GET_PARAM, &p);
		check(ret == 0 && (uint32_t)p.value == 0x02443356u,
		      "DRM_IOCTL_VC4_GET_PARAM IDENT0 &%08X", (unsigned)p.value);
	}

	n[0] = fragment_shader(code[0]);
	n[1] = qpu_vertex_copy_shader(code[1], 4, 3);
	n[2] = qpu_vertex_copy_shader(code[2], 0, 7);
	ret = 0;
	for (unsigned i = 0; i < 3 && ret == 0; i++) {
		struct drm_vc4_create_shader_bo s = { .size = n[i] * 8u,
						      .data = (uint64_t)(uintptr_t)code[i] };

		ret = ioctl_(fd, DRM_IOCTL_VC4_CREATE_SHADER_BO, &s);
		handles[i] = s.handle;
	}
	check(ret == 0, "DRM_IOCTL_VC4_CREATE_SHADER_BO: three shaders validated (%s)",
	      strerror(-ret));
	for (unsigned i = 3; i < 5 && ret == 0; i++) {
		struct drm_vc4_create_bo c = { .size = i == 3 ? 4096u : WIDTH * HEIGHT * 4u };

		ret = ioctl_(fd, DRM_IOCTL_VC4_CREATE_BO, &c);
		handles[i] = c.handle;
	}
	if (ret == 0) {
		vertices = map_bo(fd, handles[3], 4096);
		target = map_bo(fd, handles[4], WIDTH * HEIGHT * 4u);
	}
	check(vertices != NULL && target != NULL,
	      "DRM_IOCTL_VC4_CREATE_BO and mmap: vertices at %p, target at %p", (void *)vertices,
	      (void *)target);
	{
		struct drm_vc4_mmap_bo map = { .handle = handles[0] };

		ret = ioctl_(fd, DRM_IOCTL_VC4_MMAP_BO, &map);
		check(ret == -EINVAL, "a shader BO is not mapped (%s)", strerror(-ret));
	}
	if (vertices == NULL || target == NULL)
		goto out;

	{
		static const int32_t xy[3][2] = { { 260, 260 }, { 1796, 260 }, { 260, 1796 } };

		for (unsigned v = 0; v < 3; v++) {
			int32_t   xs = xy[v][0] - (int32_t)(WIDTH / 2u * 16u);
			int32_t   ys = xy[v][1] - (int32_t)(HEIGHT / 2u * 16u);
			uint32_t *w = vertices + v * 7u;

			w[0] = qpu_f32(xs, 10);
			w[1] = qpu_f32(ys, 10);
			w[2] = qpu_f32(1, 1);
			w[3] = qpu_f32(1, 0);
			w[4] = ((uint32_t)ys << 16) | ((uint32_t)xs & 0xFFFFu);
			w[5] = qpu_f32(1, 1);
			w[6] = qpu_f32(1, 0);
		}
	}
	for (uint32_t i = 0; i < WIDTH * HEIGHT; i++)
		target[i] = PATTERN;
	__asm__ volatile("dsb sy" ::: "memory");

	bin_list(&bcl);
	uniforms[0] = COLOUR;
	{
		struct drm_vc4_submit_cl s;
		struct drm_vc4_wait_seqno w;
		struct drm_vc4_wait_bo wb;

		memset(&s, 0, sizeof s);
		s.bin_cl = (uint64_t)(uintptr_t)bcl.b;
		s.bin_cl_size = bcl.n;
		s.shader_rec = (uint64_t)(uintptr_t)rec;
		s.shader_rec_size = shader_record(rec);
		s.shader_rec_count = 1;
		s.uniforms = (uint64_t)(uintptr_t)uniforms;
		s.uniforms_size = sizeof uniforms;
		s.bo_handles = (uint64_t)(uintptr_t)handles;
		s.bo_handle_count = 5;
		s.width = WIDTH;
		s.height = HEIGHT;
		s.max_x_tile = WIDTH / 64u - 1u;
		s.max_y_tile = HEIGHT / 64u - 1u;
		s.color_read.hindex = ~0u;
		s.zs_read.hindex = ~0u;
		s.zs_write.hindex = ~0u;
		s.msaa_color_write.hindex = ~0u;
		s.msaa_zs_write.hindex = ~0u;
		s.color_write.hindex = 4;
		s.color_write.bits = VC4_SET_FIELD(VC4_TILING_FORMAT_LINEAR,
						   VC4_RENDER_CONFIG_MEMORY_FORMAT) |
				     VC4_SET_FIELD(VC4_RENDER_CONFIG_FORMAT_RGBA8888,
						   VC4_RENDER_CONFIG_FORMAT);
		s.clear_color[0] = CLEAR;
		s.clear_color[1] = CLEAR;
		s.flags = VC4_SUBMIT_CL_USE_CLEAR_COLOR;
		t0 = now_ns();
		ret = ioctl_(fd, DRM_IOCTL_VC4_SUBMIT_CL, &s);
		check(ret == 0 && s.seqno != 0, "DRM_IOCTL_VC4_SUBMIT_CL: seqno %llu (%s)",
		      (unsigned long long)s.seqno, strerror(-ret));
		if (ret != 0)
			goto out;
		w.seqno = s.seqno;
		w.timeout_ns = 2000000000ull;
		ret = ioctl_(fd, DRM_IOCTL_VC4_WAIT_SEQNO, &w);
		t1 = now_ns();
		check(ret == 0, "DRM_IOCTL_VC4_WAIT_SEQNO: done in %llu us (%s)",
		      (unsigned long long)((t1 - t0) / 1000u), strerror(-ret));
		if (ret != 0)
			goto out;
		memset(&wb, 0, sizeof wb);
		wb.handle = handles[4];
		wb.timeout_ns = 0;
		ret = ioctl_(fd, DRM_IOCTL_VC4_WAIT_BO, &wb);
		check(ret == 0, "DRM_IOCTL_VC4_WAIT_BO on the target returns at once (%s)",
		      strerror(-ret));
	}
	for (uint32_t i = 0; i < WIDTH * HEIGHT; i++) {
		uint32_t p = target[i];

		if (p == COLOUR)
			inside++;
		else if (p == CLEAR)
			clear++;
		else if (other++ == 0)
			first = p;
	}
	check(inside == INSIDE && clear == WIDTH * HEIGHT - INSIDE && other == 0,
	      "pixels read back: %u triangle (want %u), %u clear (want %u), %u other (first &%08X)",
	      (unsigned)inside, INSIDE, (unsigned)clear, (unsigned)(WIDTH * HEIGHT - INSIDE),
	      (unsigned)other, (unsigned)first);
	if (verbose)
		for (uint32_t y = 0; y < HEIGHT; y += 8) {
			for (uint32_t x = 0; x < WIDTH; x += 4)
				putchar(target[y * WIDTH + x] == COLOUR ? '#' :
					target[y * WIDTH + x] == CLEAR ? '.' : '?');
			putchar('\n');
		}

	/* PRIME: the target as a descriptor, and back to the same handle. */
	{
		int      prime = -1;
		uint32_t back = 0;

		ret = drmPrimeHandleToFD(fd, handles[4], DRM_CLOEXEC | DRM_RDWR, &prime);
		check(ret == 0 && prime >= 0, "drmPrimeHandleToFD: descriptor %d", prime);
		if (ret == 0) {
			ret = drmPrimeFDToHandle(fd, prime, &back);
			check(ret == 0 && back == handles[4],
			      "drmPrimeFDToHandle: handle %u (the target's, %u)", (unsigned)back,
			      (unsigned)handles[4]);
			close(prime);
		}
	}

out:
	if (target != NULL)
		check(munmap(target, WIDTH * HEIGHT * 4u) == 0, "munmap of the target");
	if (vertices != NULL)
		munmap(vertices, 4096);
	ret = 0;
	for (unsigned i = 0; i < 5; i++)
		if (handles[i] != 0) {
			struct drm_gem_close c = { .handle = handles[i] };

			ret |= ioctl_(fd, DRM_IOCTL_GEM_CLOSE, &c);
		}
	check(ret == 0, "DRM_IOCTL_GEM_CLOSE of the five BOs");
	close(fd);
	printf("drmtri: %u passed, %u failed\n", passed, failed);
	return (int)failed;
}
