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

/* RDPSession: one RDP connection (Doc.Plans.RDPServer 6.2, phase R5), on
 * FreeRDP 3's server library (Sources.Ports recipe freerdp).  Started by the
 * RDPServer module for each connection it accepts, with an unprivileged
 * account's ids (nobody), as
 *
 *     RDPSession <connection> <key> <socket> <AcornSSL template>
 *
 * The module holds the seat, its pixels and the certificate's private key;
 * this process holds the protocol:
 *
 *   - TLS: AcornSSL's server side on the accepted socket, from the
 *     template (FreeRDP$TLSServer; patch 5 of the recipe), the certificate
 *     itself (public) read from /etc/rdp for NLA's public key.  NLA only:
 *     no RDP security, no TLS without NLA (decision 4).
 *   - NLA: WinPR's NTLM server asks this program to check the client's
 *     NTLMv2 answer (winpr_ntlm_set_server_verify), which RDPServer_Check
 *     gives the Users module (Users_CheckNTLM, R8 bit 1: the remote rules,
 *     the lock-outs); the NT hash never comes here.
 *   - Before the server's capabilities go (freerdp_peer::Capabilities),
 *     RDPServer_Attach makes the seat at the client's size (capped) and
 *     attaches the person's session: new, reconnected or taken over.
 *   - Display: every pass the seat's pixels (RDPServer_Frame, when the
 *     Window Manager has composed since) compared with what was last sent
 *     in 64 by 64 tiles; each changed tile sent as a bitmap update with
 *     Planar compression (MS-RDPEGDI 2.2.2.5.1, lossless), as FreeRDP's
 *     shadow server's bitmap path sends them.  GFX is not used yet.
 *   - Input: fast-path keyboard scan codes (PC/AT set 1) to low-level key
 *     numbers (by HID usage: USB c.keymap's table) and the characters a UK
 *     keyboard gives, Unicode events as characters, the mouse and wheel:
 *     RDPServer_Input, which is OS_Seat 2 on the seat.
 *   - RDPServer_State every pass: the session taken elsewhere, ended, or
 *     the connection killed ends the connection; the client gone detaches
 *     the session (RDPServer_Detach: it stays Disconnected).
 * FreeRDP's log lines go to the serial line through RDPServer_Log. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <kernel.h>
#include <swis.h>

#include <winpr/sspi.h>
#include <winpr/wlog.h>
#include <winpr/string.h>
#include <winpr/synch.h>
#include <freerdp/freerdp.h>
#include <freerdp/peer.h>
#include <freerdp/settings.h>
#include <freerdp/input.h>
#include <freerdp/update.h>
#include <freerdp/pointer.h>
#include <freerdp/crypto/certificate.h>
#include <freerdp/codec/planar.h>
#include <freerdp/codec/color.h>

#include "keys.h"

#define RDPServer_Check  0x83302
#define RDPServer_Attach 0x83303
#define RDPServer_Frame  0x83304
#define RDPServer_Input  0x83305
#define RDPServer_Detach 0x83306
#define RDPServer_Log    0x83307
#define RDPServer_State  0x83308

#define OS_Descriptor_ 0x87
#define D_ATTACH       25L
#define INET_SOURCE    0x41200L

#define Socket_Recv    0x41205
#define PEEK_NOWAIT    (0x2L | 0x80L)   /* MSG_PEEK | MSG_DONTWAIT */

#define CERT_FILE "/etc/rdp/cert"
#define TILE      64u

static long     conn;
static uint64_t key;

static struct {
  bool      attached, activated, refresh, ended;
  unsigned  seat, session;
  uint32_t  w, h;
  uint8_t  *cur, *prev;
  long      frames;
  unsigned  buttons;
  BITMAP_PLANAR_CONTEXT *planar;
  BYTE     *tiles;                      /* the compressed tiles of one pass */
  size_t    tiles_size;
  unsigned long sent_tiles, passes;
} s;

/* --- to the module -------------------------------------------------------- */

static void say(const char *format, ...)
{
  char    line[300];
  va_list ap;

  va_start(ap, format);
  vsnprintf(line, sizeof line, format, ap);
  va_end(ap);
  (void)_swix(RDPServer_Log, _INR(0, 2), conn, (long)key, line);
}

static BOOL wlog_line(const wLogMessage *msg)
{
  if (msg != NULL && msg->TextString != NULL)
    say("%s: %s", msg->PrefixString != NULL ? msg->PrefixString : "freerdp", msg->TextString);
  return TRUE;
}

