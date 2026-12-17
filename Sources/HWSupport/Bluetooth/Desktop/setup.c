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

/* setup.c: !BTSetup, Bluetooth's plug-in for !Configure, made as 5.30's
 * plug-ins are (SystemRes.Configure2.PlugIns, WindSetup for one): an
 * application that !Configure lists by its Messages' _ConfigText,
 * _ConfigHelp and _ConfigSprite (Config2Main c.Plugin) and starts with
 * "-openat x y" (Config2Main c.WimpE), whose window has its settings
 * and Default, Cancel and Set along the foot; Set applies them and
 * quits, Cancel quits, closing the window quits.  It works on its own
 * too, double-clicked.
 *
 * Its settings: Bluetooth on or off (Bluetooth_Power, kept in
 * Choices:Bluetooth.Power), and the paired devices, any of which can be
 * marked to be forgotten (Bluetooth_Forget on Set). */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "appspace.h"
#include "kernel.h"
#include "messages.h"
#include "stdio.h"
#include "swis.h"

#define TASK_WORD 0x4B534154L
#define DIR       "Resources:$.Resources.Bluetooth.!BTSetup"

#define Bluetooth_Devices 0x81DC2
#define Bluetooth_Forget  0x81DC4
#define Bluetooth_Power   0x81DC8
#define Bluetooth_Serial  0x81DCB
#define Bluetooth_Voice   0x81DCC
#define Bluetooth_Roles   0x81DCD
#define Bluetooth_Audio   0x81DCE
#define Bluetooth_OBEX    0x81DD0
#define Bluetooth_PAN     0x81DD1
#define Bluetooth_Transport 0x81DD2

#define Open_Window_Request  2
#define Close_Window_Request 3
#define Mouse_Click          6
#define User_Message         17
#define User_Message_Recorded 18
#define Message_Quit         0x000u
#define Message_HelpRequest  0x502u
#define Message_HelpReply    0x503u

enum { I_ON = 0, I_HEAD, I_ROW0, I_FORGET = 8, I_DEFAULT, I_CANCEL, I_SET, I_ON_LABEL,
       I_VOICE_GROUP, I_OFFERS, I_HEADSET, I_PHONE, I_PORT_LABEL, I_PORT, I_PORT_DOWN, I_PORT_UP,
       I_WIDE, I_SOP_LABEL, I_SOP, I_SOP_DOWN, I_SOP_UP, I_OFFERS_LABEL,
       I_AUDIO_GROUP, I_CODEC_LABEL, I_CODEC, I_CODEC_DOWN, I_CODEC_UP, I_LDAC_LABEL, I_LDAC, I_LDAC_DOWN,
       I_LDAC_UP, I_FILES_GROUP, I_OBEX, I_TETHER, I_SHARE, I_USB };
#define PORTS 4
#define ROWS  6
#define ENTRY 64

static messages_t messages = MESSAGES_INIT(DIR ".Messages");
static int32_t    task, window;
static int32_t    block[64];
static uint8_t    addrs[ROWS][6];
static bool       used[ROWS], forget[ROWS];
static int        chosen = -1;
/* Voice and serial, per device as this window has them (Set makes them):
 * the headset for calls, the phone for calls, the serial port (0 none). */
static bool       headset[ROWS], phone[ROWS], was_headset[ROWS], was_phone[ROWS];
static bool       tether[ROWS], was_tether[ROWS];   /* the device whose Internet is used (Bluetooth_PAN) */
static int        port[ROWS], was_port[ROWS];
static int        serialop, was_serialop;
static bool       wide, was_wide;
/* Audio (Bluetooth_Audio): the codec preferred and LDAC's quality. */
static int        codec, was_codec, quality, was_quality;
static bool       have_ldac;

static char *text(const char *token_default, char *buf, size_t size)
{
  return messages_text(&messages, token_default, buf, size, NULL);
}

static void give_up(const char *what, _kernel_oserror *e)
{
  printf("BTSetup: %s: %s\n", what, e != NULL ? e->errmess : "failed");
  if (task != 0)
    (void)_swix(Wimp_CloseDown, _INR(0, 1), (long)task, TASK_WORD);
  exit(1);
}

