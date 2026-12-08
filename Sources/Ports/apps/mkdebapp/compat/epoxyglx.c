/* epoxyglx.c: libepoxyglx.so, the GLX names of libepoxy that ours lacks.
 *
 * Debian's GTK 3 has the X11 backend, and its libgdk-3.so.0 imports
 * libepoxy's GLX entry points (each a pointer to a function, as all of
 * epoxy's are) and the three questions below.  Our libepoxy is built for
 * EGL alone.  A program that must draw on X (the launcher's X11=yes, on
 * the WaylandServer's Xwayland, Doc.Plans.Wayland 16.7) carries Debian's
 * GTK 3 in lib/x11 and has this preloaded with it: epoxy_has_glx says no,
 * so GDK draws without GL and none of the pointers is ever called.
 * First made by hand for !FreetuxTV (txway, 27/11/2026); mkdebapp builds
 * it for every application with a lib/x11 (tkicad, 08/12/2026). */
int epoxy_glx_version(void *display, int screen);
int epoxy_has_glx_extension(void *display, int screen, const char *extension);
int epoxy_has_glx(void *display);
int epoxy_glx_version(void *display, int screen) { (void) display; (void) screen; return 0; }
int epoxy_has_glx_extension(void *display, int screen, const char *extension)
{ (void) display; (void) screen; (void) extension; return 0; }
int epoxy_has_glx(void *display) { (void) display; return 0; }

#define P(n) void *n[4];
P(epoxy_glXBindTexImageEXT) P(epoxy_glXChooseFBConfig) P(epoxy_glXCreateContextAttribsARB)
P(epoxy_glXCreateNewContext) P(epoxy_glXCreatePixmap) P(epoxy_glXCreateWindow)
P(epoxy_glXDestroyContext) P(epoxy_glXDestroyPixmap) P(epoxy_glXDestroyWindow)
P(epoxy_glXGetClientString) P(epoxy_glXGetConfig) P(epoxy_glXGetCurrentContext)
P(epoxy_glXGetFBConfigAttrib) P(epoxy_glXGetFBConfigs) P(epoxy_glXGetSyncValuesOML)
P(epoxy_glXGetVideoSyncSGI) P(epoxy_glXGetVisualFromFBConfig) P(epoxy_glXIsDirect)
P(epoxy_glXMakeContextCurrent) P(epoxy_glXQueryDrawable) P(epoxy_glXQueryExtension)
P(epoxy_glXReleaseTexImageEXT) P(epoxy_glXSwapBuffers) P(epoxy_glXSwapIntervalSGI)
P(epoxy_glXWaitForMscOML) P(epoxy_glXWaitVideoSyncSGI) P(epoxy_glXWaitX)