static void log_to_module(void)
{
  wLog         *root = WLog_GetRoot();
  wLogCallbacks cb;
  const char   *level = getenv("RDPSession$Log");

  memset(&cb, 0, sizeof cb);
  cb.message = wlog_line;
  if (!WLog_SetLogAppenderType(root, WLOG_APPENDER_CALLBACK))
    return;
  (void)WLog_ConfigureAppender(WLog_GetLogAppender(root), "callbacks", &cb);
  if (level == NULL || !WLog_SetStringLogLevel(root, level))
    (void)WLog_SetLogLevel(root, WLOG_INFO);
}

/* --- NLA: the module checks the answer ------------------------------------ */

static BOOL verify(void *arg, const WCHAR *user, size_t user_len, const WCHAR *domain,
                   size_t domain_len, const BYTE challenge[8], const BYTE *response, size_t len,
                   BYTE base_key[16])
{
  char             u[128] = "", d[128] = "";
  _kernel_oserror *e;

  (void)arg;
  if (user != NULL && user_len > 0)
    (void)ConvertWCharNToUtf8(user, user_len, u, sizeof u);
  if (domain != NULL && domain_len > 0)
    (void)ConvertWCharNToUtf8(domain, domain_len, d, sizeof d);
  e = _swix(RDPServer_Check, _INR(0, 7), conn, (long)key, u, d, challenge, response, (long)len,
            base_key);
  if (e != NULL) {
    say("NLA: %s refused: %s", u, e->errmess);
    return FALSE;
  }
  return TRUE;
}

/* --- the display ---------------------------------------------------------- */

/* Each changed tile as a Planar bitmap, in updates no bigger than the
 * client takes (MultifragMaxRequestSize). */
static BOOL send_changes(freerdp_peer *client, bool all)
{
  rdpContext  *ctx = client->context;
  rdpSettings *settings = ctx->settings;
  const UINT32 most = freerdp_settings_get_uint32(settings, FreeRDP_MultifragMaxRequestSize);
  const uint32_t cols = (s.w + TILE - 1) / TILE, rows = (s.h + TILE - 1) / TILE;
  BITMAP_DATA *rects = calloc((size_t)cols * rows, sizeof(BITMAP_DATA));
  size_t       n = 0, used = 0, at = 0;
  const size_t pitch = (size_t)s.w * 4u;
  BOOL         ok = TRUE;

  if (rects == NULL)
    return FALSE;
  if (s.tiles == NULL) {
    s.tiles_size = (size_t)cols * rows * (TILE * TILE * 4u + 64u);
    if ((s.tiles = malloc(s.tiles_size)) == NULL) {
      free(rects);
      return FALSE;
    }
  }
  for (uint32_t ty = 0; ty < rows; ty++)
    for (uint32_t tx = 0; tx < cols; tx++) {
      uint32_t x = tx * TILE, y = ty * TILE;
      uint32_t tw = s.w - x < TILE ? s.w - x : TILE, th = s.h - y < TILE ? s.h - y : TILE;
      bool     changed = all;
      UINT32   size = 0;
      BYTE    *got;

      for (uint32_t r = 0; r < th && !changed; r++)
        changed = memcmp(s.cur + (y + r) * pitch + x * 4u, s.prev + (y + r) * pitch + x * 4u,
                         tw * 4u) != 0;
      if (!changed)
        continue;
      for (uint32_t r = 0; r < th; r++)
        memcpy(s.prev + (y + r) * pitch + x * 4u, s.cur + (y + r) * pitch + x * 4u, tw * 4u);
      size = (UINT32)(s.tiles_size - used);
      got = freerdp_bitmap_compress_planar(s.planar, s.cur + y * pitch + x * 4u,
                                           PIXEL_FORMAT_RGBX32, tw, th, (UINT32)pitch,
                                           s.tiles + used, &size);
      if (got == NULL || size == 0)
        continue;
      rects[n].destLeft = x;
      rects[n].destTop = y;
      rects[n].width = tw;
      rects[n].height = th;
      rects[n].destRight = x + tw - 1;
      rects[n].destBottom = y + th - 1;
      rects[n].bitsPerPixel = 32;
      rects[n].compressed = TRUE;
      rects[n].bitmapDataStream = got;
      rects[n].bitmapLength = size;
      rects[n].cbCompFirstRowSize = 0;
      rects[n].cbCompMainBodySize = size;
      rects[n].cbScanWidth = tw * 4u;
      rects[n].cbUncompressedSize = tw * th * 4u;
      used += size;
      used = (used + 7u) & ~(size_t)7u;
      n++;
    }
  /* In updates the client can take. */
  while (at < n && ok) {
    BITMAP_UPDATE update;
    size_t        bytes = 1024, k = at;

    while (k < n && (k == at || bytes + rects[k].bitmapLength + 32 < most)) {
      bytes += rects[k].bitmapLength + 32;
      k++;
    }
    memset(&update, 0, sizeof update);
    update.number = (UINT32)(k - at);
    update.rectangles = &rects[at];
    update.skipCompression = TRUE;
    ok = ctx->update->BitmapUpdate(ctx, &update);
    at = k;
  }
  s.sent_tiles += n;
  free(rects);
  return ok;
}

