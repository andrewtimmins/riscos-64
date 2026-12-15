/* glxegl.c: libglxegl.so, GLX for X programs on RiscOS-64, on our EGL.
 *
 * An X program here draws through the WaylandServer's Xwayland, which has
 * no GLX extension (it runs -shm: no glamor, no DRI3), and the glX* names
 * in our libGL.so.1 are stubs that fail (recipes/mesa gl/mkgl.py), so a
 * program whose toolkit knows only GLX had no OpenGL at all: KiCad's
 * canvases (Debian's wxWidgets has the GLX wxGLCanvas alone, and its GLEW
 * is the GLX one) fell back to Cairo with a row of messages (08/12/2026).
 *
 * Here GLX is real, as far as a program can tell:
 *   - a context is an EGL context of Mesa's on the GPU, through GBM on the
 *     DRM render node (/dev/dri/renderD128: Panfrost, vc4), desktop OpenGL;
 *   - a drawable (an X window) has a GBM surface of the window's size for
 *     its back buffer, made again when the window's size changes;
 *   - glXSwapBuffers reads the back buffer (glReadPixels) and puts it in
 *     the window with XPutImage.  The GPU draws; one copy per frame goes
 *     through the X connection.  (Not XShmPutImage: plain XPutImage first.)
 * The GL entry points themselves are libGL.so.1's, which follow whatever
 * context is current.
 *
 * In !UnixGUI.lib (mkappsunix), preloaded by the launcher for every program
 * it starts on X, so its glX* come before libGL.so.1's stubs; to be folded
 * into recipes/mesa's libGL in place of the stubs when Mesa is next built.  It names no header of X, EGL or GBM and
 * links none of their libraries: the few declarations it needs are below,
 * and the functions are found in the running program (which has libX11
 * loaded, being an X program) or by dlopen.  If the GPU cannot be had,
 * glXQueryExtension says False, as the stubs did.
 *
 * GLXEGL_DEBUG=1 says on stderr what it does; GLXEGL_DEVICE names another
 * DRM node.  tkicad, 08/12/2026. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ---- X, as much as is used ------------------------------------------ */
typedef struct _XDisplay Display;
typedef unsigned long XID;
typedef struct {
    void *visual; unsigned long visualid; int screen, depth, c_class;
    unsigned long red_mask, green_mask, blue_mask; int colormap_size, bits_per_rgb;
} XVisualInfo;
#define TrueColor 4
#define ZPixmap 2

/* ---- EGL and GBM, as much as is used -------------------------------- */
typedef void *EGLDisplay, *EGLConfig, *EGLContext, *EGLSurface;
typedef int EGLint;
#define EGL_PLATFORM_GBM_KHR 0x31D7
#define EGL_OPENGL_API 0x30A2
#define EGL_NONE 0x3038
#define EGL_SURFACE_TYPE 0x3033
#define EGL_WINDOW_BIT 4
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_BIT 8
#define EGL_RED_SIZE 0x3024
#define EGL_GREEN_SIZE 0x3023
#define EGL_BLUE_SIZE 0x3022
#define EGL_ALPHA_SIZE 0x3021
#define EGL_DEPTH_SIZE 0x3025
#define EGL_STENCIL_SIZE 0x3026
#define EGL_NATIVE_VISUAL_ID 0x302E
#define EGL_CONTEXT_MAJOR_VERSION 0x3098
#define EGL_CONTEXT_MINOR_VERSION 0x30FB
#define EGL_CONTEXT_OPENGL_PROFILE_MASK 0x30FD
#define EGL_CONTEXT_FLAGS_KHR 0x30FC
#define GBM_FORMAT_XRGB8888 0x34325258
#define GBM_FORMAT_ARGB8888 0x34325241
#define GBM_BO_USE_RENDERING 4

