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

/* glcap: the V3D 7.1 2D engine's render path (Doc.Plans.Pi5GPU 12),
 * learnt from Mesa.  Each operation is drawn by Mesa's v3d driver, GL ES
 * 3.1, into a raster (linear) render target from a raster source, both
 * buffers of the V3D module's own made through the DRM device and given
 * to EGL as dma-bufs, exactly as the engine's surfaces will be; with
 * V3D_DEBUG=clif Mesa writes each job's binning and render lists, shader
 * records, uniform streams and texture state in CLIF to stderr, from
 * which the module's own lists are written.  argv[1]: the file the
 * results of each draw are checked into (against the CPU, as v7etest). */

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl31.h>
#include <GLES2/gl2ext.h>
#include <wayland-client.h>

#ifdef ALT                      /* the second capture: what changes is a size or a parameter */
#define W 256
#define H 64
#define OFFX 7
#define OFFY 11
#define FILLC 11.0f, 22.0f, 33.0f, 44.0f
#define GA 55.0f
#define FORCE 0.0f
#define BOX 1.0f, 2.0f, 3.0f, 4.0f
#define ORG 5.0f, 6.0f
#else
#define W 128
#define H 128
#define OFFX 3
#define OFFY 5
#define FILLC 192.0f, 96.0f, 48.0f, 255.0f
#define GA 128.0f
#define FORCE 255.0f
#define BOX 36.0f, 92.0f, 36.0f, 82.0f
#define ORG 0.0f, 0.0f
#endif

struct create_bo { uint32_t size, flags, handle, offset; };
struct mmap_bo   { uint32_t handle, flags; uint64_t offset; };
struct prime     { uint32_t handle, flags; int32_t fd; };
#define IOWR_V3D(nr, t) ((3ul << 30) | ((unsigned long)sizeof(t) << 16) | ('d' << 8) | (0x40u + (nr)))
#define PRIME_HANDLE_TO_FD ((3ul << 30) | ((unsigned long)sizeof(struct prime) << 16) | ('d' << 8) | 0x2Du)
#define FOURCC(a, b, c, d) ((uint32_t)(a) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))
#define DRM_FORMAT_ABGR8888 FOURCC('A', 'B', '2', '4')   /* bytes R, G, B, A: &AABBGGRR */

static FILE *out;
static int   drm;

/* Mesa sizes an imported dma-buf by lseek(fd, 0, SEEK_END), as Linux's
 * dma-bufs answer; the V3D module's PRIME descriptors do not yet, so this
 * program answers for its own two. */
static int prime_fds[2] = { -1, -1 };
off_t __real_lseek(int fd, off_t off, int whence);
off_t __wrap_lseek(int fd, off_t off, int whence)
{
	if ((fd == prime_fds[0] || fd == prime_fds[1]) && fd >= 0)
		return whence == SEEK_END ? (off_t)(W * H * 4) + off : off;
	return __real_lseek(fd, off, whence);
}

typedef struct {
	uint32_t *cpu;
	int       fd;
	GLuint    tex;
	EGLImage  img;
} buf_t;

static PFNEGLCREATEIMAGEKHRPROC              create_image;
static PFNGLEGLIMAGETARGETTEXTURE2DOESPROC   image_target;

static int buffer(EGLDisplay egl, buf_t *b)
{
	struct create_bo c = { W * H * 4, 0, 0, 0 };
	struct mmap_bo   m = { 0, 0, 0 };
	struct prime     p = { 0, 2 /* O_RDWR */, -1 };
	EGLint           a[] = { EGL_WIDTH, W, EGL_HEIGHT, H, EGL_LINUX_DRM_FOURCC_EXT,
				 (EGLint)DRM_FORMAT_ABGR8888, EGL_DMA_BUF_PLANE0_FD_EXT, 0,
				 EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0, EGL_DMA_BUF_PLANE0_PITCH_EXT, W * 4,
				 EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, 0, EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, 0,
				 EGL_NONE };

	if (ioctl(drm, IOWR_V3D(0x02, struct create_bo), &c) != 0)
		return -1;
	m.handle = p.handle = c.handle;
	if (ioctl(drm, IOWR_V3D(0x03, struct mmap_bo), &m) != 0 ||
	    ioctl(drm, PRIME_HANDLE_TO_FD, &p) != 0)
		return -2;
	b->cpu = mmap(NULL, W * H * 4, PROT_READ | PROT_WRITE, MAP_SHARED, drm, (off_t)m.offset);
	if (b->cpu == MAP_FAILED)
		return -3;
	b->fd = p.fd;
	prime_fds[prime_fds[0] < 0 ? 0 : 1] = p.fd;
	a[7] = p.fd;
	b->img = create_image(egl, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, a);
	if (b->img == EGL_NO_IMAGE) {
		fprintf(out, "eglCreateImage: 0x%x\n", eglGetError());
		return -4;
	}
	glGenTextures(1, &b->tex);
	glBindTexture(GL_TEXTURE_2D, b->tex);
	image_target(GL_TEXTURE_2D, b->img);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	return glGetError() == GL_NO_ERROR ? 0 : -5;
}

