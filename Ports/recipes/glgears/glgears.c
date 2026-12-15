/* Copyright 2026 RISC OS Developments Ltd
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

/* glgears: the three gears of Brian Paul's glxgears/es2gears, written
 * again for OpenGL ES 2 (or desktop OpenGL 2.1 with -gl) on EGL and a
 * Wayland xdg_toplevel, to show Mesa on the WaylandServer
 * (Doc.Plans.GPU c).  The gear shapes follow glxgears' gear() (inner and
 * outer radius, width, teeth, tooth depth); the drawing is per-vertex
 * lit triangles from one vertex buffer per gear.
 *
 *   glgears [-info] [-gl] [-nosync] [-seconds N] [-size WxH]
 *
 *   -info      print EGL and GL vendor, renderer, version, extensions
 *   -gl        desktop OpenGL (EGL_OPENGL_API) instead of OpenGL ES 2
 *   -nosync    eglSwapInterval 0: draw as fast as the CPU can
 *   -seconds N stop after N seconds (default: until the window is closed)
 *   -size WxH  window size (default 300x300)
 *
 * Every 5 seconds it prints "N frames in T seconds = F FPS" as glxgears,
 * with the time a frame took to draw (glFinish after the drawing: the
 * renderer's share) and to present (eglSwapBuffers: the copy to the
 * Wayland buffer, the commit and any wait for a free buffer).
 */

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <wayland-client.h>
#include <wayland-egl.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>

#include "xdg-shell-client-protocol.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* --- Wayland ---------------------------------------------------------- */

static struct wl_display *display;
static struct wl_compositor *compositor;
static struct xdg_wm_base *wm_base;
static struct wl_surface *surface;
static struct xdg_surface *xsurface;
static struct xdg_toplevel *toplevel;
static struct wl_egl_window *egl_window;
static int width = 300, height = 300, configured, running = 1;

static void wm_base_ping(void *data, struct xdg_wm_base *b, uint32_t serial)
{
  (void)data;
  xdg_wm_base_pong(b, serial);
}
static const struct xdg_wm_base_listener wm_base_listener = { wm_base_ping };

static void registry_global(void *data, struct wl_registry *r, uint32_t name,
                            const char *iface, uint32_t version)
{
  (void)data; (void)version;
  if (strcmp(iface, wl_compositor_interface.name) == 0)
    compositor = wl_registry_bind(r, name, &wl_compositor_interface, 1);
  else if (strcmp(iface, xdg_wm_base_interface.name) == 0) {
    wm_base = wl_registry_bind(r, name, &xdg_wm_base_interface, 1);
    xdg_wm_base_add_listener(wm_base, &wm_base_listener, NULL);
  }
}
static void registry_remove(void *data, struct wl_registry *r, uint32_t name)
{
  (void)data; (void)r; (void)name;
}
static const struct wl_registry_listener registry_listener = {
  registry_global, registry_remove
};

static void xsurface_configure(void *data, struct xdg_surface *s, uint32_t serial)
{
  (void)data;
  xdg_surface_ack_configure(s, serial);
  configured = 1;
}
static const struct xdg_surface_listener xsurface_listener = { xsurface_configure };

static void toplevel_configure(void *data, struct xdg_toplevel *t, int32_t w, int32_t h,
                               struct wl_array *states)
{
  (void)data; (void)t; (void)states;
  if (w > 0 && h > 0 && (w != width || h != height)) {
    width = w; height = h;
    if (egl_window) wl_egl_window_resize(egl_window, width, height, 0, 0);
  }
}
static void toplevel_close(void *data, struct xdg_toplevel *t)
{
  (void)data; (void)t;
  running = 0;
}
static const struct xdg_toplevel_listener toplevel_listener = {
  toplevel_configure, toplevel_close, NULL, NULL
};

/* --- matrices (column major, as GL takes them) ------------------------ */