/* ---- GLX's numbers --------------------------------------------------- */
#define GLX_USE_GL 1
#define GLX_BUFFER_SIZE 2
#define GLX_LEVEL 3
#define GLX_RGBA 4
#define GLX_DOUBLEBUFFER 5
#define GLX_STEREO 6
#define GLX_AUX_BUFFERS 7
#define GLX_RED_SIZE 8
#define GLX_GREEN_SIZE 9
#define GLX_BLUE_SIZE 10
#define GLX_ALPHA_SIZE 11
#define GLX_DEPTH_SIZE 12
#define GLX_STENCIL_SIZE 13
#define GLX_ACCUM_RED_SIZE 14
#define GLX_ACCUM_GREEN_SIZE 15
#define GLX_ACCUM_BLUE_SIZE 16
#define GLX_ACCUM_ALPHA_SIZE 17
#define GLX_BAD_ATTRIBUTE 2
#define GLX_BAD_VISUAL 4
#define GLX_BAD_VALUE 6
#define GLX_VENDOR 1
#define GLX_VERSION 2
#define GLX_EXTENSIONS 3
#define GLX_CONFIG_CAVEAT 0x20
#define GLX_X_VISUAL_TYPE 0x22
#define GLX_TRANSPARENT_TYPE 0x23
#define GLX_NONE 0x8000
#define GLX_TRUE_COLOR 0x8002
#define GLX_VISUAL_ID 0x800B
#define GLX_SCREEN 0x800C
#define GLX_DRAWABLE_TYPE 0x8010
#define GLX_RENDER_TYPE 0x8011
#define GLX_X_RENDERABLE 0x8012
#define GLX_FBCONFIG_ID 0x8013
#define GLX_RGBA_TYPE 0x8014
#define GLX_MAX_PBUFFER_WIDTH 0x8016
#define GLX_MAX_PBUFFER_HEIGHT 0x8017
#define GLX_MAX_PBUFFER_PIXELS 0x8018
#define GLX_WIDTH 0x801D
#define GLX_HEIGHT 0x801E
#define GLX_SAMPLE_BUFFERS 100000
#define GLX_SAMPLES 100001
#define GLX_WINDOW_BIT 1
#define GLX_RGBA_BIT 1
#define GLX_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define GLX_CONTEXT_MINOR_VERSION_ARB 0x2092
#define GLX_CONTEXT_FLAGS_ARB 0x2094
#define GLX_CONTEXT_PROFILE_MASK_ARB 0x9126
#define GLX_SWAP_INTERVAL_EXT 0x20F1
#define GLX_MAX_SWAP_INTERVAL_EXT 0x20F2

/* ---- GL's numbers, for the read-back --------------------------------- */
#define GL_BACK 0x0405
#define GL_BGRA 0x80E1
#define GL_UNSIGNED_BYTE 0x1401
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_PACK_ROW_LENGTH 0x0D02
#define GL_PACK_SKIP_ROWS 0x0D03
#define GL_PACK_SKIP_PIXELS 0x0D04
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_PIXEL_PACK_BUFFER 0x88EB
#define GL_PIXEL_PACK_BUFFER_BINDING 0x88ED
#define GL_READ_BUFFER 0x0C02

#define PUBLIC __attribute__((visibility("default")))

/* One kind of frame buffer is offered, in two guises (with and without
 * alpha asked for): 8 bits a colour, 24 of depth, 8 of stencil, double
 * buffered, the X screen's 24-bit TrueColor visual. */
struct config { int id, alpha; };
static struct config configs[2] = { { 1, 0 }, { 2, 8 } };

struct drawable {
    struct drawable *next;
    XID xid;
    int w, h;
    void *gs;               /* gbm_surface */
    EGLSurface es;
    unsigned char *pix, *row;
    void *image;            /* XImage over pix */
    void *gc;
};

struct context {
    EGLContext ec;
    Display *dpy;
    struct drawable *draw;
    const struct config *cfg;
};

static struct {
    int state;              /* 0 untried, 1 ready, -1 not to be had */
    int debug;
    void *gbm;
    EGLDisplay ed;
    EGLConfig ecfg;
    struct drawable *drawables;
    pthread_mutex_t lock;
    pthread_key_t current;
    /* X */
    int (*XDefaultScreen)(Display *);
    int (*XMatchVisualInfo)(Display *, int, int, int, XVisualInfo *);
    int (*XGetGeometry)(Display *, XID, XID *, int *, int *, unsigned *, unsigned *, unsigned *, unsigned *);
    void *(*XCreateGC)(Display *, XID, unsigned long, void *);
    int (*XFreeGC)(Display *, void *);
    void *(*XCreateImage)(Display *, void *, unsigned, int, int, char *, unsigned, unsigned, int, int);
    int (*XPutImage)(Display *, XID, void *, void *, int, int, int, int, unsigned, unsigned);
    int (*XFree)(void *);
    int (*XFlush)(Display *);
    /* GBM */
    void *(*gbm_create_device)(int);
    void *(*gbm_surface_create)(void *, unsigned, unsigned, unsigned, unsigned);
    void (*gbm_surface_destroy)(void *);
    /* EGL */
    EGLDisplay (*eglGetPlatformDisplay)(unsigned, void *, const long *);
    unsigned (*eglInitialize)(EGLDisplay, EGLint *, EGLint *);
    unsigned (*eglBindAPI)(unsigned);
    unsigned (*eglChooseConfig)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *);
    unsigned (*eglGetConfigAttrib)(EGLDisplay, EGLConfig, EGLint, EGLint *);
    EGLContext (*eglCreateContext)(EGLDisplay, EGLConfig, EGLContext, const EGLint *);
    unsigned (*eglDestroyContext)(EGLDisplay, EGLContext);
    EGLSurface (*eglCreateWindowSurface)(EGLDisplay, EGLConfig, void *, const EGLint *);
    unsigned (*eglDestroySurface)(EGLDisplay, EGLSurface);
    unsigned (*eglMakeCurrent)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
    EGLint (*eglGetError)(void);
    void *(*eglGetProcAddress)(const char *);
    /* GL */
    void (*glReadPixels)(int, int, int, int, unsigned, unsigned, void *);
    void (*glGetIntegerv)(unsigned, int *);
    void (*glPixelStorei)(unsigned, int);
    void (*glReadBuffer)(unsigned);
    void (*glBindFramebuffer)(unsigned, unsigned);
    void (*glBindBuffer)(unsigned, unsigned);
} g = { .lock = PTHREAD_MUTEX_INITIALIZER };