static void set_state(int icon, uint32_t eor, uint32_t clear)
{
  int32_t st[4] = { window, icon, (int32_t)eor, (int32_t)clear };
  (void)_swix(Wimp_SetIconState, _IN(1), st);
}

static bool selected(int icon)
{
  int32_t st[10] = { window, icon };
  if (_swix(Wimp_GetIconState, _IN(1), st) != NULL)
    return false;
  return (st[6] & (1 << 21)) != 0;
}

static void set_text(int icon, const char *s)
{
  int32_t st[10] = { window, icon };
  char   *buf;

  if (_swix(Wimp_GetIconState, _IN(1), st) != NULL)
    return;
  buf = (char *)(uintptr_t)(uint32_t)st[7];
  snprintf(buf, (size_t)st[9], "%s", s);
  set_state(icon, 0, 0);
}

static void port_text(int icon, int n)
{
  char b[16];
  if (n == 0)
    text("PortNone:None", b, sizeof b);
  else
    snprintf(b, sizeof b, "BTSerial%d", n);
  set_text(icon, b);
}

/* The Voice and serial group for the chosen device (greyed with none). */
static void show_voice(void)
{
  char     line[100], w[40];
  uint32_t grey = chosen < 0 ? 1u << 22 : 0;
  long     offers = 0;

  if (chosen >= 0 && _swix(Bluetooth_Roles, _IN(0) | _OUT(0), addrs[chosen], &offers) != NULL)
    offers = 0;
  line[0] = '\0';
  if (chosen < 0) {
    text("Choose:Choose a device above", line, sizeof line);
  } else {
    static const char *const tokens[] = { "OHead:Headset (hands-free)", "OHsp:Headset", "OPhone:Phone",
                                          "OHspAg:Phone (headset profile)", "OSerial:Serial port",
                                          "OSink:Audio sink", "OSource:Audio source", "",
                                          "OMidi:MIDI instrument" };
    size_t u = 0;
    for (unsigned b = 0; b < 8; b++)
      if ((offers & (1L << b)) && tokens[b][0] != '\0')
        u += (size_t)snprintf(line + u, sizeof line - u, "%s%s", u ? ", " : "", text(tokens[b], w, sizeof w));
    if (u == 0)
      text("ONothing:Nothing for voice or serial yet", line, sizeof line);
  }
  set_text(I_OFFERS, line);
  set_state(I_HEADSET, (chosen >= 0 && headset[chosen] ? 1u << 21 : 0) | grey, (1u << 21) | (1u << 22));
  set_state(I_PHONE, (chosen >= 0 && phone[chosen] ? 1u << 21 : 0) | grey, (1u << 21) | (1u << 22));
  set_state(I_TETHER, (chosen >= 0 && tether[chosen] ? 1u << 21 : 0) | grey, (1u << 21) | (1u << 22));
  port_text(I_PORT, chosen >= 0 ? port[chosen] : 0);
  for (int i = I_PORT_LABEL; i <= I_PORT_UP; i++)
    set_state(i, grey, 1u << 22);
}

/* The chosen device's ticks back into its row's settings; one headset
 * and one phone at a time. */
static void take_voice(void)
{
  if (chosen < 0)
    return;
  headset[chosen] = selected(I_HEADSET);
  phone[chosen] = selected(I_PHONE);
  tether[chosen] = selected(I_TETHER);
  for (int i = 0; i < ROWS; i++)
    if (i != chosen) {
      if (tether[chosen]) tether[i] = false;
      if (headset[chosen]) headset[i] = false;
      if (phone[chosen]) phone[i] = false;
    }
}

