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
/* panel.h: !Bluetooth's panel, the window Select on the Bluetooth icon
 * opens (22/12/2026, Andy: "closely follow the new update for the Wi-Fi
 * app"), laid out as !WiFi's is (Networking.WiFi h.panel, c.panel) and so
 * as Configure's pages are (h.uipage), with no OS calls (Desktop.panel):
 *
 *   - Bluetooth and its On switch;
 *   - a card for each connected device: its kind's picture, name,
 *     "Connected · <battery> · <what it is used for>";
 *   - "My devices": the paired ones not connected now;
 *   - "Other devices nearby": what the last scan found, not paired;
 *   - a device clicked opens in place: Forget, or Pair (the default), and
 *     how a pairing is going, step by step, from Bluetooth_Pending: the
 *     six digits to compare (No, Yes) or to type, then Paired or why not;
 *     a paired device, Connect (the default) or, connected, Disconnect,
 *     and how that is going from Bluetooth_Connect 1: Connecting...,
 *     Connected, or Could not connect: why (22/12/2026);
 *   - Look again (a scan) and Bluetooth settings....
 *
 * Every word is the program's Messages' (bp_msg). */

#ifndef panel_h
#define panel_h

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "uipage.h"

#define BP_WIDTH   880                 /* the panel's work area (mkres PANEL_W), !WiFi's */
#define BP_DEVICES 16                  /* devices shown */

/* Roles (h.uipage UK_ROLES on). */
enum {
  BR_ON = UK_ROLES, BR_ROW, BR_CANCEL, BR_PAIR, BR_FORGET, BR_YES, BR_NO, BR_SCAN, BR_SETTINGS,
  BR_CONNECT, BR_DISCONNECT, BR_ROLES
};

/* Where a device is shown. */
enum { BP_CONNECTED, BP_MINE, BP_NEARBY };

/* How a pairing is going (Desktop.app, from Bluetooth_Pending). */
typedef enum {
  BS_NONE,
  BS_CONNECTING,                       /* running, nothing asked yet: its message */
  BS_COMPARE,                          /* a numeric comparison: the six digits, No and Yes */
  BS_TYPE,                             /* a passkey or PIN to type on the device */
  BS_PAIRED,                           /* done */
  BS_FAILED                            /* failed: why */
} bp_step_t;

/* How a connection or disconnection asked for here is going (Desktop.app,
 * from Bluetooth_Connect 1, or Bluetooth$PretendLink). */
typedef enum {
  BL_NONE,
  BL_CONNECTING,
  BL_CONNECTED,
  BL_FAILED,                           /* could not connect: why */
  BL_DISCONNECTING,
  BL_DISCONNECTED,
  BL_DFAILED                           /* could not disconnect: why */
} bp_link_t;

typedef struct {
  uint8_t  addr[6];
  char     name[48];
  char     detail[80];                 /* "Connected · 80% · audio", "Headphones · paired" */
  char     sprite[12];                 /* its kind's picture (mkres bk_*, bb_* when connected) */
  int      where;                      /* BP_CONNECTED, BP_MINE, BP_NEARBY */
  bool     lost;                       /* bonded here, lost on the device's side: pair again */
} bp_dev_t;

typedef struct {
  bool      modern;                    /* the Modern style's cards */
  bool      module, on;
  int       state;                     /* Bluetooth_State: 0, 1 starting, 2 ready, 3 failed */
  bp_dev_t  devs[BP_DEVICES];          /* connected, then mine, then nearby */
  int       ndevs;
  bool      scanning;
  int       open;                      /* the device opened, or -1 */
  /* a pairing: its device, how it is going */
  uint8_t   target[6];
  char      target_name[48];
  bp_step_t step;
  char      digits[8];                 /* "123456" */
  char      why[96];                   /* what it is doing (BS_CONNECTING), or why it failed */
  /* a connection or disconnection: its device, how it is going */
  uint8_t   link_target[6];
  bp_link_t link;
  char      link_why[96];              /* why it failed */
} bp_model_t;

/* The text of a message token, the program's Messages (Desktop.app). */
extern const char *(*bp_msg)(const char *token);
/* How wide words are in the desktop font (Wimp_TextOp 1); 16 a
 * character if not set. */
extern int (*bp_width)(const char *text);

/* The panel's icons for m; its height (OS units, positive). */
int bp_layout(const bp_model_t *m);

#endif