#define SAY(...) do { if (g.debug) { fprintf(stderr, "glxegl: " __VA_ARGS__); fputc('\n', stderr); } } while (0)

static void *find(const char *lib, const char *name)
{
    void *p = dlsym(RTLD_DEFAULT, name);
    if (!p) {
        void *h = dlopen(lib, RTLD_NOW | RTLD_GLOBAL);
        if (h)
            p = dlsym(h, name);
    }
    if (!p)
        fprintf(stderr, "glxegl: %s is not to be found (%s)\n", name, lib);
    return p;
}

/* The GPU, once: the functions, the DRM node, EGL on GBM, the one config. */
static int start(void)
{
    static const char *nodes[] = { 0, "/dev/dri/renderD128", "/dev/dri/card0", "/dev/dri/card1" };
    const char *why = "a function is missing";
    EGLint n = 0, vid = 0;
    unsigned i;
    int fd = -1;

    pthread_mutex_lock(&g.lock);
    if (g.state)
        goto out;
    g.state = -1;
    g.debug = getenv("GLXEGL_DEBUG") != NULL;
    pthread_key_create(&g.current, NULL);
#define X(n) if (!(g.n = find("libX11.so.6", #n))) goto fail
    X(XDefaultScreen); X(XMatchVisualInfo); X(XGetGeometry); X(XCreateGC); X(XFreeGC);
    X(XCreateImage); X(XPutImage); X(XFree); X(XFlush);
#undef X
#define B(n) if (!(g.n = find("libgbm.so.1", #n))) goto fail
    B(gbm_create_device); B(gbm_surface_create); B(gbm_surface_destroy);
#undef B
#define E(n) if (!(g.n = find("libEGL.so.1", #n))) goto fail
    E(eglGetPlatformDisplay); E(eglInitialize); E(eglBindAPI); E(eglChooseConfig); E(eglGetConfigAttrib);
    E(eglCreateContext); E(eglDestroyContext); E(eglCreateWindowSurface); E(eglDestroySurface);
    E(eglMakeCurrent); E(eglGetError); E(eglGetProcAddress);
#undef E
    nodes[0] = getenv("GLXEGL_DEVICE");
    for (i = 0; i < sizeof nodes / sizeof nodes[0] && fd < 0; i++)
        if (nodes[i])
            fd = open(nodes[i], O_RDWR | O_CLOEXEC);
    why = "no DRM device opens (/dev/dri/renderD128)";
    if (fd < 0)
        goto fail;
    why = "gbm_create_device failed";
    if (!(g.gbm = g.gbm_create_device(fd)))
        goto fail;
    why = "EGL has no display on the GBM device";
    g.ed = g.eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR, g.gbm, NULL);
    if (!g.ed || !g.eglInitialize(g.ed, NULL, NULL))
        goto fail;
    why = "EGL has no desktop OpenGL";
    if (!g.eglBindAPI(EGL_OPENGL_API))
        goto fail;
    {
        /* A config whose buffers GBM can make as XRGB8888 (or ARGB8888). */
        const EGLint want[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
                                EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
                                EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE };
        EGLConfig all[64];
        EGLint k;
        why = "EGL has no 8-8-8 config with depth and stencil for OpenGL";
        if (!g.eglChooseConfig(g.ed, want, all, 64, &n) || n < 1)
            goto fail;
        g.ecfg = NULL;
        for (k = 0; k < n && !g.ecfg; k++)
            if (g.eglGetConfigAttrib(g.ed, all[k], EGL_NATIVE_VISUAL_ID, &vid) && vid == GBM_FORMAT_XRGB8888)
                g.ecfg = all[k];
        for (k = 0; k < n && !g.ecfg; k++)
            if (g.eglGetConfigAttrib(g.ed, all[k], EGL_NATIVE_VISUAL_ID, &vid) && vid == GBM_FORMAT_ARGB8888)
                g.ecfg = all[k];
        why = "EGL has no config in a format GBM makes";
        if (!g.ecfg)
            goto fail;
        g.eglGetConfigAttrib(g.ed, g.ecfg, EGL_NATIVE_VISUAL_ID, &vid);
    }
    why = "a GL function is missing";
#define G(n) if (!(g.n = g.eglGetProcAddress(#n))) goto fail
    G(glReadPixels); G(glGetIntegerv); G(glPixelStorei); G(glReadBuffer);