static void read_voice(bool defaults)
{
  uint8_t a[6];
  long    have = 0, v = 1;

  memset(headset, 0, sizeof headset);
  memset(phone, 0, sizeof phone);
  memset(port, 0, sizeof port);
  for (int which = 0; which < 2; which++)
    if (_swix(Bluetooth_Voice, _INR(0, 2) | _OUT(0), 11L, (long)which, a, &have) == NULL && have)
      for (int i = 0; i < ROWS; i++)
        if (used[i] && memcmp(a, addrs[i], 6) == 0)
          (which == 0 ? headset : phone)[i] = true;
  for (long p = 1; p <= PORTS; p++) {
    long ch = -1;
    if (_swix(Bluetooth_Serial, _INR(0, 2) | _OUT(3), 0L, p, a, &ch) == NULL && ch != -1)
      for (int i = 0; i < ROWS; i++)
        if (used[i] && memcmp(a, addrs[i], 6) == 0)
          port[i] = (int)p;
  }
  memcpy(was_headset, headset, sizeof headset);
  memcpy(was_phone, phone, sizeof phone);
  memcpy(was_port, port, sizeof port);
  if (_swix(Bluetooth_Voice, _INR(0, 1) | _OUT(1), 10L, -1L, &v) != NULL)
    v = 1;
  was_wide = v != 0;
  v = 0;
  if (_swix(Bluetooth_Serial, _INR(0, 1) | _OUT(1), 2L, -1L, &v) != NULL)
    v = 0;
  was_serialop = (int)v;
  wide = defaults ? true : was_wide;
  serialop = defaults ? 0 : was_serialop;
  set_state(I_WIDE, wide ? 1u << 21 : 0, 1u << 21);
  port_text(I_SOP, serialop);
  show_voice();
}

static void apply_voice(void)
{
  bool any_headset = false, any_phone = false;

  take_voice();
  for (int i = 0; i < ROWS; i++) {
    if (!used[i] || forget[i])
      continue;
    if (headset[i] && !was_headset[i])
      (void)_swix(Bluetooth_Voice, _INR(0, 3), 9L, 0L, addrs[i], 1L);
    if (phone[i] && !was_phone[i])
      (void)_swix(Bluetooth_Voice, _INR(0, 3), 9L, 1L, addrs[i], 1L);
    any_headset |= headset[i];
    any_phone |= phone[i];
    if (port[i] != was_port[i]) {
      if (was_port[i] != 0)
        (void)_swix(Bluetooth_Serial, _INR(0, 3), 1L, (long)was_port[i], 0L, 0L);
      if (port[i] != 0)
        (void)_swix(Bluetooth_Serial, _INR(0, 3), 1L, (long)port[i], addrs[i], 0L);
    }
  }
  for (int i = 0; i < ROWS; i++) {
    if (was_headset[i] && !any_headset)
      (void)_swix(Bluetooth_Voice, _INR(0, 3), 9L, 0L, 0L, 1L);
    if (was_phone[i] && !any_phone)
      (void)_swix(Bluetooth_Voice, _INR(0, 3), 9L, 1L, 0L, 1L);
  }
  wide = selected(I_WIDE);
  if (wide != was_wide)
    (void)_swix(Bluetooth_Voice, _INR(0, 1), 10L, wide ? 1L : 0L);
  if (serialop != was_serialop)
    (void)_swix(Bluetooth_Serial, _INR(0, 1), 2L, (long)serialop);
}

/* Audio: the codec (Bluetooth_Audio's numbers: 0 Automatic, 1 LDAC, 2 SBC
 * XQ, 3 SBC, 4 aptX, 5 aptX HD), shown by the arrows in order of quality,
 * and LDAC's quality. */
#define CODECS 6
static const int codec_order[CODECS] = { 0, 1, 5, 4, 2, 3 };

static void show_audio(void)
{
  static const char *const codecs[] = { "CAuto:Automatic", "CLDAC:LDAC", "CXQ:SBC high quality (XQ)", "CSBC:SBC",
                                        "CAptX:aptX", "CAptXHD:aptX HD" };
  static const char *const qualities[] = { "QAdapt:Adaptive", "Q990:990 kbit/s", "Q660:660 kbit/s", "Q330:330 kbit/s" };
  char b[48];

  set_text(I_CODEC, text(codecs[codec], b, sizeof b));
  set_text(I_LDAC, text(qualities[quality], b, sizeof b));
  for (int i = I_LDAC_LABEL; i <= I_LDAC_UP; i++)
    set_state(i, have_ldac && (codec == 0 || codec == 1) ? 0 : 1u << 22, 1u << 22);
}