static void mat_identity(float *m)
{
  memset(m, 0, 16 * sizeof *m);
  m[0] = m[5] = m[10] = m[15] = 1;
}
static void mat_mul(float *m, const float *n)   /* m = m * n */
{
  float t[16];
  for (int c = 0; c < 4; c++)
    for (int r = 0; r < 4; r++) {
      float s = 0;
      for (int k = 0; k < 4; k++) s += m[k * 4 + r] * n[c * 4 + k];
      t[c * 4 + r] = s;
    }
  memcpy(m, t, sizeof t);
}
static void mat_translate(float *m, float x, float y, float z)
{
  float t[16];
  mat_identity(t);
  t[12] = x; t[13] = y; t[14] = z;
  mat_mul(m, t);
}
static void mat_rotate(float *m, float deg, float x, float y, float z)
{
  float a = deg * (float)M_PI / 180, c = cosf(a), s = sinf(a), r[16];
  float l = sqrtf(x * x + y * y + z * z);
  x /= l; y /= l; z /= l;
  mat_identity(r);
  r[0] = x * x * (1 - c) + c;     r[4] = x * y * (1 - c) - z * s; r[8] = x * z * (1 - c) + y * s;
  r[1] = y * x * (1 - c) + z * s; r[5] = y * y * (1 - c) + c;     r[9] = y * z * (1 - c) - x * s;
  r[2] = x * z * (1 - c) - y * s; r[6] = y * z * (1 - c) + x * s; r[10] = z * z * (1 - c) + c;
  mat_mul(m, r);
}
static void mat_frustum(float *m, float l, float r, float b, float t, float n, float f)
{
  memset(m, 0, 16 * sizeof *m);
  m[0] = 2 * n / (r - l);
  m[5] = 2 * n / (t - b);
  m[8] = (r + l) / (r - l);
  m[9] = (t + b) / (t - b);
  m[10] = -(f + n) / (f - n);
  m[11] = -1;
  m[14] = -2 * f * n / (f - n);
}

/* --- gears ------------------------------------------------------------ */

struct gear { GLuint vbo; int count; };
static struct gear gears[3];
static float *verts;          /* x y z nx ny nz, while one gear is made */
static int nverts, maxverts;

static void vert(float x, float y, float z, float nx, float ny, float nz)
{
  if (nverts == maxverts) {
    maxverts = maxverts ? maxverts * 2 : 1024;
    verts = realloc(verts, (size_t)maxverts * 6 * sizeof *verts);
    if (!verts) { fprintf(stderr, "glgears: out of memory\n"); exit(1); }
  }
  float *v = verts + nverts++ * 6;
  v[0] = x; v[1] = y; v[2] = z; v[3] = nx; v[4] = ny; v[5] = nz;
}
/* A flat quad a b c d (in order round it) with normal n, as two triangles. */
static void quad(const float *a, const float *b, const float *c, const float *d,
                 float nx, float ny, float nz)
{
  vert(a[0], a[1], a[2], nx, ny, nz); vert(b[0], b[1], b[2], nx, ny, nz);
  vert(c[0], c[1], c[2], nx, ny, nz);
  vert(a[0], a[1], a[2], nx, ny, nz); vert(c[0], c[1], c[2], nx, ny, nz);
  vert(d[0], d[1], d[2], nx, ny, nz);
}