#undef G
    g.glBindFramebuffer = g.eglGetProcAddress("glBindFramebuffer");
    g.glBindBuffer = g.eglGetProcAddress("glBindBuffer");
    g.state = 1;
    SAY("ready: EGL on GBM, format %.4s", (const char *) &vid);
    goto out;
fail:
    fprintf(stderr, "glxegl: no GLX here: %s\n", why);
out:
    pthread_mutex_unlock(&g.lock);
    return g.state > 0;
}

static struct context *current(void)
{
    return g.state > 0 ? pthread_getspecific(g.current) : NULL;
}

static XVisualInfo *visual(Display *dpy, int screen)
{
    XVisualInfo *v = calloc(1, sizeof *v);
    if (v && !g.XMatchVisualInfo(dpy, screen, 24, TrueColor, v)) {
        free(v);
        v = NULL;
    }
    return v;
}

/* What a program asks of a visual or a config, against the one we have. */
static int suits(const int *a, int fb, int *alpha)
{
    *alpha = 0;
    if (!a)
        return 1;
    while (*a) {
        int k = *a++, v = 1;
        if (fb || !(k == GLX_USE_GL || k == GLX_RGBA || k == GLX_DOUBLEBUFFER || k == GLX_STEREO))
            v = *a++;           /* a visual's booleans have no value */
        if (v == -1)            /* GLX_DONT_CARE */
            continue;
        switch (k) {
        case GLX_STEREO: if (v) return 0; break;
        case GLX_AUX_BUFFERS: case GLX_LEVEL: if (v > 0) return 0; break;
        case GLX_RED_SIZE: case GLX_GREEN_SIZE: case GLX_BLUE_SIZE: if (v > 8) return 0; break;
        case GLX_ALPHA_SIZE: if (v > 8) return 0; if (v > 0) *alpha = 8; break;
        case GLX_BUFFER_SIZE: if (v > 32) return 0; break;
        case GLX_DEPTH_SIZE: if (v > 24) return 0; break;
        case GLX_STENCIL_SIZE: if (v > 8) return 0; break;
        case GLX_ACCUM_RED_SIZE: case GLX_ACCUM_GREEN_SIZE: case GLX_ACCUM_BLUE_SIZE: case GLX_ACCUM_ALPHA_SIZE:
        case GLX_SAMPLE_BUFFERS: case GLX_SAMPLES: if (v > 0) return 0; break;
        case GLX_RENDER_TYPE: if (fb && !(v & GLX_RGBA_BIT)) return 0; break;
        case GLX_DRAWABLE_TYPE: if (fb && (v & ~GLX_WINDOW_BIT)) return 0; break;
        case GLX_X_VISUAL_TYPE: if (v != GLX_TRUE_COLOR) return 0; break;
        case GLX_USE_GL: case GLX_RGBA: if (!fb) break; if (!v) return 0; break;
        default: break;         /* GLX_DOUBLEBUFFER either way, X_RENDERABLE, CONFIG_CAVEAT, ... */
        }
    }
    return 1;
}

static int attribute(Display *dpy, const struct config *c, int k, int *v)
{
    switch (k) {
    case GLX_USE_GL: case GLX_RGBA: case GLX_DOUBLEBUFFER: case GLX_X_RENDERABLE: *v = 1; break;
    case GLX_BUFFER_SIZE: *v = 24 + c->alpha; break;
    case GLX_RED_SIZE: case GLX_GREEN_SIZE: case GLX_BLUE_SIZE: case GLX_STENCIL_SIZE: *v = 8; break;
    case GLX_ALPHA_SIZE: *v = c->alpha; break;
    case GLX_DEPTH_SIZE: *v = 24; break;
    case GLX_LEVEL: case GLX_STEREO: case GLX_AUX_BUFFERS: case GLX_ACCUM_RED_SIZE: case GLX_ACCUM_GREEN_SIZE:
    case GLX_ACCUM_BLUE_SIZE: case GLX_ACCUM_ALPHA_SIZE: case GLX_SAMPLE_BUFFERS: case GLX_SAMPLES:
    case GLX_MAX_PBUFFER_WIDTH: case GLX_MAX_PBUFFER_HEIGHT: case GLX_MAX_PBUFFER_PIXELS: *v = 0; break;
    case GLX_CONFIG_CAVEAT: case GLX_TRANSPARENT_TYPE: *v = GLX_NONE; break;
    case GLX_X_VISUAL_TYPE: *v = GLX_TRUE_COLOR; break;
    case GLX_DRAWABLE_TYPE: *v = GLX_WINDOW_BIT; break;
    case GLX_RENDER_TYPE: *v = GLX_RGBA_BIT; break;
    case GLX_FBCONFIG_ID: *v = c->id; break;
    case GLX_VISUAL_ID: {
        XVisualInfo *x = visual(dpy, g.XDefaultScreen(dpy));
        *v = x ? (int) x->visualid : 0;
        free(x);
        break;
    }
    default: return GLX_BAD_ATTRIBUTE;
    }
    return 0;
}

