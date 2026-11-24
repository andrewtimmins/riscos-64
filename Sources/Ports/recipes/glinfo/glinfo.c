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

/* glinfo: what Mesa offers on the WaylandServer, as eglinfo and glxinfo
 * print it: EGL's vendor, version and client APIs, then for each kind of
 * context (desktop OpenGL core 3.3 down to 3.1, desktop OpenGL in the
 * compatibility profile, OpenGL ES 3 and OpenGL ES 2) whether one can be
 * made and, if so, its GL_VENDOR, GL_RENDERER, GL_VERSION and
 * GL_SHADING_LANGUAGE_VERSION.  Nothing is shown on the screen: the
 * contexts are made current without a surface (EGL_KHR_surfaceless_context)
 * or, failing that, on a 16x16 wl_surface that is never given a role.
 *
 *   glinfo [-v]
 *
 *   -v   also EGL's extensions and each context's GL extensions
 *
 * The exit status is 0 if at least one context was made.
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <wayland-client.h>
#include <wayland-egl.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

/* The few GL names used, so that no one API's header is needed for both. */
typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef unsigned char GLubyte;
#define GL_VENDOR                   0x1F00
#define GL_RENDERER                 0x1F01
#define GL_VERSION                  0x1F02
#define GL_EXTENSIONS               0x1F03
#define GL_SHADING_LANGUAGE_VERSION 0x8B8C
#define GL_NUM_EXTENSIONS           0x821D
#define GL_CONTEXT_PROFILE_MASK     0x9126
#define GL_MAX_TEXTURE_SIZE         0x0D33

typedef const GLubyte *(*get_string_fn)(GLenum);
typedef const GLubyte *(*get_stringi_fn)(GLenum, GLuint);
typedef void (*get_integerv_fn)(GLenum, GLint *);
typedef GLenum (*get_error_fn)(void);

static struct wl_compositor *compositor;

static void registry_global(void *data, struct wl_registry *registry, uint32_t name,
                            const char *interface, uint32_t version)
{
  (void)data; (void)version;
  if (strcmp(interface, wl_compositor_interface.name) == 0)
    compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 1);
}

static void registry_global_remove(void *data, struct wl_registry *registry, uint32_t name)
{
  (void)data; (void)registry; (void)name;
}

static const struct wl_registry_listener registry_listener = {
  registry_global, registry_global_remove
};

static EGLDisplay egl;
static int surfaceless, verbose;
static struct wl_surface *wsurface;
static struct wl_egl_window *wwindow;

struct kind {
  const char *title;
  EGLenum api;
  EGLint renderable;
  EGLint attribs[9];
};

/* EGL 1.5's names (EGL_CONTEXT_MAJOR_VERSION and the rest) are the same
 * numbers as EGL_KHR_create_context's. */
static const struct kind kinds[] = {
  { "OpenGL core profile 3.3", EGL_OPENGL_API, EGL_OPENGL_BIT,
    { EGL_CONTEXT_MAJOR_VERSION_KHR, 3, EGL_CONTEXT_MINOR_VERSION_KHR, 3,
      EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR, EGL_NONE } },
  { "OpenGL core profile 3.2", EGL_OPENGL_API, EGL_OPENGL_BIT,
    { EGL_CONTEXT_MAJOR_VERSION_KHR, 3, EGL_CONTEXT_MINOR_VERSION_KHR, 2,
      EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR, EGL_NONE } },
  { "OpenGL 3.1", EGL_OPENGL_API, EGL_OPENGL_BIT,
    { EGL_CONTEXT_MAJOR_VERSION_KHR, 3, EGL_CONTEXT_MINOR_VERSION_KHR, 1, EGL_NONE } },
  { "OpenGL compatibility profile", EGL_OPENGL_API, EGL_OPENGL_BIT,
    { EGL_NONE } },
  { "OpenGL ES 3", EGL_OPENGL_ES_API, EGL_OPENGL_ES3_BIT_KHR,
    { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE } },
  { "OpenGL ES 2", EGL_OPENGL_ES_API, EGL_OPENGL_ES2_BIT,
    { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE } },
};

static const char *str(const GLubyte *s)
{
  return s ? (const char *)s : "(none)";
}

/* One kind of context: made, current, its strings printed, destroyed.
 * Returns 1 if it was made. */