static BOOL frame(freerdp_peer *client)
{
  long             frames = 0, w = 0, h = 0, filled = 0;
  _kernel_oserror *e;
  bool             all = s.refresh;

  e = _swix(RDPServer_Frame, _INR(0, 4) | _OUTR(0, 3), conn, (long)key, s.cur,
            (long)((size_t)s.w * s.h * 4u), all ? -1L : s.frames, &frames, &w, &h, &filled);
  if (e != NULL) {
    say("RDPServer_Frame: %s", e->errmess);
    return FALSE;
  }
  s.frames = frames;
  if (filled == 0 && !all)
    return TRUE;
  s.refresh = false;
  s.passes++;
  return send_changes(client, all);
}

/* --- input -------------------------------------------------------------------- */

static void input(unsigned kind, int32_t a, int32_t b)
{
  if (s.attached)
    (void)_swix(RDPServer_Input, _INR(0, 4), conn, (long)key, (long)kind, (long)a, (long)b);
}

static void put_char(int c)
{
  input(1, c, 0);
}

static BOOL on_key(rdpInput *in, UINT16 flags, UINT8 code)
{
  const bool down = (flags & KBD_FLAGS_RELEASE) == 0;
  const bool ext = (flags & KBD_FLAGS_EXTENDED) != 0;
  int        low = -1, bytes[2];
  int        count;

  (void)in;
  count = keys_scancode(code, ext, down, &low, bytes);
  if (low >= 0)
    input(0, low, down ? 1 : 0);
  for (int i = 0; i < count; i++)
    put_char(bytes[i]);
  return TRUE;
}

static BOOL on_unicode(rdpInput *in, UINT16 flags, UINT16 code)
{
  (void)in;
  if ((flags & KBD_FLAGS_RELEASE) != 0)
    return TRUE;
  /* RISC OS's alphabet is Latin-1: what is outside it is dropped. */
  if (code < 0x100 && code != 0)
    put_char(code);
  return TRUE;
}

static BOOL on_sync(rdpInput *in, UINT32 flags)
{
  (void)in;
  keys_sync((flags & KBD_SYNC_CAPS_LOCK) != 0);
  return TRUE;
}

static BOOL on_mouse(rdpInput *in, UINT16 flags, UINT16 x, UINT16 y)
{
  unsigned buttons = s.buttons;

  (void)in;
  if ((flags & PTR_FLAGS_WHEEL) != 0) {
    int notch = (flags & PTR_FLAGS_WHEEL_NEGATIVE) != 0 ? -1 : 1;
    input(4, 0, notch);
    return TRUE;
  }
  if ((flags & PTR_FLAGS_HWHEEL) != 0) {
    int notch = (flags & PTR_FLAGS_WHEEL_NEGATIVE) != 0 ? -1 : 1;
    input(4, notch, 0);
    return TRUE;
  }
  if (x < s.w && y < s.h)
    input(2, (int32_t)x * 2, ((int32_t)s.h - 1 - (int32_t)y) * 2);
  /* OS_Seat 2's buttons: bit 0 right, 1 middle, 2 left. */
  if ((flags & PTR_FLAGS_BUTTON1) != 0)
    buttons = (flags & PTR_FLAGS_DOWN) != 0 ? buttons | 4u : buttons & ~4u;
  if ((flags & PTR_FLAGS_BUTTON2) != 0)
    buttons = (flags & PTR_FLAGS_DOWN) != 0 ? buttons | 1u : buttons & ~1u;
  if ((flags & PTR_FLAGS_BUTTON3) != 0)
    buttons = (flags & PTR_FLAGS_DOWN) != 0 ? buttons | 2u : buttons & ~2u;
  if (buttons != s.buttons) {
    s.buttons = buttons;
    input(3, (int32_t)buttons, 0);
  }
  return TRUE;
}

