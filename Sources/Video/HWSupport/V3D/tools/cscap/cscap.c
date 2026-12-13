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

/* cscap: the V3D 7.1 2D engine's compute shaders (shaders.h, GLSL ES
 * 3.10) compiled by Mesa's v3d driver on the board, and what Mesa then
 * gives the GPU captured: for each shader, the CSD job's configuration
 * words, its QPU code and its uniform stream, with each uniform word
 * named (a GLSL uniform by its marker value, an SSBO's address by the
 * buffer it is, else a constant Mesa put there).  The output is a C
 * header (v7shaders.h) the V3D module builds the 2D engine's jobs from,
 * so the module carries Mesa's compiled code, not a compiler.
 *
 * Linked statically against Mesa with -Wl,--wrap=drmIoctl: every ioctl
 * Mesa makes passes through here first.  Run on the Pi 5 through
 * !UnixGUI's launcher (it needs the WaylandServer for an EGL display);
 * output to the file named by argv[1]. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl31.h>
#include <wayland-client.h>

#include "shaders.h"

#define DRM_IOC_NR(r)       ((unsigned)(r) & 0xFFu)
#define DRM_COMMAND_BASE    0x40u
#define V3D_CREATE_BO       (DRM_COMMAND_BASE + 0x02u)
#define V3D_MMAP_BO         (DRM_COMMAND_BASE + 0x03u)
#define V3D_SUBMIT_CSD      (DRM_COMMAND_BASE + 0x07u)

struct create_bo { uint32_t size, flags, handle, offset; };
struct mmap_bo   { uint32_t handle, flags; uint64_t offset; };
struct submit_csd {
	uint32_t cfg[7], coef[4];
	uint64_t bo_handles;
	uint32_t bo_handle_count, in_sync, out_sync, perfmon_id;
	uint64_t extensions;
};

int __real_drmIoctl(int fd, unsigned long request, void *arg);

#define BOS 4096
typedef struct { uint32_t gpu, size; uint64_t cpu; } bo_t;
static bo_t bo[BOS];
static int               drm_fd = -1;
static struct submit_csd last;
static int               captured;

static uint8_t *cpu_of(uint32_t gpu)
{
	for (unsigned h = 0; h < BOS; h++)
		if (bo[h].size != 0 && gpu >= bo[h].gpu && gpu < bo[h].gpu + bo[h].size) {
			if (bo[h].cpu == 0) {
				struct mmap_bo m = { h, 0, 0 };

				if (__real_drmIoctl(drm_fd, 0xC0106443ul, &m) != 0)
					return NULL;
				bo[h].cpu = m.offset;     /* the module's answer is the address */
			}
			return (uint8_t *)(uintptr_t)(bo[h].cpu + (gpu - bo[h].gpu));
		}
	return NULL;
}

int __wrap_drmIoctl(int fd, unsigned long request, void *arg)
{
	int ret;

	if (((request >> 8) & 0xFFu) == 'd' && DRM_IOC_NR(request) == V3D_SUBMIT_CSD) {
		last = *(struct submit_csd *)arg;
		drm_fd = fd;
		captured++;
	}
	ret = __real_drmIoctl(fd, request, arg);
	if (ret == 0 && ((request >> 8) & 0xFFu) == 'd' && DRM_IOC_NR(request) == V3D_CREATE_BO) {
		struct create_bo *c = arg;

		if (c->handle < BOS) {
			bo[c->handle].gpu = c->offset;
			bo[c->handle].size = c->size;
			bo[c->handle].cpu = 0;
		}
		drm_fd = fd;
	}
	if (ret == 0 && ((request >> 8) & 0xFFu) == 'd' && DRM_IOC_NR(request) == 0x09u) {
		uint32_t h = *(uint32_t *)arg;             /* GEM_CLOSE */

		if (h < BOS)
			bo[h].size = 0;
	}
	if (ret == 0 && ((request >> 8) & 0xFFu) == 'd' && DRM_IOC_NR(request) == V3D_MMAP_BO) {
		struct mmap_bo *m = arg;

		if (m->handle < BOS)
			bo[m->handle].cpu = m->offset;
	}
	return ret;
}

