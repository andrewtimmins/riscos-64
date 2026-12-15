/* linux/vt.h for mpv (recipes/mpv): what musl's <sys/vt.h> brings in, so
 * that mpv's meson finds VT_GETMODE and builds its DRM code (vo_dmabuf_
 * wayland and the drmprime hwdec need it; Doc.Plans.VideoDisplay 13.5).
 * The numbers are Linux's virtual terminal interface; there are no
 * virtual terminals here, so mpv's vo=drm fails at its VT_GETMODE ioctl
 * and says so, and nothing else uses them.  Written for RiscOS-64. */
#ifndef RISCOS64_LINUX_VT_H
#define RISCOS64_LINUX_VT_H

#define VT_OPENQRY     0x5600
#define VT_GETMODE     0x5601
#define VT_SETMODE     0x5602
#define VT_GETSTATE    0x5603
#define VT_RELDISP     0x5605
#define VT_ACTIVATE    0x5606
#define VT_WAITACTIVE  0x5607

#define VT_AUTO        0x00
#define VT_PROCESS     0x01
#define VT_ACKACQ      0x02

struct vt_mode {
  char  mode;
  char  waitv;
  short relsig;
  short acqsig;
  short frsig;
};

struct vt_stat {
  unsigned short v_active;
  unsigned short v_signal;
  unsigned short v_state;
};

#endif
