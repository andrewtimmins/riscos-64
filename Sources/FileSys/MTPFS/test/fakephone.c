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

/* fakephone.c: the host test's MTP responder (h.fakephone). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "fakephone.h"

#define INTERNAL 0x00010001u
#define SDCARD   0x00020001u

void fake_init(fake_t *f)
{
  memset(f, 0, sizeof *f);
  f->packet = 512;
  f->next_handle = 1;
  f->gone_after = -1;
}

void fake_free(fake_t *f)
{
  for (unsigned i = 0; i < FAKE_OBJS; i++)
    free(f->obj[i].data);
  free(f->inbox);
  free(f->outq);
}

fake_obj_t *fake_add(fake_t *f, uint32_t storage, uint32_t parent, const char *name, bool dir,
                     const void *data, uint64_t size)
{
  for (unsigned i = 0; i < FAKE_OBJS; i++)
    if (!f->obj[i].used) {
      fake_obj_t *o = &f->obj[i];
      memset(o, 0, sizeof *o);
      o->used = true;
      o->handle = f->next_handle++;
      o->storage = storage;
      o->parent = parent;
      o->dir = dir;
      snprintf(o->name, sizeof o->name, "%s", name);
      if (size > 0) {
        o->data = malloc((size_t)size);
        if (data != NULL)
          memcpy(o->data, data, (size_t)size);
        else
          for (uint64_t k = 0; k < size; k++)
            o->data[k] = (uint8_t)(k * 7 + 3);
      }
      o->size = size;
      return o;
    }
  return NULL;
}

static fake_obj_t *by_handle(fake_t *f, uint32_t h)
{
  for (unsigned i = 0; i < FAKE_OBJS; i++)
    if (f->obj[i].used && f->obj[i].handle == h)
      return &f->obj[i];
  return NULL;
}

fake_obj_t *fake_find(fake_t *f, uint32_t parent, const char *name)
{
  for (unsigned i = 0; i < FAKE_OBJS; i++)
    if (f->obj[i].used && f->obj[i].parent == parent && strcmp(f->obj[i].name, name) == 0)
      return &f->obj[i];
  return NULL;
}

static void del(fake_t *f, fake_obj_t *o)
{
  for (unsigned i = 0; i < FAKE_OBJS; i++)
    if (f->obj[i].used && f->obj[i].parent == o->handle)
      del(f, &f->obj[i]);
  free(o->data);
  o->data = NULL;
  o->used = false;
}

/* --- what goes back ------------------------------------------------------------- */

static void q_bytes(fake_t *f, const void *b, size_t n)
{
  if (f->outlen + n > f->outcap) {
    size_t cap = f->outcap ? f->outcap : 65536;
    while (cap < f->outlen + n)
      cap *= 2;
    f->outq = realloc(f->outq, cap);
    f->outcap = cap;
  }
  memcpy(f->outq + f->outlen, b, n);
  f->outlen += n;
}

/* One container as transfers: whole packets, the last short; a zero-
 * length packet after one that filled its last packet exactly. */
static void q_container(fake_t *f, uint16_t type, uint16_t code, uint32_t tid, const void *payload,
                        size_t n, bool big)
{
  uint8_t h[12];
  size_t  whole = 12 + n;
  size_t  start = f->outlen;

  uint32_t len = big ? 0xFFFFFFFFu : (uint32_t)whole;
  h[0] = (uint8_t)len; h[1] = (uint8_t)(len >> 8); h[2] = (uint8_t)(len >> 16); h[3] = (uint8_t)(len >> 24);
  h[4] = (uint8_t)type; h[5] = (uint8_t)(type >> 8);
  h[6] = (uint8_t)code; h[7] = (uint8_t)(code >> 8);
  h[8] = (uint8_t)tid; h[9] = (uint8_t)(tid >> 8); h[10] = (uint8_t)(tid >> 16); h[11] = (uint8_t)(tid >> 24);
  q_bytes(f, h, 12);
  q_bytes(f, payload, n);
  (void)start;
  f->xfer_end[f->nx++] = f->outlen;
  if (whole % f->packet == 0) {
    f->zlps_wanted++;
    if (!f->no_zlp || big)
      f->xfer_end[f->nx++] = f->outlen;      /* a zero-length transfer */
  }
}