static FILE *out;

static GLuint compile(const char *src)
{
	GLuint s = glCreateShader(GL_COMPUTE_SHADER), p;
	GLint  ok = 0;
	char   log[2048];

	glShaderSource(s, 1, &src, NULL);
	glCompileShader(s);
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		glGetShaderInfoLog(s, sizeof log, NULL, log);
		fprintf(out, "/* compile failed:\n%s\n*/\n", log);
		return 0;
	}
	p = glCreateProgram();
	glAttachShader(p, s);
	glLinkProgram(p);
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	if (!ok) {
		glGetProgramInfoLog(p, sizeof log, NULL, log);
		fprintf(out, "/* link failed:\n%s\n*/\n", log);
		return 0;
	}
	return p;
}

/* Each uniform's marker: &5A5A0000 + its index, so a word of the stream
 * equal to one names it.  Floats are given the same bits. */
#define MARK(i) (0x5A5A0000u + (uint32_t)(i))

static const bo_t *bo_containing(uint32_t a)
{
	for (unsigned h = 0; h < BOS; h++)
		if (bo[h].size != 0 && a >= bo[h].gpu && a < bo[h].gpu + bo[h].size && a != 0)
			return &bo[h];
	return NULL;
}

/* The size of the live BO that starts at GPU address a, or 0. */
static uint32_t bo_size_at(uint32_t a)
{
	for (unsigned h = 0; h < BOS; h++)
		if (bo[h].size != 0 && bo[h].gpu == a && a != 0)
			return bo[h].size;
	return 0;
}