static GLuint program(const char *vs, const char *fs)
{
	GLuint p = glCreateProgram();
	const char *src[2] = { vs, fs };
	GLenum      kind[2] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };
	char        log[2048];
	GLint       ok;

	for (int i = 0; i < 2; i++) {
		GLuint s = glCreateShader(kind[i]);

		glShaderSource(s, 1, &src[i], NULL);
		glCompileShader(s);
		glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
		if (!ok) {
			glGetShaderInfoLog(s, sizeof log, NULL, log);
			fprintf(out, "compile: %s\n", log);
			return 0;
		}
		glAttachShader(p, s);
	}
	glBindAttribLocation(p, 0, "pos");
	glLinkProgram(p);
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	if (!ok) {
		glGetProgramInfoLog(p, sizeof log, NULL, log);
		fprintf(out, "link: %s\n", log);
		return 0;
	}
	return p;
}

/* Vertices in clip space: the frame is the piece, so the quad is the
 * whole frame and the vertex shader passes them on. */
static const char *VS =
	"#version 310 es\n"
	"in vec2 pos;\n"
	"void main() { gl_Position = vec4(pos, 0.0, 1.0); }\n";

#define FSHEAD \
	"#version 310 es\n" \
	"#extension GL_EXT_shader_framebuffer_fetch : require\n" \
	"precision highp float;\n" \
	"float muld(float a, float b) { return floor(a * b / 255.0 + 0.5); }\n" \
	"vec4 over(vec4 s, vec4 d, float a) {\n" \
	"  return (vec4(muld(s.r, a), muld(s.g, a), muld(s.b, a), muld(s.a, a)) +\n" \
	"          vec4(muld(d.r, 255.0 - a), muld(d.g, 255.0 - a), muld(d.b, 255.0 - a),\n" \
	"               muld(d.a, 255.0 - a))) / 255.0;\n" \
	"}\n" \
	"vec4 bytes(vec4 c) { return floor(c * 255.0 + 0.5); }\n"

/* RT0 the destination, RT1 the source (loaded, not stored): the CPU's
 * blend exactly, from the tile buffer. */
static const char *FS_BLEND =
	FSHEAD
	"layout(location = 0) inout vec4 d;\n"
	"layout(location = 1) inout vec4 s;\n"
	"uniform float ga, force;\n"
	"void main() {\n"
	"  vec4 S = bytes(s);\n"
	"  d = over(S, bytes(d), muld(max(S.a, force), ga));\n"
	"}\n";

static const char *FS_FILL =
	FSHEAD
	"layout(location = 0) inout vec4 d;\n"
	"uniform vec4 colour;\n"     /* bytes */
	"uniform float ga;\n"
	"void main() { d = over(colour, bytes(d), ga); }\n";

/* gl_FragCoord is the frame's; org is the frame's origin in the surface. */
static const char *FS_SHADOW =
	FSHEAD
	"layout(location = 0) inout vec4 d;\n"
	"uniform vec4 box;\n"
	"uniform vec2 org;\n"
	"uniform float sz, ga;\n"
	"void main() {\n"
	"  vec2 p = floor(gl_FragCoord.xy) + org;\n"
	"  float nx = clamp(min(2.0 * p.x + 1.0 - 2.0 * box.x, 2.0 * box.y - 2.0 * p.x - 1.0), 0.0, 4.0 * sz);\n"
	"  float ny = clamp(min(2.0 * p.y + 1.0 - 2.0 * box.z, 2.0 * box.w - 2.0 * p.y - 1.0), 0.0, 4.0 * sz);\n"
	"  float den = 16.0 * sz * sz;\n"
	"  float a = min(floor((nx * ny * ga * 2.0 + den) / (2.0 * den)), 255.0);\n"
	"  d = over(vec4(0.0), bytes(d), a);\n"
	"}\n";