static void read_audio(bool defaults)
{
  long c = 0, q = 0, flags = 0;

  if (_swix(Bluetooth_Audio, _IN(0) | _OUTR(1, 3), 0L, &c, &q, &flags) != NULL)
    c = q = flags = 0;
  was_codec = c >= 0 && c < CODECS ? (int)c : 0;
  was_quality = (int)q;
  have_ldac = (flags & 1) != 0;
  codec = defaults ? 0 : was_codec;
  quality = defaults ? 0 : was_quality;
  show_audio();
}

/* Files: receiving by Object Push (Bluetooth_OBEX). */
static bool obex_on, was_obex_on, share_on, was_share_on, usb_on, was_usb_on;

static void read_files(bool defaults)
{
  long f = 1;

  if (_swix(Bluetooth_OBEX, _IN(0) | _OUT(0), 0L, &f) != NULL)
    f = 1;
  was_obex_on = (f & 1) != 0;
  obex_on = defaults ? true : was_obex_on;
  set_state(I_OBEX, obex_on ? 1u << 21 : 0, 1u << 21);
  {
    long st = 0, a = 0, why = 0, nap = 0;
    memset(tether, 0, sizeof tether);
    if (_swix(Bluetooth_PAN, _IN(0) | _OUTR(0, 3), 0L, &st, &a, &why, &nap) == NULL && a != 0)
      for (int i = 0; i < ROWS; i++)
        if (used[i] && memcmp((const void *)a, addrs[i], 6) == 0)
          tether[i] = true;
    memcpy(was_tether, tether, sizeof tether);
    was_share_on = (nap & 1) != 0;
    share_on = defaults ? false : was_share_on;
    set_state(I_SHARE, share_on ? 1u << 21 : 0, 1u << 21);
  }
  {
    long t = 0;
    if (_swix(Bluetooth_Transport, _IN(0) | _OUT(0), 0L, &t) != NULL)
      t = 0;
    was_usb_on = (t & 1) != 0;
    usb_on = defaults ? false : was_usb_on;
    set_state(I_USB, usb_on ? 1u << 21 : 0, 1u << 21);
  }
}

static void apply_files(void)
{
  obex_on = selected(I_OBEX);
  if (obex_on != was_obex_on)
    (void)_swix(Bluetooth_OBEX, _INR(0, 1), 1L, obex_on ? 1L : 0L);
  take_voice();
  if (memcmp(tether, was_tether, sizeof tether) != 0) {
    const uint8_t *a = NULL;
    for (int i = 0; i < ROWS; i++)
      if (tether[i] && used[i] && !forget[i])
        a = addrs[i];
    (void)_swix(Bluetooth_PAN, _INR(0, 2), 1L, a, 0L);
  }
  usb_on = selected(I_USB);
  if (usb_on != was_usb_on)
    (void)_swix(Bluetooth_Transport, _INR(0, 1), 1L, usb_on ? 1L : 0L);
  share_on = selected(I_SHARE);
  if (share_on != was_share_on) {
    _kernel_oserror *e = _swix(Bluetooth_PAN, _INR(0, 1), 2L, share_on ? 1L : 0L);
    if (e != NULL)
      (void)_swix(Wimp_ReportError, _INR(0, 2), e, 1L, "Bluetooth");
  }
}

static void apply_audio(void)
{
  if (codec != was_codec || quality != was_quality)
    (void)_swix(Bluetooth_Audio, _INR(0, 2), 1L, (long)codec, (long)quality);
}

/* A port chosen for the device: taken from any other that had it. */
static void step_port(int *n, int by, bool device)
{
  *n = (*n + by + PORTS + 1) % (PORTS + 1);
  if (device && *n != 0)
    for (int i = 0; i < ROWS; i++)
      if (i != chosen && port[i] == *n)
        port[i] = 0;
}

/* The settings as they are now (and what Default goes back to: on, and
 * nothing to forget). */