/* ---- drawables --------------------------------------------------------- */
static void unsize(Display *dpy, struct drawable *d)
{
    (void) dpy;
    if (d->es)
        g.eglDestroySurface(g.ed, d->es);
    if (d->gs)
        g.gbm_surface_destroy(d->gs);
    if (d->image)
        g.XFree(d->image);  /* the structure alone: the pixels are ours */
    free(d->pix);
    free(d->row);
    d->es = NULL; d->gs = NULL; d->image = NULL; d->pix = d->row = NULL;
}

/* The drawable's buffers at the window's present size; 1 if they are new. */
static int size(Display *dpy, struct drawable *d)
{
    XID root;
    int x, y;
    unsigned w = 0, h = 0, b, depth;
    EGLint vid = GBM_FORMAT_XRGB8888;
    XVisualInfo *v;

    if (!g.XGetGeometry(dpy, d->xid, &root, &x, &y, &w, &h, &b, &depth) || !w || !h)
        return d->es ? 0 : -1;
    if (d->es && (int) w == d->w && (int) h == d->h)
        return 0;
    unsize(dpy, d);
    d->w = w; d->h = h;
    g.eglGetConfigAttrib(g.ed, g.ecfg, EGL_NATIVE_VISUAL_ID, &vid);
    d->gs = g.gbm_surface_create(g.gbm, w, h, vid, GBM_BO_USE_RENDERING);
    if (d->gs)
        d->es = g.eglCreateWindowSurface(g.ed, g.ecfg, d->gs, NULL);
    d->pix = malloc((size_t) w * h * 4);
    d->row = malloc((size_t) w * 4);
    v = visual(dpy, g.XDefaultScreen(dpy));
    if (v && d->pix)
        d->image = g.XCreateImage(dpy, v->visual, 24, ZPixmap, 0, (char *) d->pix, w, h, 32, w * 4);
    free(v);
    if (!d->es || !d->pix || !d->row || !d->image) {
        fprintf(stderr, "glxegl: no buffers for window &%lX at %ux%u (EGL error &%X)\n", d->xid, w, h, g.eglGetError());
        unsize(dpy, d);
        return -1;
    }
    SAY("window &%lX: %ux%u", d->xid, w, h);
    return 1;
}

static struct drawable *drawable(Display *dpy, XID xid)
{
    struct drawable *d;

    pthread_mutex_lock(&g.lock);
    for (d = g.drawables; d && d->xid != xid; d = d->next)
        ;
    if (!d && (d = calloc(1, sizeof *d)) != NULL) {
        d->xid = xid;
        d->gc = g.XCreateGC(dpy, xid, 0, NULL);
        d->next = g.drawables;
        g.drawables = d;
    }
    pthread_mutex_unlock(&g.lock);
    return d;
}

/* ---- the GLX entry points ----------------------------------------------- */
PUBLIC int glXQueryExtension(Display *dpy, int *error_base, int *event_base)
{
    (void) dpy;
    if (!start())
        return 0;
    if (error_base) *error_base = 0;
    if (event_base) *event_base = 0;
    return 1;
}

PUBLIC int glXQueryVersion(Display *dpy, int *major, int *minor)
{
    (void) dpy;
    if (!start())
        return 0;
    if (major) *major = 1;
    if (minor) *minor = 4;
    return 1;
}

static const char extensions[] =
    "GLX_ARB_create_context GLX_ARB_create_context_profile GLX_ARB_get_proc_address "
    "GLX_EXT_swap_control GLX_MESA_swap_control GLX_SGI_swap_control";

static const char *string(int name)
{
    if (!start())
        return NULL;
    return name == GLX_VENDOR ? "RiscOS-64 (GLX on Mesa EGL)" : name == GLX_VERSION ? "1.4" :
           name == GLX_EXTENSIONS ? extensions : NULL;
}

PUBLIC const char *glXGetClientString(Display *dpy, int name) { (void) dpy; return string(name); }
PUBLIC const char *glXQueryServerString(Display *dpy, int screen, int name) { (void) dpy; (void) screen; return string(name); }
PUBLIC const char *glXQueryExtensionsString(Display *dpy, int screen) { (void) dpy; (void) screen; return string(GLX_EXTENSIONS); }

PUBLIC void **glXGetFBConfigs(Display *dpy, int screen, int *n)
{
    void **r;
    (void) dpy; (void) screen;
    if (n) *n = 0;
    if (!start() || !(r = malloc(2 * sizeof *r)))
        return NULL;
    r[0] = &configs[0]; r[1] = &configs[1];
    if (n) *n = 2;
    return r;
}