/* glxgears' gear(): the same points, as triangles with face normals. */
static void make_gear(struct gear *g, float inner, float outer, float w, int teeth, float depth)
{
  float r0 = inner, r1 = outer - depth / 2, r2 = outer + depth / 2;
  float da = 2 * (float)M_PI / teeth / 4;
  nverts = 0;
  for (int i = 0; i < teeth; i++) {
    float a = i * 2 * (float)M_PI / teeth;
    float c0 = cosf(a), s0 = sinf(a), c1 = cosf(a + da), s1 = sinf(a + da);
    float c2 = cosf(a + 2 * da), s2 = sinf(a + 2 * da), c3 = cosf(a + 3 * da), s3 = sinf(a + 3 * da);
    float c4 = cosf(a + 4 * da), s4 = sinf(a + 4 * da);
    for (int side = 0; side < 2; side++) {
      float z = side ? -w / 2 : w / 2, nz = side ? -1 : 1;
      /* the face between the hole and the tooth roots, and the tooth */
      float p0[3] = { r0 * c0, r0 * s0, z }, p1[3] = { r1 * c0, r1 * s0, z };
      float p2[3] = { r1 * c3, r1 * s3, z }, p3[3] = { r0 * c3, r0 * s3, z };
      float p4[3] = { r1 * c4, r1 * s4, z }, p5[3] = { r0 * c4, r0 * s4, z };
      float t1[3] = { r2 * c1, r2 * s1, z }, t2[3] = { r2 * c2, r2 * s2, z };
      if (side) {
        quad(p0, p3, p2, p1, 0, 0, nz); quad(p3, p5, p4, p2, 0, 0, nz);
        quad(p1, p2, t2, t1, 0, 0, nz);
      } else {
        quad(p0, p1, p2, p3, 0, 0, nz); quad(p3, p2, p4, p5, 0, 0, nz);
        quad(p1, t1, t2, p2, 0, 0, nz);
      }
    }
    /* the outward faces of the tooth, front to back */
    float hw = w / 2;
    float o[6][2] = { { r1 * c0, r1 * s0 }, { r2 * c1, r2 * s1 }, { r2 * c2, r2 * s2 },
                      { r1 * c3, r1 * s3 }, { r1 * c4, r1 * s4 } };
    for (int k = 0; k < 4; k++) {
      float *u = o[k], *v = o[k + 1];
      float dx = v[0] - u[0], dy = v[1] - u[1], l = sqrtf(dx * dx + dy * dy);
      float a0[3] = { u[0], u[1], hw }, a1[3] = { v[0], v[1], hw };
      float b1[3] = { v[0], v[1], -hw }, b0[3] = { u[0], u[1], -hw };
      quad(a0, b0, b1, a1, dy / l, -dx / l, 0);
    }
    /* the inside of the hole */
    float h0[3] = { r0 * c0, r0 * s0, hw }, h1[3] = { r0 * c4, r0 * s4, hw };
    float h2[3] = { r0 * c4, r0 * s4, -hw }, h3[3] = { r0 * c0, r0 * s0, -hw };
    float mc = cosf(a + 2 * da), ms = sinf(a + 2 * da);
    quad(h0, h1, h2, h3, -mc, -ms, 0);
  }
  glGenBuffers(1, &g->vbo);
  glBindBuffer(GL_ARRAY_BUFFER, g->vbo);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)nverts * 6 * sizeof *verts, verts, GL_STATIC_DRAW);
  g->count = nverts;
}

static const char *vs_body =
  "attribute vec3 position;\n"
  "attribute vec3 normal;\n"
  "uniform mat4 mvp;\n"
  "uniform mat4 normal_matrix;\n"
  "uniform vec4 light;\n"
  "uniform vec4 colour;\n"
  "varying vec4 lit;\n"
  "void main() {\n"
  "  vec3 n = normalize(vec3(normal_matrix * vec4(normal, 0.0)));\n"
  "  float d = max(dot(n, normalize(light.xyz)), 0.0);\n"
  "  lit = vec4(colour.rgb * (0.2 + 0.8 * d), 1.0);\n"
  "  gl_Position = mvp * vec4(position, 1.0);\n"
  "}\n";
static const char *fs_body =
  "varying vec4 lit;\n"
  "void main() { gl_FragColor = lit; }\n";

static GLuint program;
static GLint u_mvp, u_normal, u_light, u_colour;

static GLuint shader(GLenum type, int desktop, const char *body)
{
  const char *src[2] = { desktop ? "#version 120\n" : "#version 100\nprecision mediump float;\n", body };
  GLuint s = glCreateShader(type);
  glShaderSource(s, 2, src, NULL);
  glCompileShader(s);
  GLint ok;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[1000];
    glGetShaderInfoLog(s, sizeof log, NULL, log);
    fprintf(stderr, "glgears: shader: %s\n", log);
    exit(1);
  }
  return s;
}

static void gl_init(int desktop)
{
  program = glCreateProgram();
  glAttachShader(program, shader(GL_VERTEX_SHADER, desktop, vs_body));
  glAttachShader(program, shader(GL_FRAGMENT_SHADER, desktop, fs_body));
  glBindAttribLocation(program, 0, "position");
  glBindAttribLocation(program, 1, "normal");
  glLinkProgram(program);
  GLint ok;
  glGetProgramiv(program, GL_LINK_STATUS, &ok);
  if (!ok) { fprintf(stderr, "glgears: link failed\n"); exit(1); }
  glUseProgram(program);
  u_mvp = glGetUniformLocation(program, "mvp");
  u_normal = glGetUniformLocation(program, "normal_matrix");
  u_light = glGetUniformLocation(program, "light");
  u_colour = glGetUniformLocation(program, "colour");
  glUniform4f(u_light, 5, 5, 10, 0);
  glEnable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);
  make_gear(&gears[0], 1.0f, 4.0f, 1.0f, 20, 0.7f);
  make_gear(&gears[1], 0.5f, 2.0f, 2.0f, 10, 0.7f);
  make_gear(&gears[2], 1.3f, 2.0f, 0.5f, 10, 0.7f);
  free(verts);
}