static void read_settings(bool defaults)
{
  static uint8_t buf[ROWS * ENTRY];
  long           n = 0, on = 1;
  char           line[160], none[40], yours[24], again[48];

  if (!defaults)
    (void)_swix(Bluetooth_Power, _IN(0) | _OUT(0), -1L, &on);
  set_state(I_ON, on ? 1u << 21 : 0, 1u << 21);
  memset(used, 0, sizeof used);
  memset(forget, 0, sizeof forget);
  if (_swix(Bluetooth_Devices, _INR(1, 2) | _OUT(0), buf, (long)sizeof buf, &n) != NULL)
    n = 0;
  for (int i = 0; i < ROWS; i++) {
    if (i < n) {
      const uint8_t *e = buf + i * ENTRY;
      memcpy(addrs[i], e, 6);
      used[i] = true;
      /* Entry byte 12 bit 0: kept in the logged-in person's Choices, not
       * the machine's (Doc.Interface.Bluetooth). */
      /* Bit 1: paired under another address of this machine (h.store
       * store_set_own): it will not reconnect until paired again. */
      snprintf(line, sizeof line, "%02X:%02X:%02X:%02X:%02X:%02X  %s%s%s%s%s", e[5], e[4], e[3],
               e[2], e[1], e[0], (const char *)e + 16, (e[12] & 1u) ? "  " : "",
               (e[12] & 1u) ? text("Yours:(yours only)", yours, sizeof yours) : "",
               (e[12] & 2u) ? "  " : "",
               (e[12] & 2u) ? text("Again:(pair again: our address changed)", again, sizeof again) : "");
    } else {
      line[0] = '\0';
      if (i == 0 && n == 0)
        snprintf(line, sizeof line, "%s", text("None:None (pair one from !Bluetooth)", none, sizeof none));
    }
    set_text(I_ROW0 + i, line);
    set_state(I_ROW0 + i, 0, (1u << 21) | (1u << 22));
  }
  chosen = -1;
  set_state(I_FORGET, 1u << 22, 1u << 22);
  read_voice(defaults);
  read_audio(defaults);
  read_files(defaults);
}

static void apply(void)
{
  (void)_swix(Bluetooth_Power, _IN(0), selected(I_ON) ? 1L : 0L);
  for (int i = 0; i < ROWS; i++)
    if (used[i] && forget[i])
      (void)_swix(Bluetooth_Forget, _IN(0), addrs[i]);
  apply_voice();
  apply_audio();
  apply_files();
}

static void click(void)
{
  int icon = block[4], buttons = block[2];

  if (block[3] != window)
    return;
  if (icon == I_ON || icon == I_ON_LABEL)
    set_state(I_ON, 1u << 21, 0);           /* toggle */
  else if (icon >= I_ROW0 && icon < I_ROW0 + ROWS && used[icon - I_ROW0]) {
    take_voice();
    if (chosen >= 0)
      set_state(I_ROW0 + chosen, 0, 1u << 21);
    chosen = icon - I_ROW0;
    set_state(icon, 1u << 21, 1u << 21);
    set_state(I_FORGET, 0, 1u << 22);
    show_voice();
  } else if ((icon == I_HEADSET || icon == I_PHONE || icon == I_TETHER) && chosen >= 0) {
    take_voice();                            /* the Wimp toggled it (option, type 11) */
  } else if ((icon == I_PORT_DOWN || icon == I_PORT_UP) && chosen >= 0) {
    /* Adjust goes the other way, as 5.30's adjuster arrows do */
    step_port(&port[chosen], (icon == I_PORT_UP) == !(buttons & 1) ? 1 : -1, true);
    port_text(I_PORT, port[chosen]);
  } else if (icon == I_SOP_DOWN || icon == I_SOP_UP) {
    step_port(&serialop, (icon == I_SOP_UP) == !(buttons & 1) ? 1 : -1, false);
    port_text(I_SOP, serialop);
  } else if (icon == I_CODEC_DOWN || icon == I_CODEC_UP) {
    int at = 0, step = (icon == I_CODEC_UP) == !(buttons & 1) ? 1 : CODECS - 1;
    while (at < CODECS - 1 && codec_order[at] != codec)
      at++;
    do                                       /* LDAC only where this build has it */
      at = (at + step) % CODECS;
    while (codec_order[at] == 1 && !have_ldac);
    codec = codec_order[at];
    show_audio();
  } else if ((icon == I_LDAC_DOWN || icon == I_LDAC_UP) && have_ldac) {
    quality = (quality + ((icon == I_LDAC_UP) == !(buttons & 1) ? 1 : 3)) % 4;
    show_audio();
  } else if (icon == I_FORGET && chosen >= 0) {
    forget[chosen] = !forget[chosen];
    set_state(I_ROW0 + chosen, forget[chosen] ? 1u << 22 : 0, 1u << 22);   /* greyed: to go */
  } else if (icon == I_DEFAULT) {
    read_settings(true);
  } else if (icon == I_CANCEL) {
    if (buttons & 1)                         /* Adjust: back to as it is, open */
      read_settings(false);
    else
      task = task < 0 ? task : -task;       /* quit */
  } else if (icon == I_SET) {
    apply();
    if (buttons & 1)
      read_settings(false);
    else
      task = -task;
  }
}