static void respond(fake_t *f, uint16_t code, uint32_t tid, const uint32_t *p, unsigned np)
{
  uint8_t b[20];
  for (unsigned i = 0; i < np; i++) {
    b[4 * i] = (uint8_t)p[i]; b[4 * i + 1] = (uint8_t)(p[i] >> 8);
    b[4 * i + 2] = (uint8_t)(p[i] >> 16); b[4 * i + 3] = (uint8_t)(p[i] >> 24);
  }
  q_container(f, PTP_RESPONSE, code, tid, b, 4 * np, false);
}

static void data(fake_t *f, uint16_t op, uint32_t tid, const void *b, size_t n)
{
  q_container(f, PTP_DATA, op, tid, b, n, false);
}

/* --- datasets ----------------------------------------------------------------------- */

static size_t device_info(fake_t *f, uint8_t *b, size_t size)
{
  ptp_writer_t w = { b, 0, size, false };
  uint16_t     ops[] = { PTP_OC_GetDeviceInfo, PTP_OC_OpenSession, PTP_OC_CloseSession,
                         PTP_OC_GetStorageIDs, PTP_OC_GetStorageInfo, PTP_OC_GetObjectHandles,
                         PTP_OC_GetObjectInfo, PTP_OC_GetObject, PTP_OC_DeleteObject,
                         PTP_OC_SendObjectInfo, PTP_OC_SendObject, MTP_OC_GetObjectPropValue,
                         PTP_OC_GetPartialObject, ANDROID_OC_GetPartialObject64,
                         MTP_OC_SetObjectPropValue, PTP_OC_MoveObject };
  unsigned     n = sizeof ops / sizeof ops[0];

  if (f->no_rename)
    n -= 2;
  ptp_w16(&w, 100);
  ptp_w32(&w, 6);                         /* Microsoft's: MTP */
  ptp_w16(&w, 100);
  ptp_wstr(&w, "microsoft.com: 1.0; android.com: 1.0;");
  ptp_w16(&w, 0);
  {
    unsigned kept = 0;
    for (unsigned i = 0; i < n; i++)
      if (!(f->no_partial && (ops[i] == PTP_OC_GetPartialObject ||
                              ops[i] == ANDROID_OC_GetPartialObject64)))
        kept++;
    ptp_w32(&w, kept);
    for (unsigned i = 0; i < n; i++)
      if (!(f->no_partial && (ops[i] == PTP_OC_GetPartialObject ||
                              ops[i] == ANDROID_OC_GetPartialObject64)))
        ptp_w16(&w, ops[i]);
  }
  for (unsigned k = 0; k < 4; k++)
    ptp_w32(&w, 0);                       /* events, properties, capture and playback formats */
  ptp_wstr(&w, "Google");
  ptp_wstr(&w, "Pixel 7");
  ptp_wstr(&w, "1.0");
  ptp_wstr(&w, "0123456789");
  return w.n;
}

static size_t storage_info(fake_t *f, uint32_t id, uint8_t *b, size_t size)
{
  ptp_writer_t w = { b, 0, size, false };
  uint64_t     used = 0;

  for (unsigned i = 0; i < FAKE_OBJS; i++)
    if (f->obj[i].used && f->obj[i].storage == id)
      used += f->obj[i].size;
  ptp_w16(&w, id == SDCARD ? 4 : 3);      /* removable RAM, fixed RAM */
  ptp_w16(&w, 2);                         /* generic hierarchical */
  ptp_w16(&w, PTP_AC_ReadWrite);
  ptp_w64(&w, 128ull << 30);
  ptp_w64(&w, (100ull << 30) - used);
  ptp_w32(&w, 0xFFFFFFFFu);
  ptp_wstr(&w, id == SDCARD ? "SD card" : "Internal shared storage");
  ptp_wstr(&w, "");
  return w.n;
}

