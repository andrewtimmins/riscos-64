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

/* fakephone.h: a pretend MTP responder for the host test: it reads the
 * command and data containers the initiator sends on "bulk OUT" and
 * answers on "bulk IN" from a tree in memory, behaving as phones are
 * known to (switches below). */

#ifndef fakephone_h
#define fakephone_h

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ptp.h"

typedef struct {
  uint32_t handle, storage, parent;   /* parent 0: the storage's root */
  bool     dir;
  char     name[256];
  uint8_t *data;
  uint64_t size;
  bool     used;
} fake_obj_t;

#define FAKE_OBJS 256

typedef struct {
  unsigned   packet;
  /* behaviour */
  unsigned   busy;                    /* DeviceBusy for this many commands */
  bool       locked;                  /* no storage until false */
  bool       no_partial;              /* no GetPartialObject */
  bool       no_rename;               /* no SetObjectPropValue or MoveObject */
  bool       no_zlp;                  /* leaves out the zero-length packet */
  bool       refuse_same_name;        /* SendObjectInfo of a name already there fails */
  bool       sd_card;                 /* a second, removable storage */
  int        gone_after;              /* IN transfers until it is unplugged (-1: never) */
  bool       gone;
  /* state */
  bool       session;
  uint32_t   next_handle, pending;
  fake_obj_t obj[FAKE_OBJS];
  /* what came out of the initiator, not processed yet */
  uint8_t   *inbox;
  size_t     inlen, incap;
  uint8_t    cmd[32];
  bool       have_cmd;
  /* what goes back: bytes, split into transfers */
  uint8_t   *outq;
  size_t     outlen, outat, outcap;
  size_t     xfer_end[4096];          /* where each transfer ends in outq */
  unsigned   nx, xat;
  /* counts */
  unsigned   commands, zlps_seen, zlps_wanted;
  unsigned   count_getinfo, count_partial, count_getobject, count_send, count_delete;
} fake_t;

void fake_init(fake_t *f);
void fake_free(fake_t *f);
fake_obj_t *fake_add(fake_t *f, uint32_t storage, uint32_t parent, const char *name, bool dir,
                     const void *data, uint64_t size);
fake_obj_t *fake_find(fake_t *f, uint32_t parent, const char *name);
ptp_transport_t fake_transport(fake_t *f);

#endif