static BOOL on_refresh(rdpContext *ctx, BYTE count, const RECTANGLE_16 *areas)
{
  (void)ctx;
  (void)count;
  (void)areas;
  s.refresh = true;
  return TRUE;
}

static BOOL on_suppress(rdpContext *ctx, BYTE allow, const RECTANGLE_16 *area)
{
  (void)ctx;
  (void)area;
  if (allow)
    s.refresh = true;
  return TRUE;
}

/* --- the connection's sequence --------------------------------------------- */

/* Before the server's capabilities go: the seat at the client's size and
 * the person's session on it. */
static BOOL on_capabilities(freerdp_peer *client)
{
  rdpSettings     *settings = client->context->settings;
  long             w = (long)freerdp_settings_get_uint32(settings, FreeRDP_DesktopWidth);
  long             h = (long)freerdp_settings_get_uint32(settings, FreeRDP_DesktopHeight);
  long             seat = 0, session = 0, why = 0, gw = 0, gh = 0;
  _kernel_oserror *e;
  static const char *const what[] = { "new", "reconnected", "from the background",
                                      "taken from the machine's screen", "taken from another seat" };

  if (s.attached)
    return TRUE;
  w &= ~3L;
  h &= ~3L;
  e = _swix(RDPServer_Attach, _INR(0, 3) | _OUTR(0, 4), conn, (long)key, w, h, &seat, &session,
            &why, &gw, &gh);
  if (e != NULL) {
    say("no session: %s", e->errmess);
    return FALSE;
  }
  gw &= ~3L;
  gh &= ~3L;
  s.seat = (unsigned)seat;
  s.session = (unsigned)session;
  s.w = (uint32_t)gw;
  s.h = (uint32_t)gh;
  s.cur = calloc((size_t)s.w * s.h, 4u);
  s.prev = calloc((size_t)s.w * s.h, 4u);
  s.planar = freerdp_bitmap_planar_context_new(PLANAR_FORMAT_HEADER_RLE | PLANAR_FORMAT_HEADER_NA,
                                               TILE, TILE);
  if (s.cur == NULL || s.prev == NULL || s.planar == NULL) {
    say("no memory for a %ld by %ld screen", gw, gh);
    return FALSE;
  }
  s.attached = true;
  s.frames = -1;
  if (!freerdp_settings_set_uint32(settings, FreeRDP_DesktopWidth, s.w) ||
      !freerdp_settings_set_uint32(settings, FreeRDP_DesktopHeight, s.h) ||
      !freerdp_settings_set_uint32(settings, FreeRDP_ColorDepth, 32))
    return FALSE;
  say("seat %u, session %u (%s), %u by %u (the client asked %ld by %ld); Planar bitmaps", s.seat,
      s.session, why >= 0 && why <= 4 ? what[why] : "?", s.w, s.h, w, h);
  return TRUE;
}

static BOOL on_post_connect(freerdp_peer *client)
{
  rdpSettings *settings = client->context->settings;
  const char  *host = freerdp_settings_get_string(settings, FreeRDP_ClientHostname);

  say("client %s, build %u, keyboard layout &%X, %u bpp", host != NULL ? host : "(no name)",
      freerdp_settings_get_uint32(settings, FreeRDP_ClientBuild),
      freerdp_settings_get_uint32(settings, FreeRDP_KeyboardLayout),
      freerdp_settings_get_uint32(settings, FreeRDP_ColorDepth));
  return s.attached;
}

static BOOL on_activate(freerdp_peer *client)
{
  POINTER_SYSTEM_UPDATE arrow;

  s.activated = true;
  s.refresh = true;
  memset(&arrow, 0, sizeof arrow);
  arrow.type = SYSPTR_DEFAULT;
  (void)client->context->update->pointer->PointerSystem(client->context, &arrow);
  say("activated");
  return TRUE;
}

/* Whether the client has closed its end: a peek at the Internet socket
 * itself reads no bytes.  FreeRDP's own read goes through AcornSSL, which
 * at the end of the stream has been seen to report nothing at all (the
 * session then went round its loop for ever, R5's first run in QEMU). */
static bool peer_closed(long sock)
{
  char b = 0;
  long n = -1;

  return _swix(Socket_Recv, _INR(0, 3) | _OUT(0), sock, &b, 1L, PEEK_NOWAIT, &n) ==
           NULL && n == 0;
}

static const char *ending(long why)
{
  switch (why) {
  case 4:  return "the session was taken to another connection";
  case 6:  return "the session was taken back to the machine's screen";
  case 7:  return "the session ended (signed out)";
  case 8:  return "*RDPServer Kill";
  case 9:  return "*RDPServer Kill SignOut";
  case 10: return "the server stopped";
  }
  return "?";
}