static size_t object_info(fake_obj_t *o, uint8_t *b, size_t size)
{
  ptp_objectinfo_t oi;

  memset(&oi, 0, sizeof oi);
  oi.storage = o->storage;
  oi.format = o->dir ? PTP_OFC_Association : 0x3801;
  oi.size32 = o->size > 0xFFFFFFFEull ? 0xFFFFFFFFu : (uint32_t)o->size;
  oi.parent = o->parent;
  oi.assoc_type = o->dir ? 1 : 0;
  snprintf(oi.name, sizeof oi.name, "%s", o->name);
  snprintf(oi.modified, sizeof oi.modified, "20261203T120000");
  return ptp_make_objectinfo(&oi, b, size);
}

/* --- commands ------------------------------------------------------------------------- */

static uint32_t le32(const uint8_t *p)
{
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool wants_data(uint16_t op)
{
  return op == PTP_OC_SendObjectInfo || op == PTP_OC_SendObject || op == MTP_OC_SetObjectPropValue;
}

static void process(fake_t *f, const uint8_t *cmd, const uint8_t *payload, size_t plen)
{
  uint32_t len = le32(cmd);
  uint16_t op = (uint16_t)(cmd[6] | cmd[7] << 8);
  uint32_t tid = le32(cmd + 8), p[5] = { 0 };
  unsigned np = (len - 12) / 4;
  static uint8_t b[1 << 16];

  for (unsigned i = 0; i < np && i < 5; i++)
    p[i] = le32(cmd + 12 + 4 * i);
  f->commands++;
  if (f->busy > 0 && op != PTP_OC_OpenSession && op != PTP_OC_GetDeviceInfo) {
    f->busy--;
    respond(f, PTP_RC_DeviceBusy, tid, NULL, 0);
    return;
  }
  if (!f->session && op != PTP_OC_OpenSession && op != PTP_OC_GetDeviceInfo) {
    respond(f, PTP_RC_SessionNotOpen, tid, NULL, 0);
    return;
  }
  switch (op) {
  case PTP_OC_GetDeviceInfo:
    data(f, op, tid, b, device_info(f, b, sizeof b));
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  case PTP_OC_OpenSession:
    if (f->session) {
      respond(f, PTP_RC_SessionAlreadyOpen, tid, NULL, 0);
      return;
    }
    f->session = true;
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  case PTP_OC_CloseSession:
    f->session = false;
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  case PTP_OC_GetStorageIDs: {
    ptp_writer_t w = { b, 0, sizeof b, false };
    unsigned     n = f->locked ? 0 : f->sd_card ? 2 : 1;
    ptp_w32(&w, n);
    if (n > 0)
      ptp_w32(&w, INTERNAL);
    if (n > 1)
      ptp_w32(&w, SDCARD);
    data(f, op, tid, b, w.n);
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  }
  case PTP_OC_GetStorageInfo:
    if (f->locked || (p[0] != INTERNAL && !(f->sd_card && p[0] == SDCARD))) {
      respond(f, f->locked ? PTP_RC_StoreNotAvailable : PTP_RC_InvalidStorageID, tid, NULL, 0);
      return;
    }
    data(f, op, tid, b, storage_info(f, p[0], b, sizeof b));
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  case PTP_OC_GetObjectHandles: {
    ptp_writer_t w = { b, 0, sizeof b, false };
    uint32_t     parent = p[2] == 0xFFFFFFFFu ? 0 : p[2], n = 0;
    for (unsigned i = 0; i < FAKE_OBJS; i++)
      if (f->obj[i].used && f->obj[i].storage == p[0] && f->obj[i].parent == parent)
        n++;
    ptp_w32(&w, n);
    for (unsigned i = 0; i < FAKE_OBJS; i++)
      if (f->obj[i].used && f->obj[i].storage == p[0] && f->obj[i].parent == parent)
        ptp_w32(&w, f->obj[i].handle);
    data(f, op, tid, b, w.n);
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  }
  case PTP_OC_GetObjectInfo: {
    fake_obj_t *o = by_handle(f, p[0]);
    f->count_getinfo++;
    if (o == NULL) {
      respond(f, PTP_RC_InvalidObjectHandle, tid, NULL, 0);
      return;
    }
    data(f, op, tid, b, object_info(o, b, sizeof b));
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  }
  case MTP_OC_GetObjectPropValue: {
    fake_obj_t  *o = by_handle(f, p[0]);
    ptp_writer_t w = { b, 0, sizeof b, false };
    if (o == NULL || p[1] != MTP_OPC_ObjectSize) {
      respond(f, o == NULL ? PTP_RC_InvalidObjectHandle : PTP_RC_ParameterNotSupported, tid, NULL, 0);
      return;
    }
    ptp_w64(&w, o->size);
    data(f, op, tid, b, w.n);
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  }
  case PTP_OC_GetObject: {
    fake_obj_t *o = by_handle(f, p[0]);
    f->count_getobject++;
    if (o == NULL || o->dir) {
      respond(f, PTP_RC_InvalidObjectHandle, tid, NULL, 0);
      return;
    }
    data(f, op, tid, o->data, (size_t)o->size);
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  }
  case PTP_OC_GetPartialObject:
  case ANDROID_OC_GetPartialObject64: {
    fake_obj_t *o = by_handle(f, p[0]);
    uint64_t    off = op == PTP_OC_GetPartialObject ? p[1] : (uint64_t)p[2] << 32 | p[1];
    uint32_t    want = op == PTP_OC_GetPartialObject ? p[2] : p[3], got;
    f->count_partial++;
    if (f->no_partial) {
      respond(f, PTP_RC_OperationNotSupported, tid, NULL, 0);
      return;
    }
    if (o == NULL || o->dir) {
      respond(f, PTP_RC_InvalidObjectHandle, tid, NULL, 0);
      return;
    }
    got = off >= o->size ? 0 : o->size - off < want ? (uint32_t)(o->size - off) : want;
    data(f, op, tid, o->data + (off < o->size ? off : 0), got);
    respond(f, PTP_RC_OK, tid, &got, 1);
    return;
  }
  case PTP_OC_DeleteObject: {
    fake_obj_t *o = by_handle(f, p[0]);
    f->count_delete++;
    if (o == NULL) {
      respond(f, PTP_RC_InvalidObjectHandle, tid, NULL, 0);
      return;
    }
    del(f, o);
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  }
  case PTP_OC_MoveObject: {
    fake_obj_t *o = by_handle(f, p[0]);
    if (f->no_rename) {
      respond(f, PTP_RC_OperationNotSupported, tid, NULL, 0);
      return;
    }
    if (o == NULL) {
      respond(f, PTP_RC_InvalidObjectHandle, tid, NULL, 0);
      return;
    }
    o->parent = p[2] == 0xFFFFFFFFu ? 0 : p[2];
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  }
  case PTP_OC_SendObjectInfo: {
    ptp_objectinfo_t oi;
    fake_obj_t      *o;
    uint32_t         parent = p[1] == 0xFFFFFFFFu ? 0 : p[1], r[3];
    if (!ptp_parse_objectinfo(payload, plen, &oi)) {
      respond(f, PTP_RC_GeneralError, tid, NULL, 0);
      return;
    }
    if (f->refuse_same_name && fake_find(f, parent, oi.name) != NULL) {
      respond(f, PTP_RC_GeneralError, tid, NULL, 0);
      return;
    }
    o = fake_add(f, p[0], parent, oi.name, oi.format == PTP_OFC_Association, NULL, 0);
    f->pending = oi.format == PTP_OFC_Association ? 0 : o->handle;
    r[0] = p[0]; r[1] = p[1]; r[2] = o->handle;
    respond(f, PTP_RC_OK, tid, r, 3);
    return;
  }
  case PTP_OC_SendObject: {
    fake_obj_t *o = by_handle(f, f->pending);
    f->count_send++;
    if (o == NULL) {
      respond(f, PTP_RC_GeneralError, tid, NULL, 0);
      return;
    }
    free(o->data);
    o->data = plen ? malloc(plen) : NULL;
    if (plen)
      memcpy(o->data, payload, plen);
    o->size = plen;
    f->pending = 0;
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  }
  case MTP_OC_SetObjectPropValue: {
    fake_obj_t  *o = by_handle(f, p[0]);
    ptp_reader_t r = { payload, plen, 0, false };
    if (o == NULL || p[1] != MTP_OPC_ObjectFileName) {
      respond(f, PTP_RC_InvalidObjectHandle, tid, NULL, 0);
      return;
    }
    ptp_rstr(&r, o->name, sizeof o->name);
    respond(f, PTP_RC_OK, tid, NULL, 0);
    return;
  }
  }
  respond(f, PTP_RC_OperationNotSupported, tid, NULL, 0);
}

/* --- the pipes ------------------------------------------------------------------------ */

static int f_out(void *ctx, const void *buf, size_t n, unsigned ms)
{
  fake_t *f = ctx;

  (void)ms;
  if (f->gone)
    return PTP_IO_GONE;
  if (n == 0) {
    f->zlps_seen++;
    return PTP_IO_OK;
  }
  if (f->inlen + n > f->incap) {
    size_t cap = f->incap ? f->incap : 65536;
    while (cap < f->inlen + n)
      cap *= 2;
    f->inbox = realloc(f->inbox, cap);
    f->incap = cap;
  }
  memcpy(f->inbox + f->inlen, buf, n);
  f->inlen += n;
  /* Whole containers taken off the front. */
  for (;;) {
    uint32_t len;
    if (f->inlen < 12)
      return PTP_IO_OK;
    len = le32(f->inbox);
    if (len == 0xFFFFFFFFu || f->inlen < len)
      return PTP_IO_OK;
    if (f->inbox[4] == PTP_COMMAND) {
      uint16_t op = (uint16_t)(f->inbox[6] | f->inbox[7] << 8);
      if (wants_data(op)) {
        memcpy(f->cmd, f->inbox, len < 32 ? len : 32);
        f->have_cmd = true;
      } else
        process(f, f->inbox, NULL, 0);
    } else if (f->inbox[4] == PTP_DATA && f->have_cmd) {
      f->have_cmd = false;
      process(f, f->cmd, f->inbox + 12, len - 12);
    }
    memmove(f->inbox, f->inbox + len, f->inlen - len);
    f->inlen -= len;
  }
}

static int f_in(void *ctx, void *buf, size_t max, size_t *got, unsigned ms)
{
  fake_t *f = ctx;
  size_t  end, n;

  (void)ms;
  *got = 0;
  if (f->gone_after == 0)
    f->gone = true;
  if (f->gone_after > 0)
    f->gone_after--;
  if (f->gone)
    return PTP_IO_GONE;
  if (max % f->packet != 0)
    return PTP_IO_ERROR;                  /* not whole packets: babble on real hardware */
  if (f->xat >= f->nx)
    return PTP_IO_TIMEOUT;                /* nothing to say */
  end = f->xfer_end[f->xat];
  n = end - f->outat;
  if (n > max)
    n = max;                              /* the transfer goes on in the next read */
  memcpy(buf, f->outq + f->outat, n);
  f->outat += n;
  *got = n;
  if (f->outat == end)
    f->xat++;
  if (f->xat == f->nx) {
    f->xat = f->nx = 0;
    f->outat = f->outlen = 0;
  }
  return PTP_IO_OK;
}

ptp_transport_t fake_transport(fake_t *f)
{
  ptp_transport_t t = { f, f->packet, f_out, f_in };
  return t;
}