static void help_request(void)
{
  struct {
    uint32_t size, sender, my_ref, your_ref, action;
    char     text[236];
  } reply;
  const char *token;
  char        line[236];
  int         icon = block[9];

  if (block[8] != window)
    return;
  token = icon == I_ON || icon == I_ON_LABEL ? "HOn:Bluetooth is on when this is ticked.|M\\Sturn it on or off." :
          icon >= I_ROW0 && icon < I_ROW0 + ROWS ? "HRow:A device this machine is paired with.|M\\Schoose it." :
          icon == I_FORGET ? "HForget:\\Smark the chosen device to be forgotten when you choose Set." :
          icon == I_DEFAULT ? "HDefault:\\Sput the settings back to Bluetooth on, nothing forgotten, wideband on, OS_SerialOp not Bluetooth's, codec Automatic, LDAC Adaptive." :
          icon == I_CANCEL ? "HCancel:\\Sclose this window without changing anything." :
          icon == I_SET ? "HSet:\\Smake these settings and close this window." :
          icon == I_OFFERS || icon == I_OFFERS_LABEL ? "HOffers:What the chosen device offers for voice and serial ports, as it last said." :
          icon == I_HEADSET ? "HHeadset:When this is ticked, the chosen headset is used for calls and as the microphone while it is connected.|M\\Stick or untick it." :
          icon == I_PHONE ? "HPhone:When this is ticked, the chosen phone's calls can be answered and heard on this computer.|M\\Stick or untick it." :
          icon >= I_PORT_LABEL && icon <= I_PORT_UP ? "HPort:The serial port (BTSerial1: to BTSerial4:) the chosen device's serial port appears as.|M\\Schoose it with the arrows." :
          icon == I_WIDE ? "HWide:When this is ticked, calls use wideband speech (mSBC) where both ends can.|M\\Stick or untick it." :
          icon == I_TETHER ? "HTether:When this is ticked, this computer uses the chosen phone's or computer's Internet connection over Bluetooth (turn on Bluetooth tethering on it).|M\\Stick or untick it." :
          icon == I_USB ? "HUSB:When this is ticked, a USB Bluetooth adapter is used in place of this computer's own Bluetooth whenever one is plugged in.|M\\Stick or untick it." :
          icon == I_SHARE ? "HShare:When this is ticked, a paired phone, tablet or computer can use this computer's Internet connection over Bluetooth.|M\\Stick or untick it." :
          icon == I_OBEX ? "HObex:When this is ticked, a file a paired phone or computer sends to this one is saved in your Downloads folder.|M\\Stick or untick it." :
          icon >= I_CODEC_LABEL && icon <= I_CODEC_UP ? "HCodec:The codec used for Bluetooth headphones and speakers: Automatic is LDAC where both ends have it, else aptX HD, else aptX, else SBC high quality (XQ) where the device takes it, else SBC. It takes effect when the device next connects.|M\\Schoose it with the arrows." :
          icon >= I_LDAC_LABEL && icon <= I_LDAC_UP ? "HLdac:LDAC's quality: Adaptive follows the radio, or a fixed rate (990 kbit/s is best and needs a good signal).|M\\Schoose it with the arrows." :
          icon >= I_SOP_LABEL && icon <= I_SOP_UP ? "HSop:The Bluetooth serial port OS_SerialOp uses, or none.|M\\Schoose it with the arrows." :
          "HWindow:This window sets up Bluetooth.";
  text(token, line, sizeof line);
  memset(&reply, 0, sizeof reply);
  reply.action = Message_HelpReply;
  snprintf(reply.text, sizeof reply.text, "%s", line);
  reply.size = (uint32_t)((20 + strlen(reply.text) + 4) & ~3u);
  reply.your_ref = (uint32_t)block[2];
  (void)_swix(Wimp_SendMessage, _INR(0, 2), (long)User_Message, &reply, (long)block[1]);
}