int main(int argc, char **argv)
{
  long          sock = 0, fd = -1, why = -1;
  char          tmpl[24], *end = NULL;
  freerdp_peer *client = NULL;
  rdpSettings  *settings;
  rdpCertificate *cert;
  bool          sign_out = false;

  if (argc < 5 || (conn = strtol(argv[1], NULL, 10)) <= 0) {
    fprintf(stderr, "RDPSession: started by the RDPServer module only (*RDPServer Start)\n");
    return 1;
  }
  key = strtoull(argv[2], &end, 16);
  sock = strtol(argv[3], NULL, 10);
  snprintf(tmpl, sizeof tmpl, "%s", argv[4]);
  setenv("FreeRDP$TLSServer", tmpl, 1);
  log_to_module();
  if (_swix(OS_Descriptor_, _INR(0, 3) | _OUT(0), D_ATTACH, INET_SOURCE, sock, 0L, &fd) != NULL ||
      fd < 0) {
    say("the socket could not be attached");
    return 1;
  }
  winpr_ntlm_set_server_verify(verify, NULL);
  if ((cert = freerdp_certificate_new_from_file(CERT_FILE)) == NULL) {
    say("no certificate in " CERT_FILE);
    return 1;
  }
  if ((client = freerdp_peer_new((int)fd)) == NULL || !freerdp_peer_context_new(client)) {
    say("FreeRDP's peer could not be made");
    return 1;
  }
  settings = client->context->settings;
  if (!freerdp_settings_set_pointer_len(settings, FreeRDP_RdpServerCertificate, cert, 1) ||
      !freerdp_settings_set_bool(settings, FreeRDP_RdpSecurity, FALSE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_TlsSecurity, FALSE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_NlaSecurity, TRUE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_RdstlsSecurity, FALSE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_ExtSecurity, FALSE) ||
      !freerdp_settings_set_uint32(settings, FreeRDP_ColorDepth, 32) ||
      !freerdp_settings_set_bool(settings, FreeRDP_RefreshRect, TRUE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_SuppressOutput, TRUE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_SupportGraphicsPipeline, FALSE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_RemoteFxCodec, FALSE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_NSCodec, FALSE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_HasHorizontalWheel, TRUE) ||
      !freerdp_settings_set_bool(settings, FreeRDP_UnicodeInput, TRUE) ||
      !freerdp_settings_set_uint32(settings, FreeRDP_MultifragMaxRequestSize, 0x3F0000)) {
    say("FreeRDP's settings could not be made");
    return 1;
  }
  client->Capabilities = on_capabilities;
  client->PostConnect = on_post_connect;
  client->Activate = on_activate;
  client->context->input->KeyboardEvent = on_key;
  client->context->input->UnicodeKeyboardEvent = on_unicode;
  client->context->input->SynchronizeEvent = on_sync;
  client->context->input->MouseEvent = on_mouse;
  client->context->update->RefreshRect = on_refresh;
  client->context->update->SuppressOutput = on_suppress;
  if (!client->Initialize(client)) {
    say("FreeRDP's peer could not start");
    return 1;
  }
  say("RDPSession started (FreeRDP %s)", freerdp_get_version_string());
  for (;;) {
    HANDLE handles[32];
    DWORD  count = client->GetEventHandles(client, handles, 32);

    if (count == 0) {
      say("no events to wait for");
      break;
    }
    (void)WaitForMultipleObjects(count, handles, FALSE, 40);
    if (!client->CheckFileDescriptor(client)) {
      say("the client has gone");
      break;
    }
    if (peer_closed(sock)) {
      say("the client has gone (its end of the connection closed)");
      break;
    }
    if (s.attached &&
        _swix(RDPServer_State, _INR(0, 1) | _OUT(0), conn, (long)key, &why) == NULL && why >= 0) {
      say("ending: %s", ending(why));
      s.ended = true;
      sign_out = why == 9;
      break;
    }
    if (s.activated && !frame(client)) {
      say("the display could not be sent");
      break;
    }
  }
  if (s.attached)
    (void)_swix(RDPServer_Detach, _INR(0, 2), conn, (long)key,
                sign_out ? 1L : 0L);
  say("%lu passes, %lu tiles sent", s.passes, s.sent_tiles);
  client->Close(client);
  client->Disconnect(client);
  freerdp_peer_context_free(client);
  freerdp_peer_free(client);
  return 0;
}
