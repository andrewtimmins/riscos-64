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

/* Every other GLX name of Debian's libepoxy0 1.5.10 (abicheck, 14/12/2026:
 * picom, gogglesmm and open3d-viewer imported epoxy_glXGetCurrentDrawable,
 * epoxy_glXQueryVersion and the rest), the same way: never called while
 * epoxy_has_glx says no. */
P(epoxy_glXBindChannelToWindowSGIX) P(epoxy_glXBindHyperpipeSGIX) P(epoxy_glXBindSwapBarrierNV)
P(epoxy_glXBindSwapBarrierSGIX) P(epoxy_glXBindVideoCaptureDeviceNV) P(epoxy_glXBindVideoDeviceNV)
P(epoxy_glXBindVideoImageNV) P(epoxy_glXBlitContextFramebufferAMD) P(epoxy_glXChannelRectSGIX)
P(epoxy_glXChannelRectSyncSGIX) P(epoxy_glXChooseFBConfigSGIX) P(epoxy_glXChooseVisual)
P(epoxy_glXCopyBufferSubDataNV) P(epoxy_glXCopyContext) P(epoxy_glXCopyImageSubDataNV)
P(epoxy_glXCopySubBufferMESA) P(epoxy_glXCreateAssociatedContextAMD) P(epoxy_glXCreateAssociatedContextAttribsAMD)
P(epoxy_glXCreateContext) P(epoxy_glXCreateContextWithConfigSGIX) P(epoxy_glXCreateGLXPbufferSGIX)
P(epoxy_glXCreateGLXPixmap) P(epoxy_glXCreateGLXPixmapMESA) P(epoxy_glXCreateGLXPixmapWithConfigSGIX)
P(epoxy_glXCreatePbuffer) P(epoxy_glXCushionSGI) P(epoxy_glXDelayBeforeSwapNV)
P(epoxy_glXDeleteAssociatedContextAMD) P(epoxy_glXDestroyGLXPbufferSGIX) P(epoxy_glXDestroyGLXPixmap)
P(epoxy_glXDestroyGLXVideoSourceSGIX) P(epoxy_glXDestroyHyperpipeConfigSGIX) P(epoxy_glXDestroyPbuffer)
P(epoxy_glXEnumerateVideoCaptureDevicesNV) P(epoxy_glXEnumerateVideoDevicesNV) P(epoxy_glXFreeContextEXT)
P(epoxy_glXGetAGPOffsetMESA) P(epoxy_glXGetContextGPUIDAMD) P(epoxy_glXGetContextIDEXT)
P(epoxy_glXGetCurrentAssociatedContextAMD) P(epoxy_glXGetCurrentDisplay) P(epoxy_glXGetCurrentDisplayEXT)
P(epoxy_glXGetCurrentDrawable) P(epoxy_glXGetCurrentReadDrawable) P(epoxy_glXGetCurrentReadDrawableSGI)
P(epoxy_glXGetFBConfigAttribSGIX) P(epoxy_glXGetFBConfigFromVisualSGIX) P(epoxy_glXGetGPUIDsAMD)
P(epoxy_glXGetGPUInfoAMD) P(epoxy_glXGetMscRateOML) P(epoxy_glXGetProcAddress)
P(epoxy_glXGetProcAddressARB) P(epoxy_glXGetSelectedEvent) P(epoxy_glXGetSelectedEventSGIX)
P(epoxy_glXGetSwapIntervalMESA) P(epoxy_glXGetTransparentIndexSUN) P(epoxy_glXGetVideoDeviceNV)
P(epoxy_glXGetVideoInfoNV) P(epoxy_glXGetVisualFromFBConfigSGIX) P(epoxy_glXHyperpipeAttribSGIX)
P(epoxy_glXHyperpipeConfigSGIX) P(epoxy_glXImportContextEXT) P(epoxy_glXJoinSwapGroupNV)
P(epoxy_glXJoinSwapGroupSGIX) P(epoxy_glXLockVideoCaptureDeviceNV) P(epoxy_glXMakeAssociatedContextCurrentAMD)
P(epoxy_glXMakeCurrent) P(epoxy_glXMakeCurrentReadSGI) P(epoxy_glXNamedCopyBufferSubDataNV)
P(epoxy_glXQueryChannelDeltasSGIX) P(epoxy_glXQueryChannelRectSGIX) P(epoxy_glXQueryContext)
P(epoxy_glXQueryContextInfoEXT) P(epoxy_glXQueryCurrentRendererIntegerMESA) P(epoxy_glXQueryCurrentRendererStringMESA)
P(epoxy_glXQueryExtensionsString) P(epoxy_glXQueryFrameCountNV) P(epoxy_glXQueryGLXPbufferSGIX)
P(epoxy_glXQueryHyperpipeAttribSGIX) P(epoxy_glXQueryHyperpipeBestAttribSGIX) P(epoxy_glXQueryHyperpipeConfigSGIX)
P(epoxy_glXQueryHyperpipeNetworkSGIX) P(epoxy_glXQueryMaxSwapBarriersSGIX) P(epoxy_glXQueryMaxSwapGroupsNV)
P(epoxy_glXQueryRendererIntegerMESA) P(epoxy_glXQueryRendererStringMESA) P(epoxy_glXQueryServerString)
P(epoxy_glXQuerySwapGroupNV) P(epoxy_glXQueryVersion) P(epoxy_glXQueryVideoCaptureDeviceNV)
P(epoxy_glXReleaseBuffersMESA) P(epoxy_glXReleaseVideoCaptureDeviceNV) P(epoxy_glXReleaseVideoDeviceNV)
P(epoxy_glXReleaseVideoImageNV) P(epoxy_glXResetFrameCountNV) P(epoxy_glXSelectEvent)
P(epoxy_glXSelectEventSGIX) P(epoxy_glXSendPbufferToVideoNV) P(epoxy_glXSet3DfxModeMESA)
P(epoxy_glXSwapBuffersMscOML) P(epoxy_glXSwapIntervalEXT) P(epoxy_glXSwapIntervalMESA)
P(epoxy_glXUseXFont) P(epoxy_glXWaitForSbcOML) P(epoxy_glXWaitGL)