int main(int argc, char *argv[])
{
  static const int32_t wanted[] = { Message_HelpRequest, Message_Quit };
  _kernel_oserror     *e;
  long                 version = 0, handle = 0, wb = 0, ib = 0, pos = 0;
  char                *def, *ind, name[40];
  int                  x = -1, y = -1;

  if (argc >= 4 && strcmp(argv[1], "-openat") == 0) {
    x = atoi(argv[2]);
    y = atoi(argv[3]);
  }
  (void)_swix(OS_CLI, _IN(0), "IconSprites " DIR ".!Sprites");
  text("_TaskName:Bluetooth Setup", name, sizeof name);
  if ((e = _swix(Wimp_Initialise, _INR(0, 3) | _OUTR(0, 1), 380L, TASK_WORD, name, wanted,
                 &version, &handle)) != NULL)
    give_up("Wimp_Initialise", e);
  task = (int32_t)handle;
  if ((e = _swix(Wimp_OpenTemplate, _IN(1), DIR ".Templates")) != NULL)
    give_up("Wimp_OpenTemplate", e);
  if ((e = _swix(Wimp_LoadTemplate, _INR(1, 6) | _OUT(1) | _OUT(2), 0L, 0L, 0L, -1L, "Setup", 0L,
                 &wb, &ib)) != NULL)
    give_up("Wimp_LoadTemplate", e);
  /* Below 4 GB, as the Wimp keeps the addresses in 32-bit words
   * (Doc.Plans.SDK, 4). */
  def = appspace_malloc((size_t)wb);
  ind = appspace_malloc((size_t)ib);
  if (def == NULL || ind == NULL)
    give_up("no memory", NULL);
  if ((e = _swix(Wimp_LoadTemplate, _INR(1, 6), def, ind, ind + ib, -1L, "Setup", pos)) != NULL)
    give_up("Wimp_LoadTemplate", e);
  (void)_swix(Wimp_CloseTemplate, 0);
  if ((e = _swix(Wimp_CreateWindow, _IN(1) | _OUT(0), def, &handle)) != NULL)
    give_up("Wimp_CreateWindow", e);
  window = (int32_t)handle;
  read_settings(false);

  /* Open where !Configure asked, top left at x, y; or where it was made. */
  block[0] = window;
  (void)_swix(Wimp_GetWindowState, _IN(1), block);
  if (x >= 0 && y >= 0) {
    int32_t w = block[3] - block[1], h = block[4] - block[2];
    block[1] = x;
    block[4] = y;
    block[3] = x + w;
    block[2] = y - h;
  }
  block[7] = -1;
  (void)_swix(Wimp_OpenWindow, _IN(1), block);

  while (task > 0) {
    long reason = 0;
    if ((e = _swix(Wimp_Poll, _INR(0, 1) | _OUT(0), 1L, block, &reason)) != NULL)
      give_up("Wimp_Poll", e);
    switch (reason) {
    case Open_Window_Request:
      (void)_swix(Wimp_OpenWindow, _IN(1), block);
      break;
    case Close_Window_Request:
      task = -task;
      break;
    case Mouse_Click:
      click();
      break;
    case User_Message:
    case User_Message_Recorded:
      if ((uint32_t)block[4] == Message_Quit)
        task = -task;
      else if ((uint32_t)block[4] == Message_HelpRequest)
        help_request();
      break;
    default:
      break;
    }
  }
  (void)_swix(Wimp_CloseDown, _INR(0, 1), (long)-task, TASK_WORD);
  return 0;
}
