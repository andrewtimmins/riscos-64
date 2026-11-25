// RiscOS-64: this build runs without Firefox's sandbox (no seccomp-bpf,
// user namespaces or chroot here).
pref("security.sandbox.content.level", 0);
pref("security.sandbox.gpu.level", 0);
pref("security.sandbox.rdd.level", 0);
pref("security.sandbox.socket.process.level", 0);
pref("browser.shell.checkDefaultBrowser", false);
pref("app.update.enabled", false);
pref("browser.tabs.crashReporting.sendReport", false);
pref("datareporting.policy.dataSubmissionEnabled", false);
pref("toolkit.telemetry.enabled", false);
// Software rendering everywhere until the GPU path is proved.
pref("gfx.webrender.software", true);
pref("gfx.webrender.compositor", false);
pref("layers.acceleration.disabled", true);
pref("media.hardware-video-decoding.enabled", false);
pref("media.ffmpeg.vaapi.enabled", false);
pref("widget.dmabuf.force-enabled", false);
pref("widget.dmabuf.textures.enabled", false);
pref("gfx.x11-egl.force-disabled", true);
pref("media.rdd-ffmpeg.enabled", true);
// Fewer processes while the kernel's limits are proved (24/11/2026).
pref("fission.autostart", false);
pref("dom.ipc.processCount", 1);
pref("dom.ipc.processCount.webIsolated", 1);
pref("dom.ipc.processPrelaunch.enabled", false);
pref("network.process.enabled", false);
pref("dom.ipc.forkserver.enable", false);
pref("browser.startup.preXulSkeletonUI", false);
// The kernel never gives memory writable and executable at once: content
// processes' JIT code must be written, then protected executable (W^X), as
// the parent's always is.  Without this every content process died at
// start (JS::InitSelfHostedCode: an RWX mmap refused, MOZ_CRASH(OOM)).
pref("javascript.options.content_process_write_protect_code", true);
// HTTP/3 (QUIC over UDP) needs socket options the Internet module lacks.
pref("network.http.http3.enable", false);
// Firefox's audio (cubeb) in the content process itself, not remoted to the
// parent through audioipc: the remoted stream killed the content process
// (SIGSEGV at CubebStreamInit, 24/11/2026, tpulse).  cubeb's PulseAudio
// back end then plays through libpulse.so.0 (Sources.Ports.recipes.libpulse,
// on SoundStream).
pref("media.cubeb.sandbox", false);
// The frame (tdeco 25/11/2026): the Wimp's title bar and icons, never a
// second one of Firefox's own with its tabs in it.  Off, Firefox's GTK
// window asks for server-side decorations (KDE's server-decoration, which
// the WaylandServer answers Server) and the tab strip goes below.
pref("browser.tabs.inTitlebar", 0);