static void quad(void)
{
	const float v[12] = { -1, -1, 1, -1, -1, 1, 1, -1, 1, 1, -1, 1 };

	glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STREAM_DRAW);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);
	glEnableVertexAttribArray(0);
	glDrawArrays(GL_TRIANGLES, 0, 6);
}

int main(int argc, char **argv)
{
	struct wl_display *wl;
	EGLDisplay         egl;
	EGLConfig          config;
	EGLContext         ctx;
	EGLint             n, ma, mi;
	static const EGLint ca[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_NONE };
	static const EGLint xa[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1,
				     EGL_NONE };
	buf_t   d, s;
	GLuint  fbo, vbo, pf, pc, pb, ps;

	out = argc > 1 ? fopen(argv[1], "w") : stdout;
	if (out == NULL || (drm = open("/dev/dri/renderD128", O_RDWR)) < 0)
		return 1;
	if ((wl = wl_display_connect(NULL)) == NULL)
		return 2;
	egl = eglGetDisplay((EGLNativeDisplayType)wl);
	if (!eglInitialize(egl, &ma, &mi) || !eglBindAPI(EGL_OPENGL_ES_API) ||
	    !eglChooseConfig(egl, ca, &config, 1, &n) || n < 1 ||
	    (ctx = eglCreateContext(egl, config, EGL_NO_CONTEXT, xa)) == EGL_NO_CONTEXT ||
	    !eglMakeCurrent(egl, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
		fprintf(out, "no context 0x%x\n", eglGetError());
		return 3;
	}
	create_image = (PFNEGLCREATEIMAGEKHRPROC)eglGetProcAddress("eglCreateImageKHR");
	image_target = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)eglGetProcAddress("glEGLImageTargetTexture2DOES");
	if (create_image == NULL || image_target == NULL || buffer(egl, &d) != 0 || buffer(egl, &s) != 0) {
		fprintf(out, "no dma-buf images\n");
		return 4;
	}
	for (int i = 0; i < W * H; i++) {
		d.cpu[i] = 0xFF000000u | (uint32_t)i * 2654435761u >> 8;
		s.cpu[i] = (uint32_t)i * 40503u ^ 0x5A5A5A5Au;
	}
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, d.tex, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, s.tex, 0);
	{
		static const GLenum both[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };

		glDrawBuffers(2, both);
	}
	fprintf(out, "framebuffer status 0x%x\n", glCheckFramebufferStatus(GL_FRAMEBUFFER));
	glViewport(0, 0, W, H);
	glDisable(GL_BLEND);
	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	pb = program(VS, FS_BLEND);
	pf = program(VS, FS_FILL);
	ps = program(VS, FS_SHADOW);
	(void)pc;

	fprintf(stderr, "\n=== glcap: BLEND ===\n");
	glUseProgram(pb);
	glUniform1f(glGetUniformLocation(pb, "ga"), GA);
	glUniform1f(glGetUniformLocation(pb, "force"), FORCE);
	quad();
	glFinish();

	fprintf(stderr, "\n=== glcap: FILL ===\n");
	glUseProgram(pf);
	glUniform4f(glGetUniformLocation(pf, "colour"), FILLC);
	glUniform1f(glGetUniformLocation(pf, "ga"), GA);
	quad();
	glFinish();

	fprintf(stderr, "\n=== glcap: SHADOW ===\n");
	glUseProgram(ps);
	glUniform4f(glGetUniformLocation(ps, "box"), BOX);
	glUniform2f(glGetUniformLocation(ps, "org"), ORG);
	glUniform1f(glGetUniformLocation(ps, "sz"), 8.0f);
	glUniform1f(glGetUniformLocation(ps, "ga"), GA);
	quad();
	glFinish();

	fprintf(out, "done; d[0] &%08X d[30*W+40] &%08X\n", (unsigned)d.cpu[0], (unsigned)d.cpu[30 * W + 40]);
	fclose(out);
	return 0;
}