static void draw_gear(const struct gear *g, const float *view, const float *proj,
                      float x, float y, float angle, const float *colour)
{
  float model[16], mvp[16];
  memcpy(model, view, sizeof model);
  mat_translate(model, x, y, 0);
  mat_rotate(model, angle, 0, 0, 1);
  memcpy(mvp, proj, sizeof mvp);
  mat_mul(mvp, model);
  glUniformMatrix4fv(u_mvp, 1, GL_FALSE, mvp);
  /* rotations and translations only: the model-view is its own normal matrix */
  glUniformMatrix4fv(u_normal, 1, GL_FALSE, model);
  glUniform4fv(u_colour, 1, colour);
  glBindBuffer(GL_ARRAY_BUFFER, g->vbo);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)(3 * sizeof(float)));
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glDrawArrays(GL_TRIANGLES, 0, g->count);
}

static void draw(float angle)
{
  static const float red[4] = { 0.8f, 0.1f, 0.0f, 1 }, green[4] = { 0.0f, 0.8f, 0.2f, 1 },
                     blue[4] = { 0.2f, 0.2f, 1.0f, 1 };
  float proj[16], view[16], h = (float)height / (float)width;
  glViewport(0, 0, width, height);
  mat_frustum(proj, -1, 1, -h, h, 5, 60);
  mat_identity(view);
  mat_translate(view, 0, 0, -40);
  mat_rotate(view, 20, 1, 0, 0);
  mat_rotate(view, 30, 0, 1, 0);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  draw_gear(&gears[0], view, proj, -3.0f, -2.0f, angle, red);
  draw_gear(&gears[1], view, proj, 3.1f, -2.0f, -2 * angle - 9, green);
  draw_gear(&gears[2], view, proj, -3.1f, 4.2f, -2 * angle - 25, blue);
}