PUBLIC void **glXChooseFBConfig(Display *dpy, int screen, const int *attribs, int *n)
{
    void **r;
    int alpha;
    (void) dpy; (void) screen;
    if (n) *n = 0;
    if (!start() || !suits(attribs, 1, &alpha) || !(r = malloc(2 * sizeof *r)))
        return NULL;
    r[0] = &configs[alpha ? 1 : 0];
    r[1] = &configs[1];
    if (n) *n = alpha ? 1 : 2;
    return r;
}

PUBLIC int glXGetFBConfigAttrib(Display *dpy, void *config, int attribute_, int *value)
{
    return start() && config ? attribute(dpy, config, attribute_, value) : GLX_BAD_VALUE;
}

PUBLIC XVisualInfo *glXGetVisualFromFBConfig(Display *dpy, void *config)
{
    return start() && config ? visual(dpy, g.XDefaultScreen(dpy)) : NULL;
}

PUBLIC XVisualInfo *glXChooseVisual(Display *dpy, int screen, int *attribs)
{
    int alpha;
    return start() && suits(attribs, 0, &alpha) ? visual(dpy, screen) : NULL;
}

PUBLIC int glXGetConfig(Display *dpy, XVisualInfo *vis, int attribute_, int *value)
{
    if (!start() || !vis)
        return GLX_BAD_VISUAL;
    return attribute(dpy, &configs[0], attribute_, value);
}

static void *create(Display *dpy, const struct config *cfg, struct context *share, const int *a)
{
    EGLint ea[12];
    int n = 0;
    struct context *c;

    if (!start() || !(c = calloc(1, sizeof *c)))
        return NULL;
    for (; a && *a; a += 2) {
        int k = a[0] == GLX_CONTEXT_MAJOR_VERSION_ARB ? EGL_CONTEXT_MAJOR_VERSION :
                a[0] == GLX_CONTEXT_MINOR_VERSION_ARB ? EGL_CONTEXT_MINOR_VERSION :
                a[0] == GLX_CONTEXT_PROFILE_MASK_ARB ? EGL_CONTEXT_OPENGL_PROFILE_MASK :
                a[0] == GLX_CONTEXT_FLAGS_ARB ? EGL_CONTEXT_FLAGS_KHR : 0;  /* the bits are the same */
        if (k && n < 8 && !(k == EGL_CONTEXT_FLAGS_KHR && !a[1])) {
            ea[n++] = k;
            ea[n++] = a[1];
        }
    }
    ea[n] = EGL_NONE;
    g.eglBindAPI(EGL_OPENGL_API);
    c->ec = g.eglCreateContext(g.ed, g.ecfg, share ? share->ec : NULL, ea);
    if (!c->ec) {
        fprintf(stderr, "glxegl: no context (EGL error &%X)\n", g.eglGetError());
        free(c);
        return NULL;
    }
    c->dpy = dpy;
    c->cfg = cfg ? cfg : &configs[0];
    SAY("context %p", (void *) c);
    return c;
}

PUBLIC void *glXCreateContext(Display *dpy, XVisualInfo *vis, void *share, int direct)
{
    (void) vis; (void) direct;
    return create(dpy, NULL, share, NULL);
}

PUBLIC void *glXCreateNewContext(Display *dpy, void *config, int type, void *share, int direct)
{
    (void) type; (void) direct;
    return create(dpy, config, share, NULL);
}

PUBLIC void *glXCreateContextAttribsARB(Display *dpy, void *config, void *share, int direct, const int *attribs)
{
    (void) direct;
    return create(dpy, config, share, attribs);
}

PUBLIC int glXMakeContextCurrent(Display *dpy, XID draw, XID read, void *ctx)
{
    struct context *c = ctx;
    struct drawable *d;

    (void) read;
    if (!start())
        return 0;
    if (!c || !draw) {
        g.eglMakeCurrent(g.ed, NULL, NULL, NULL);
        pthread_setspecific(g.current, NULL);
        return 1;
    }
    if (!(d = drawable(dpy, draw)) || size(dpy, d) < 0)
        return 0;
    g.eglBindAPI(EGL_OPENGL_API);
    if (!g.eglMakeCurrent(g.ed, d->es, d->es, c->ec)) {
        fprintf(stderr, "glxegl: the context is not made current (EGL error &%X)\n", g.eglGetError());
        return 0;
    }
    c->dpy = dpy;
    c->draw = d;
    pthread_setspecific(g.current, c);
    return 1;
}

PUBLIC int glXMakeCurrent(Display *dpy, XID draw, void *ctx)
{
    return glXMakeContextCurrent(dpy, draw, draw, ctx);
}

PUBLIC void glXDestroyContext(Display *dpy, void *ctx)
{
    struct context *c = ctx;
    (void) dpy;
    if (!c || g.state <= 0)
        return;
    if (current() == c) {
        g.eglMakeCurrent(g.ed, NULL, NULL, NULL);
        pthread_setspecific(g.current, NULL);
    }
    g.eglDestroyContext(g.ed, c->ec);
    free(c);
}