static void capture(const shader_t *sh, unsigned nx, unsigned ny)
{
	GLuint   p = compile(sh->src), buf[2];
	unsigned before = captured;

	if (p == 0)
		return;
	glUseProgram(p);
	for (unsigned i = 0; sh->uniforms[i] != NULL; i++) {
		GLint loc = glGetUniformLocation(p, sh->uniforms[i]);

		if (loc < 0) {
			fprintf(out, "/* %s: uniform %s not active */\n", sh->name, sh->uniforms[i]);
			continue;
		}
		(void)glGetError();
		glUniform1ui(loc, MARK(i));
		if (glGetError() != GL_NO_ERROR)             /* an int */
			glUniform1i(loc, (GLint)MARK(i));
		if (glGetError() != GL_NO_ERROR) {           /* a float: the same bits */
			union { uint32_t u; float f; } v = { MARK(i) };

			glUniform1f(loc, v.f);
		}
	}
	glGenBuffers(2, buf);
	for (unsigned b = 0; b < 2; b++) {
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, buf[b]);
		glBufferData(GL_SHADER_STORAGE_BUFFER, 65536 * (b + 1), NULL, GL_DYNAMIC_DRAW);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, b, buf[b]);
	}
	glDispatchCompute(nx, ny, 1);
	glFinish();
	if (captured == before) {
		fprintf(out, "/* %s: no CSD job was submitted */\n", sh->name);
		return;
	}
	/* The SSBOs are told apart by size: 64 KB binding 0 (the
	 * destination), 128 KB binding 1 (the source). */
	{
		uint32_t        code_gpu = last.cfg[5] & ~0x7u, unif_gpu = last.cfg[6];
		const uint32_t *code = (const uint32_t *)cpu_of(code_gpu);
		const uint32_t *unif = (const uint32_t *)cpu_of(unif_gpu);
		unsigned        words = 0;

		fprintf(out, "/* %s: dispatched %u x %u */\n", sh->name, nx, ny);
		fprintf(out, "static const uint32_t %s_cfg[7] = {", sh->name);
		for (unsigned i = 0; i < 7; i++)
			fprintf(out, " 0x%08Xu,", (unsigned)last.cfg[i]);
		fprintf(out, " };\n");
		if (code == NULL || unif == NULL) {
			fprintf(out, "/* %s: code &%08X or uniforms &%08X not mapped */\n", sh->name,
				(unsigned)code_gpu, (unsigned)unif_gpu);
			return;
		}
		/* The code ends with the last instruction before a run of zero
		 * pairs; at most 4 KB (512 instructions). */
		for (unsigned i = 0; i < 1024; i += 2)
			if (code[i] != 0 || code[i + 1] != 0)
				words = i + 2;
		fprintf(out, "static const uint32_t %s_code[%u] = {\n", sh->name, words);
		for (unsigned i = 0; i < words; i++)
			fprintf(out, "%s0x%08Xu,%s", i % 6 == 0 ? "\t" : " ", (unsigned)code[i],
				i % 6 == 5 || i + 1 == words ? "\n" : "");
		fprintf(out, "};\n");
		/* The uniform stream: words up to the next BO boundary or 64. */
		fprintf(out, "static const v7u_t %s_unif[] = {\n", sh->name);
		for (unsigned i = 0; i < 64; i++) {
			uint32_t w = unif[i];
			unsigned k;

			for (k = 0; sh->uniforms[k] != NULL && w != MARK(k); k++)
				;
			if (sh->uniforms[k] != NULL)
				fprintf(out, "\t{ V7U_PARAM, %u },      /* %s */\n", k, sh->uniforms[k]);
			else if (bo_size_at(w) == 65536u)
				fprintf(out, "\t{ V7U_DST, 0 },\n");
			else if (bo_size_at(w) == 131072u)
				fprintf(out, "\t{ V7U_SRC, 0 },\n");
			else if (bo_containing(w) != NULL)
				fprintf(out, "\t{ V7U_CONST, 0x%08Xu },  /* in a BO of %u bytes at &%08X */\n",
					(unsigned)w, (unsigned)bo_containing(w)->size,
					(unsigned)bo_containing(w)->gpu);
			else
				fprintf(out, "\t{ V7U_CONST, 0x%08Xu },\n", (unsigned)w);
		}
		fprintf(out, "};\n\n");
	}
	glDeleteBuffers(2, buf);
	glDeleteProgram(p);
}

int main(int argc, char **argv)
{
	struct wl_display *wl;
	EGLDisplay         egl;
	EGLConfig          config;
	EGLContext         ctx;
	EGLint             n, major, minor;
	static const EGLint config_attribs[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_NONE };
	static const EGLint ctx_attribs[] = { EGL_CONTEXT_MAJOR_VERSION, 3,
					      EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE };

	out = argc > 1 ? fopen(argv[1], "w") : stdout;
	if (out == NULL)
		return 1;
	if ((wl = wl_display_connect(NULL)) == NULL) {
		fprintf(out, "/* no Wayland display */\n");
		return 1;
	}
	egl = eglGetDisplay((EGLNativeDisplayType)wl);
	if (!eglInitialize(egl, &major, &minor) || !eglBindAPI(EGL_OPENGL_ES_API) ||
	    !eglChooseConfig(egl, config_attribs, &config, 1, &n) || n < 1 ||
	    (ctx = eglCreateContext(egl, config, EGL_NO_CONTEXT, ctx_attribs)) == EGL_NO_CONTEXT ||
	    !eglMakeCurrent(egl, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
		fprintf(out, "/* no GL ES 3.1 context (0x%x) */\n", eglGetError());
		return 1;
	}
	fprintf(out, "/* v7shaders.h: made by tools/cscap on the board from shaders.h (%s; %s) */\n\n",
		(const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
	for (unsigned i = 0; shaders[i].name != NULL; i++) {
		capture(&shaders[i], 3, 1);
		/* The same again on a different grid, so that what depends on
		 * the grid (cfg 0-2 and 4) shows. */
		capture(&shaders[i], 7, 5);
	}
	fclose(out);
	return 0;
}