static double now(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
  int info = 0, desktop = 0, nosync = 0;
  double seconds = 0;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-info") == 0) info = 1;
    else if (strcmp(argv[i], "-gl") == 0) desktop = 1;
    else if (strcmp(argv[i], "-nosync") == 0) nosync = 1;
    else if (strcmp(argv[i], "-seconds") == 0 && i + 1 < argc) seconds = atof(argv[++i]);
    else if (strcmp(argv[i], "-size") == 0 && i + 1 < argc) {
      if (sscanf(argv[++i], "%dx%d", &width, &height) != 2 || width < 16 || height < 16) {
        fprintf(stderr, "glgears: -size WxH\n");
        return 2;
      }
    } else {
      fprintf(stderr, "usage: glgears [-info] [-gl] [-nosync] [-seconds N] [-size WxH]\n");
      return 2;
    }
  }

  display = wl_display_connect(NULL);
  if (!display) { fprintf(stderr, "glgears: no Wayland display (%s)\n", strerror(errno)); return 1; }
  struct wl_registry *registry = wl_display_get_registry(display);
  wl_registry_add_listener(registry, &registry_listener, NULL);
  wl_display_roundtrip(display);
  if (!compositor || !wm_base) { fprintf(stderr, "glgears: no wl_compositor or xdg_wm_base\n"); return 1; }

  EGLDisplay egl = eglGetDisplay((EGLNativeDisplayType)display);
  EGLint major, minor;
  if (egl == EGL_NO_DISPLAY || !eglInitialize(egl, &major, &minor)) {
    fprintf(stderr, "glgears: eglInitialize failed (0x%x)\n", eglGetError());
    return 1;
  }
  if (!eglBindAPI(desktop ? EGL_OPENGL_API : EGL_OPENGL_ES_API)) {
    fprintf(stderr, "glgears: eglBindAPI failed (0x%x)\n", eglGetError());
    return 1;
  }
  const EGLint config_attribs[] = {
    EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
    EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16,
    EGL_RENDERABLE_TYPE, desktop ? EGL_OPENGL_BIT : EGL_OPENGL_ES2_BIT,
    EGL_NONE
  };
  EGLConfig config;
  EGLint n = 0;
  if (!eglChooseConfig(egl, config_attribs, &config, 1, &n) || n < 1) {
    fprintf(stderr, "glgears: no EGL config (0x%x)\n", eglGetError());
    return 1;
  }
  const EGLint es_attribs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
  EGLContext ctx = eglCreateContext(egl, config, EGL_NO_CONTEXT, desktop ? NULL : es_attribs);
  if (ctx == EGL_NO_CONTEXT) {
    fprintf(stderr, "glgears: eglCreateContext failed (0x%x)\n", eglGetError());
    return 1;
  }

  surface = wl_compositor_create_surface(compositor);
  xsurface = xdg_wm_base_get_xdg_surface(wm_base, surface);
  xdg_surface_add_listener(xsurface, &xsurface_listener, NULL);
  toplevel = xdg_surface_get_toplevel(xsurface);
  xdg_toplevel_add_listener(toplevel, &toplevel_listener, NULL);
  xdg_toplevel_set_title(toplevel, desktop ? "GLGears (OpenGL)" : "GLGears (OpenGL ES 2)");
  xdg_toplevel_set_app_id(toplevel, "glgears");
  wl_surface_commit(surface);
  while (!configured && wl_display_dispatch(display) != -1)
    ;
  egl_window = wl_egl_window_create(surface, width, height);
  EGLSurface esurf = eglCreateWindowSurface(egl, config, (EGLNativeWindowType)egl_window, NULL);
  if (esurf == EGL_NO_SURFACE) {
    fprintf(stderr, "glgears: eglCreateWindowSurface failed (0x%x)\n", eglGetError());
    return 1;
  }
  if (!eglMakeCurrent(egl, esurf, esurf, ctx)) {
    fprintf(stderr, "glgears: eglMakeCurrent failed (0x%x)\n", eglGetError());
    return 1;
  }
  eglSwapInterval(egl, nosync ? 0 : 1);

  if (info) {
    printf("EGL_VERSION     = %s (%d.%d)\n", eglQueryString(egl, EGL_VERSION), major, minor);
    printf("EGL_VENDOR      = %s\n", eglQueryString(egl, EGL_VENDOR));
    printf("EGL_CLIENT_APIS = %s\n", eglQueryString(egl, EGL_CLIENT_APIS));
    printf("EGL_EXTENSIONS  = %s\n", eglQueryString(egl, EGL_EXTENSIONS));
    printf("GL_RENDERER     = %s\n", (const char *)glGetString(GL_RENDERER));
    printf("GL_VERSION      = %s\n", (const char *)glGetString(GL_VERSION));
    printf("GL_VENDOR       = %s\n", (const char *)glGetString(GL_VENDOR));
    printf("GL_SHADING_LANGUAGE_VERSION = %s\n",
           (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION));
    printf("GL_EXTENSIONS   = %s\n", (const char *)glGetString(GL_EXTENSIONS));
    fflush(stdout);
  }

  gl_init(desktop);
  double start = now(), t0 = start, drawing = 0, presenting = 0;
  int frames = 0;
  while (running) {
    double t = now();
    if (seconds > 0 && t - start >= seconds) break;
    draw((float)fmod((t - start) * 70.0, 360.0));   /* 70 degrees a second, as es2gears */
    glFinish();
    double t1 = now();
    drawing += t1 - t;
    int swapped = eglSwapBuffers(egl, esurf);
    presenting += now() - t1;
    if (!swapped) {
      fprintf(stderr, "glgears: eglSwapBuffers failed (0x%x)\n", eglGetError());
      break;
    }
    if (wl_display_dispatch_pending(display) == -1) break;
    frames++;
    t = now();
    if (t - t0 >= 5.0) {
      printf("%d frames in %.1f seconds = %.3f FPS (draw %.1f ms, present %.1f ms a frame)\n",
             frames, t - t0, frames / (t - t0), drawing * 1000 / frames, presenting * 1000 / frames);
      fflush(stdout);
      t0 = t; frames = 0; drawing = presenting = 0;
    }
  }

  eglMakeCurrent(egl, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  eglDestroySurface(egl, esurf);
  eglDestroyContext(egl, ctx);
  eglTerminate(egl);
  wl_egl_window_destroy(egl_window);
  xdg_toplevel_destroy(toplevel);
  xdg_surface_destroy(xsurface);
  wl_surface_destroy(surface);
  wl_display_disconnect(display);
  return 0;
}