PUBLIC void *glXGetCurrentContext(void) { return current(); }
PUBLIC Display *glXGetCurrentDisplay(void) { struct context *c = current(); return c ? c->dpy : NULL; }
PUBLIC XID glXGetCurrentDrawable(void) { struct context *c = current(); return c && c->draw ? c->draw->xid : 0; }
PUBLIC XID glXGetCurrentReadDrawable(void) { return glXGetCurrentDrawable(); }
PUBLIC int glXIsDirect(Display *dpy, void *ctx) { (void) dpy; return ctx != NULL; }

/* The back buffer into the window.  The program's own read state (frame
 * buffer, pack buffer, pack modes) is put back as it was. */
PUBLIC void glXSwapBuffers(Display *dpy, XID draw)
{
    struct context *c = current();
    struct drawable *d;
    int fbo = 0, pbo = 0, align = 4, rowlen = 0, skipr = 0, skipp = 0, rb = GL_BACK, y;
    size_t stride;

    if (!c || !(d = c->draw) || d->xid != draw || !d->es)
        return;
    stride = (size_t) d->w * 4;
    if (g.glBindFramebuffer) {
        g.glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &fbo);
        if (fbo)
            g.glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    }
    if (g.glBindBuffer) {
        g.glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pbo);
        if (pbo)
            g.glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    }
    g.glGetIntegerv(GL_READ_BUFFER, &rb);
    g.glGetIntegerv(GL_PACK_ALIGNMENT, &align);
    g.glGetIntegerv(GL_PACK_ROW_LENGTH, &rowlen);
    g.glGetIntegerv(GL_PACK_SKIP_ROWS, &skipr);
    g.glGetIntegerv(GL_PACK_SKIP_PIXELS, &skipp);
    g.glPixelStorei(GL_PACK_ALIGNMENT, 4);
    g.glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    g.glPixelStorei(GL_PACK_SKIP_ROWS, 0);
    g.glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    g.glReadBuffer(GL_BACK);
    g.glReadPixels(0, 0, d->w, d->h, GL_BGRA, GL_UNSIGNED_BYTE, d->pix);
    g.glReadBuffer(rb);
    g.glPixelStorei(GL_PACK_ALIGNMENT, align);
    g.glPixelStorei(GL_PACK_ROW_LENGTH, rowlen);
    g.glPixelStorei(GL_PACK_SKIP_ROWS, skipr);
    g.glPixelStorei(GL_PACK_SKIP_PIXELS, skipp);
    if (pbo)
        g.glBindBuffer(GL_PIXEL_PACK_BUFFER, pbo);
    if (fbo)
        g.glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    /* GL's first row is the bottom one. */
    for (y = 0; y < d->h / 2; y++) {
        unsigned char *a = d->pix + (size_t) y * stride, *b = d->pix + (size_t) (d->h - 1 - y) * stride;
        memcpy(d->row, a, stride);
        memcpy(a, b, stride);
        memcpy(b, d->row, stride);
    }
    g.XPutImage(dpy, d->xid, d->gc, d->image, 0, 0, 0, 0, d->w, d->h);
    g.XFlush(dpy);
    /* The window may have a new size: the next frame is drawn at it. */
    if (size(dpy, d) > 0)
        g.eglMakeCurrent(g.ed, d->es, d->es, c->ec);
}

PUBLIC void glXQueryDrawable(Display *dpy, XID draw, int attribute_, unsigned *value)
{
    struct drawable *d;
    if (!start() || !value || !(d = drawable(dpy, draw)))
        return;
    if (!d->es)
        size(dpy, d);
    *value = attribute_ == GLX_WIDTH ? (unsigned) d->w : attribute_ == GLX_HEIGHT ? (unsigned) d->h :
             attribute_ == GLX_FBCONFIG_ID ? 1 : attribute_ == GLX_MAX_SWAP_INTERVAL_EXT ? 1 : 0;
}

PUBLIC int glXQueryContext(Display *dpy, void *ctx, int attribute_, int *value)
{
    struct context *c = ctx;
    (void) dpy;
    if (!c || !value)
        return GLX_BAD_VALUE;
    if (attribute_ == GLX_FBCONFIG_ID) *value = c->cfg->id;
    else if (attribute_ == GLX_RENDER_TYPE) *value = GLX_RGBA_TYPE;
    else if (attribute_ == GLX_SCREEN) *value = 0;
    else return GLX_BAD_ATTRIBUTE;
    return 0;
}

/* A GLX window is its X window. */
PUBLIC XID glXCreateWindow(Display *dpy, void *config, XID win, const int *attribs)
{
    (void) dpy; (void) config; (void) attribs;
    return win;
}

PUBLIC void glXDestroyWindow(Display *dpy, XID win)
{
    struct drawable *d, **p;
    struct context *c = current();

    if (g.state <= 0)
        return;
    pthread_mutex_lock(&g.lock);
    for (p = &g.drawables; (d = *p) != NULL && d->xid != win; p = &d->next)
        ;
    if (d && !(c && c->draw == d)) {
        *p = d->next;
        unsize(dpy, d);
        if (d->gc)
            g.XFreeGC(dpy, d->gc);
        free(d);
    }
    pthread_mutex_unlock(&g.lock);
}