static int try_kind(const struct kind *k)
{
  EGLint config_attribs[] = {
    EGL_SURFACE_TYPE, surfaceless ? 0 : EGL_WINDOW_BIT,
    EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
    EGL_RENDERABLE_TYPE, k->renderable,
    EGL_NONE
  };
  EGLConfig config;
  EGLint n = 0;

  printf("\n%s:\n", k->title);
  if (!eglBindAPI(k->api)) {
    printf("  not offered (eglBindAPI 0x%x)\n", eglGetError());
    return 0;
  }
  if (!eglChooseConfig(egl, config_attribs, &config, 1, &n) || n < 1) {
    printf("  no EGL config (0x%x)\n", eglGetError());
    return 0;
  }
  EGLContext ctx = eglCreateContext(egl, config, EGL_NO_CONTEXT, k->attribs);
  if (ctx == EGL_NO_CONTEXT) {
    printf("  not offered (eglCreateContext 0x%x)\n", eglGetError());
    return 0;
  }
  EGLSurface surf = EGL_NO_SURFACE;
  if (!surfaceless) {
    surf = eglCreateWindowSurface(egl, config, (EGLNativeWindowType)wwindow, NULL);
    if (surf == EGL_NO_SURFACE) {
      printf("  no surface (eglCreateWindowSurface 0x%x)\n", eglGetError());
      eglDestroyContext(egl, ctx);
      return 0;
    }
  }
  if (!eglMakeCurrent(egl, surf, surf, ctx)) {
    printf("  could not be made current (eglMakeCurrent 0x%x)\n", eglGetError());
    if (surf != EGL_NO_SURFACE) eglDestroySurface(egl, surf);
    eglDestroyContext(egl, ctx);
    return 0;
  }

  get_string_fn get_string = (get_string_fn)eglGetProcAddress("glGetString");
  get_stringi_fn get_stringi = (get_stringi_fn)eglGetProcAddress("glGetStringi");
  get_integerv_fn get_integerv = (get_integerv_fn)eglGetProcAddress("glGetIntegerv");
  get_error_fn get_error = (get_error_fn)eglGetProcAddress("glGetError");
  if (!get_string || !get_integerv) {
    printf("  no glGetString through eglGetProcAddress\n");
  } else {
    GLint max_texture = 0, profile = 0;
    printf("  GL_VENDOR                   = %s\n", str(get_string(GL_VENDOR)));
    printf("  GL_RENDERER                 = %s\n", str(get_string(GL_RENDERER)));
    printf("  GL_VERSION                  = %s\n", str(get_string(GL_VERSION)));
    printf("  GL_SHADING_LANGUAGE_VERSION = %s\n", str(get_string(GL_SHADING_LANGUAGE_VERSION)));
    get_integerv(GL_MAX_TEXTURE_SIZE, &max_texture);
    printf("  GL_MAX_TEXTURE_SIZE         = %d\n", max_texture);
    if (k->api == EGL_OPENGL_API) {
      get_integerv(GL_CONTEXT_PROFILE_MASK, &profile);
      if (get_error) get_error();      /* not known before 3.2 */
      printf("  GL_CONTEXT_PROFILE_MASK     = 0x%x\n", profile);
    }
    if (verbose) {
      GLint count = 0;
      if (get_stringi) {
        get_integerv(GL_NUM_EXTENSIONS, &count);
        if (get_error && get_error() != 0) count = 0;
      }
      if (count > 0) {
        printf("  GL_EXTENSIONS (%d):\n", count);
        for (GLint i = 0; i < count; i++)
          printf("    %s\n", str(get_stringi(GL_EXTENSIONS, (GLuint)i)));
      } else {
        printf("  GL_EXTENSIONS = %s\n", str(get_string(GL_EXTENSIONS)));
      }
    }
  }

  eglMakeCurrent(egl, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  if (surf != EGL_NO_SURFACE) eglDestroySurface(egl, surf);
  eglDestroyContext(egl, ctx);
  return 1;
}

int main(int argc, char **argv)
{
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-v") == 0) verbose = 1;
    else {
      fprintf(stderr, "usage: glinfo [-v]\n");
      return 2;
    }
  }

  struct wl_display *display = wl_display_connect(NULL);
  if (!display) { fprintf(stderr, "glinfo: no Wayland display (%s)\n", strerror(errno)); return 1; }
  struct wl_registry *registry = wl_display_get_registry(display);
  wl_registry_add_listener(registry, &registry_listener, NULL);
  wl_display_roundtrip(display);

  egl = eglGetDisplay((EGLNativeDisplayType)display);
  EGLint major, minor;
  if (egl == EGL_NO_DISPLAY || !eglInitialize(egl, &major, &minor)) {
    fprintf(stderr, "glinfo: eglInitialize failed (0x%x)\n", eglGetError());
    return 1;
  }
  const char *exts = eglQueryString(egl, EGL_EXTENSIONS);
  printf("EGL_VERSION     = %s (%d.%d)\n", eglQueryString(egl, EGL_VERSION), major, minor);
  printf("EGL_VENDOR      = %s\n", eglQueryString(egl, EGL_VENDOR));
  printf("EGL_CLIENT_APIS = %s\n", eglQueryString(egl, EGL_CLIENT_APIS));
  if (verbose) printf("EGL_EXTENSIONS  = %s\n", exts ? exts : "(none)");

  surfaceless = exts && strstr(exts, "EGL_KHR_surfaceless_context") != NULL;
  if (!surfaceless) {
    if (!compositor) { fprintf(stderr, "glinfo: no wl_compositor\n"); return 1; }
    wsurface = wl_compositor_create_surface(compositor);
    wwindow = wl_egl_window_create(wsurface, 16, 16);
  }
  printf("Contexts made %s\n", surfaceless ? "without a surface" : "on a 16x16 window surface");

  int made = 0;
  for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
    made += try_kind(&kinds[i]);

  eglTerminate(egl);
  if (wwindow) wl_egl_window_destroy(wwindow);
  if (wsurface) wl_surface_destroy(wsurface);
  wl_display_disconnect(display);
  return made ? 0 : 1;
}