/* No pixmaps or pbuffers: frame buffer objects serve a program better. */
PUBLIC XID glXCreatePixmap(Display *dpy, void *config, XID pixmap, const int *a) { (void) dpy; (void) config; (void) pixmap; (void) a; return 0; }
PUBLIC XID glXCreateGLXPixmap(Display *dpy, XVisualInfo *v, XID pixmap) { (void) dpy; (void) v; (void) pixmap; return 0; }
PUBLIC XID glXCreatePbuffer(Display *dpy, void *config, const int *a) { (void) dpy; (void) config; (void) a; return 0; }
PUBLIC void glXDestroyPixmap(Display *dpy, XID p) { (void) dpy; (void) p; }
PUBLIC void glXDestroyGLXPixmap(Display *dpy, XID p) { (void) dpy; (void) p; }
PUBLIC void glXDestroyPbuffer(Display *dpy, XID p) { (void) dpy; (void) p; }
PUBLIC void glXSelectEvent(Display *dpy, XID d, unsigned long mask) { (void) dpy; (void) d; (void) mask; }
PUBLIC void glXGetSelectedEvent(Display *dpy, XID d, unsigned long *mask) { (void) dpy; (void) d; if (mask) *mask = 0; }
PUBLIC void glXWaitGL(void) { }
PUBLIC void glXWaitX(void) { }
PUBLIC void glXCopyContext(Display *dpy, void *s, void *d, unsigned long m) { (void) dpy; (void) s; (void) d; (void) m; }
PUBLIC void glXUseXFont(XID font, int first, int count, int list) { (void) font; (void) first; (void) count; (void) list; }

/* Every frame is put as soon as it is swapped: an interval changes nothing. */
PUBLIC void glXSwapIntervalEXT(Display *dpy, XID d, int interval) { (void) dpy; (void) d; (void) interval; }
PUBLIC int glXSwapIntervalSGI(int interval) { (void) interval; return 0; }
PUBLIC int glXSwapIntervalMESA(unsigned interval) { (void) interval; return 0; }
PUBLIC int glXGetSwapIntervalMESA(void) { return 0; }

static const struct { const char *name; void *fn; } ours[] = {
#define F(n) { #n, (void *) n }
    F(glXChooseFBConfig), F(glXChooseVisual), F(glXCopyContext), F(glXCreateContext), F(glXCreateContextAttribsARB),
    F(glXCreateGLXPixmap), F(glXCreateNewContext), F(glXCreatePbuffer), F(glXCreatePixmap), F(glXCreateWindow),
    F(glXDestroyContext), F(glXDestroyGLXPixmap), F(glXDestroyPbuffer), F(glXDestroyPixmap), F(glXDestroyWindow),
    F(glXGetClientString), F(glXGetConfig), F(glXGetCurrentContext), F(glXGetCurrentDisplay),
    F(glXGetCurrentDrawable), F(glXGetCurrentReadDrawable), F(glXGetFBConfigAttrib), F(glXGetFBConfigs),
    F(glXGetSelectedEvent), F(glXGetSwapIntervalMESA), F(glXGetVisualFromFBConfig), F(glXIsDirect),
    F(glXMakeContextCurrent), F(glXMakeCurrent), F(glXQueryContext), F(glXQueryDrawable), F(glXQueryExtension),
    F(glXQueryExtensionsString), F(glXQueryServerString), F(glXQueryVersion), F(glXSelectEvent),
    F(glXSwapBuffers), F(glXSwapIntervalEXT), F(glXSwapIntervalMESA), F(glXSwapIntervalSGI), F(glXUseXFont),
    F(glXWaitGL), F(glXWaitX),
#undef F
};

/* A GLX name is ours (one we lack is not to be had: NULL, never libGL's
 * failing stub); any other name is GL's, from EGL. */
PUBLIC void (*glXGetProcAddressARB(const unsigned char *name))(void)
{
    const char *n = (const char *) name;
    unsigned i;

    if (!n)
        return NULL;
    if (strncmp(n, "glX", 3) == 0) {
        if (strcmp(n, "glXGetProcAddress") == 0 || strcmp(n, "glXGetProcAddressARB") == 0)
            return (void (*)(void)) glXGetProcAddressARB;
        for (i = 0; i < sizeof ours / sizeof ours[0]; i++)
            if (strcmp(n, ours[i].name) == 0)
                return (void (*)(void)) ours[i].fn;
        return NULL;
    }
    return start() ? (void (*)(void)) g.eglGetProcAddress(n) : NULL;
}

PUBLIC void (*glXGetProcAddress(const unsigned char *name))(void)
{
    return glXGetProcAddressARB(name);
}
