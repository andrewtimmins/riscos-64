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

/* cups.c: libcups.so.2, RiscOS-64's own CUPS client library on PrintSpool
 * (Doc.Plans.Printing P6), with no CUPS server: the same idea as libpulse
 * on SoundStream.  Written from CUPS's published API documentation
 * (cups.h, ipp.h, http.h as documented at cups.org; the API is Apache
 * 2.0) alone; no CUPS source.
 *
 *   destinations   cupsGetDests(2), cupsGetNamedDest, cupsGetDest,
 *                  cupsEnumDests, cupsFreeDests, cupsGetDefault(2): the
 *                  machine's printers (PrintSpool_EnumeratePrinters), the
 *                  default one marked, each with the options a CUPS client
 *                  reads (printer-info, printer-make-and-model,
 *                  printer-state, printer-type, device-uri, ...)
 *   printing       cupsPrintFile(2), cupsPrintFiles(2): PrintSpool_Submit,
 *                  the options as IPP's (copies, media, sides, ...);
 *                  cupsCreateJob, cupsStartDocument, cupsWriteRequestData,
 *                  cupsFinishDocument (and the Dest forms Chromium uses):
 *                  the document gathered in a file, then submitted
 *   jobs           cupsGetJobs(2), cupsFreeJobs, cupsCancelJob(2)
 *   IPP            ippNew, ippNewRequest, ippAdd*, ippFind*, ippGet*,
 *                  ippDelete and the rest a client builds requests with;
 *                  cupsDoRequest and cupsDoFileRequest answer CUPS-Get-
 *                  Printers, CUPS-Get-Default, Get-Printer-Attributes,
 *                  Print-Job, Get-Jobs and Cancel-Job here, from
 *                  PrintSpool, as cupsd would
 *   the rest       cupsServer, ippPort, cupsUser and their setters, the
 *                  last error, options; PPD calls find no PPD (printers
 *                  here are driverless), as on a CUPS 3 system
 *
 * A Linux program sees its printers and prints to them as through CUPS;
 * every job goes to PrintSpool's queue, where the RISC OS desktop's jobs
 * are.  Wine's winspool reaches it through this library too. */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include "filenames.h"

#define E __attribute__((visibility("default")))

/* --- RISC OS ---------------------------------------------------------------- */

#define PrintSpool_Submit            0x82740L
#define PrintSpool_Control           0x82741L
#define PrintSpool_EnumerateJobs     0x82742L
#define PrintSpool_EnumeratePrinters 0x82745L
#define PrintSpool_PrinterAttributes 0x82746L
#define PrintSpool_SetPrinter        0x82747L
#define XOS_Bit                      0x20000L

/* A SWI (X form) with eight registers in and out; nonzero for an error,
 * whose text is kept for cupsLastErrorString. */
static __thread char swi_error[256];

static int swi(long number, long r[8])
{
  register long x0 __asm__("x0") = r[0];
  register long x1 __asm__("x1") = r[1];
  register long x2 __asm__("x2") = r[2];
  register long x3 __asm__("x3") = r[3];
  register long x4 __asm__("x4") = r[4];
  register long x5 __asm__("x5") = r[5];
  register long x6 __asm__("x6") = r[6];
  register long x7 __asm__("x7") = r[7];
  register long x10 __asm__("x10") = number | XOS_Bit;
  long nzcv;

  __asm__ volatile("svc #0\n\tmrs %9, nzcv"
                   : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5), "+r"(x6),
                     "+r"(x7), "+r"(x10), "=r"(nzcv)
                   :
                   : "memory", "cc", "x8", "x9", "x11", "x12", "x13", "x14", "x15", "x16", "x17");
  r[0] = x0; r[1] = x1; r[2] = x2; r[3] = x3;
  r[4] = x4; r[5] = x5; r[6] = x6; r[7] = x7;
  if ((nzcv >> 28 & 1) != 0) {
    snprintf(swi_error, sizeof swi_error, "%s", (const char *)x0 + 4);
    return 1;
  }
  return 0;
}

/* --- types (cups.h, ipp.h, http.h: their layouts, which programs use) -------- */

typedef struct { char *name, *value; } cups_option_t;
typedef struct {
  char          *name, *instance;
  int            is_default;
  int            num_options;
  cups_option_t *options;
} cups_dest_t;
typedef struct {
  int    id;
  char  *dest, *title, *user, *format;
  int    state;
  int    size, priority;
  time_t completed_time, creation_time, processing_time;
} cups_job_t;
typedef struct { int status; } http_t;
typedef struct cups_dinfo_s { int unused; } cups_dinfo_t;

typedef union {
  int integer;
  char boolean;
  unsigned char date[11];
  struct { int xres, yres, units; } resolution;
  struct { int lower, upper; } range;
  struct { char *language, *text; } string;
  struct { int length; void *data; } unknown;
  struct ipp_s *collection;
} ipp_value_t;

typedef struct ipp_attribute_s {
  struct ipp_attribute_s *next;
  int                     group_tag, value_tag;
  char                   *name;
  int                     num_values;
  ipp_value_t             values[1];
} ipp_attribute_t;

typedef struct ipp_s {
  int              state;
  int              version[2];          /* request: operation_id / status_code in op_status */
  int              op_status;
  int              request_id;
  ipp_attribute_t *attrs, *last, *current;
  int              curtag;
  int              use;
} ipp_t;

/* Tags and codes. */
enum { IPP_TAG_ZERO = 0, IPP_TAG_OPERATION, IPP_TAG_JOB, IPP_TAG_END, IPP_TAG_PRINTER,
       IPP_TAG_UNSUPPORTED_GROUP, IPP_TAG_SUBSCRIPTION, IPP_TAG_EVENT_NOTIFICATION };
#define IPP_TAG_UNSUPPORTED_VALUE 0x10
#define IPP_TAG_DEFAULT  0x11
#define IPP_TAG_UNKNOWN  0x12
#define IPP_TAG_NOVALUE  0x13
#define IPP_TAG_INTEGER  0x21
#define IPP_TAG_BOOLEAN  0x22
#define IPP_TAG_ENUM     0x23
#define IPP_TAG_STRING   0x30
#define IPP_TAG_DATE     0x31
#define IPP_TAG_RESOLUTION 0x32
#define IPP_TAG_RANGE    0x33
#define IPP_TAG_BEGIN_COLLECTION 0x34
#define IPP_TAG_TEXTLANG 0x35
#define IPP_TAG_NAMELANG 0x36
#define IPP_TAG_TEXT     0x41
#define IPP_TAG_NAME     0x42
#define IPP_TAG_KEYWORD  0x44
#define IPP_TAG_URI      0x45
#define IPP_TAG_URISCHEME 0x46
#define IPP_TAG_CHARSET  0x47
#define IPP_TAG_LANGUAGE 0x48
#define IPP_TAG_MIMETYPE 0x49
#define IPP_TAG_CUPS_MASK  0x7FFFFFFF
#define IPP_TAG_CUPS_CONST (-0x7FFFFFFF - 1)

#define IPP_OP_PRINT_JOB               0x0002
#define IPP_OP_VALIDATE_JOB            0x0004
#define IPP_OP_CREATE_JOB              0x0005
#define IPP_OP_SEND_DOCUMENT           0x0006
#define IPP_OP_CANCEL_JOB              0x0008
#define IPP_OP_GET_JOB_ATTRIBUTES      0x0009
#define IPP_OP_GET_JOBS                0x000A
#define IPP_OP_GET_PRINTER_ATTRIBUTES  0x000B
#define IPP_OP_CUPS_GET_DEFAULT        0x4001
#define IPP_OP_CUPS_GET_PRINTERS       0x4002

#define IPP_STATUS_OK                  0x0000
#define IPP_STATUS_ERROR_BAD_REQUEST   0x0400
#define IPP_STATUS_ERROR_NOT_FOUND     0x0406
#define IPP_STATUS_ERROR_NOT_POSSIBLE  0x0404
#define IPP_STATUS_ERROR_INTERNAL      0x0500
#define IPP_STATUS_ERROR_OPERATION_NOT_SUPPORTED 0x0501

/* printer-type bits (cups.h cups_ptype_t). */
#define CUPS_PRINTER_LOCAL     0x0000
#define CUPS_PRINTER_BW        0x0004
#define CUPS_PRINTER_COLOR     0x0008
#define CUPS_PRINTER_DUPLEX    0x0010
#define CUPS_PRINTER_COPIES    0x0100
#define CUPS_PRINTER_COLLATE   0x0200
#define CUPS_PRINTER_DEFAULT   0x20000
#define CUPS_PRINTER_MFP       0x4000000

static __thread int  last_status;
static __thread char last_message[256];
static char          user_name[64];

static void set_error(int status, const char *message)
{
  last_status = status;
  snprintf(last_message, sizeof last_message, "%s", message != NULL ? message : "");
}

/* --- options ---------------------------------------------------------------------- */

E int cupsAddOption(const char *name, const char *value, int num_options, cups_option_t **options)
{
  cups_option_t *o;

  if (name == NULL || value == NULL || options == NULL || num_options < 0)
    return num_options;
  for (int i = 0; i < num_options; i++)
    if (strcasecmp((*options)[i].name, name) == 0) {
      char *v = strdup(value);
      if (v == NULL)
        return num_options;
      free((*options)[i].value);
      (*options)[i].value = v;
      return num_options;
    }
  o = realloc(*options, (size_t)(num_options + 1) * sizeof *o);
  if (o == NULL)
    return num_options;
  *options = o;
  o[num_options].name = strdup(name);
  o[num_options].value = strdup(value);
  return num_options + 1;
}

E int cupsAddIntegerOption(const char *name, int value, int num_options, cups_option_t **options)
{
  char v[16];

  snprintf(v, sizeof v, "%d", value);
  return cupsAddOption(name, v, num_options, options);
}

E const char *cupsGetOption(const char *name, int num_options, cups_option_t *options)
{
  if (name == NULL || options == NULL)
    return NULL;
  for (int i = 0; i < num_options; i++)
    if (strcasecmp(options[i].name, name) == 0)
      return options[i].value;
  return NULL;
}

E int cupsGetIntegerOption(const char *name, int num_options, cups_option_t *options)
{
  const char *v = cupsGetOption(name, num_options, options);

  return v != NULL ? atoi(v) : -0x7FFFFFFF - 1;
}

E int cupsRemoveOption(const char *name, int num_options, cups_option_t **options)
{
  for (int i = 0; options != NULL && i < num_options; i++)
    if (strcasecmp((*options)[i].name, name) == 0) {
      free((*options)[i].name);
      free((*options)[i].value);
      memmove(&(*options)[i], &(*options)[i + 1], (size_t)(num_options - i - 1) * sizeof **options);
      return num_options - 1;
    }
  return num_options;
}

E void cupsFreeOptions(int num_options, cups_option_t *options)
{
  for (int i = 0; options != NULL && i < num_options; i++) {
    free(options[i].name);
    free(options[i].value);
  }
  free(options);
}

/* "a=b c='d e' f" (cups_option_t's text form, lp's -o). */
E int cupsParseOptions(const char *arg, int num_options, cups_option_t **options)
{
  char *copy, *p;

  if (arg == NULL || (copy = strdup(arg)) == NULL)
    return num_options;
  p = copy;
  while (*p != '\0') {
    char *name, *value = NULL, *end;
    while (*p == ' ' || *p == '\t' || *p == ',')
      p++;
    if (*p == '\0')
      break;
    name = p;
    while (*p != '\0' && *p != '=' && *p != ' ' && *p != '\t')
      p++;
    if (*p == '=') {
      *p++ = '\0';
      if (*p == '\'' || *p == '"') {
        char q = *p++;
        value = p;
        end = strchr(p, q);
        p = end != NULL ? end + 1 : p + strlen(p);
        if (end != NULL)
          *end = '\0';
      } else {
        value = p;
        while (*p != '\0' && *p != ' ' && *p != '\t')
          p++;
        if (*p != '\0')
          *p++ = '\0';
      }
    } else if (*p != '\0')
      *p++ = '\0';
    if (strncasecmp(name, "no", 2) == 0 && value == NULL)
      num_options = cupsAddOption(name + 2, "false", num_options, options);
    else
      num_options = cupsAddOption(name, value != NULL ? value : "true", num_options, options);
  }
  free(copy);
  return num_options;
}

/* The options as PrintSpool's text (Doc.Plans.Printing 3.5): IPP's own
 * names, with lp's older ones turned into them. */
static void options_text(int n, cups_option_t *o, char *out, size_t size)
{
  size_t at = 0;

  out[0] = '\0';
  for (int i = 0; i < n; i++) {
    const char *k = o[i].name, *v = o[i].value;
    if (strcasecmp(k, "PageSize") == 0 || strcasecmp(k, "media") == 0) {
      k = "media";
      if (strcasecmp(v, "A4") == 0)
        v = "iso_a4_210x297mm";
      else if (strcasecmp(v, "Letter") == 0)
        v = "na_letter_8.5x11in";
      else if (strcasecmp(v, "A5") == 0)
        v = "iso_a5_148x210mm";
      else if (strcasecmp(v, "Legal") == 0)
        v = "na_legal_8.5x14in";
    } else if (strcasecmp(k, "Duplex") == 0) {
      k = "sides";
      v = strcasecmp(v, "DuplexNoTumble") == 0 ? "two-sided-long-edge"
        : strcasecmp(v, "DuplexTumble") == 0 ? "two-sided-short-edge" : "one-sided";
    } else if (strcasecmp(k, "ColorModel") == 0) {
      k = "print-color-mode";
      v = strcasecmp(v, "Gray") == 0 || strcasecmp(v, "Grayscale") == 0 ? "monochrome" : "color";
    } else if (strcasecmp(k, "landscape") == 0) {
      k = "orientation-requested";
      v = "4";
    } else if (strcasecmp(k, "copies") != 0 && strcasecmp(k, "sides") != 0 &&
               strcasecmp(k, "print-color-mode") != 0 && strcasecmp(k, "page-ranges") != 0 &&
               strcasecmp(k, "number-up") != 0 && strcasecmp(k, "orientation-requested") != 0 &&
               strcasecmp(k, "print-quality") != 0 && strcasecmp(k, "job-hold-until") != 0 &&
               strcasecmp(k, "media-source") != 0 && strcasecmp(k, "media-type") != 0 &&
               strcasecmp(k, "print-scaling") != 0 && strcasecmp(k, "output-bin") != 0 &&
               strcasecmp(k, "multiple-document-handling") != 0)
      continue;                              /* not one PrintSpool knows */
    if (at < size)
      at += (size_t)snprintf(out + at, size - at, "%s=%s\n", k, v);
  }
}

/* --- the printers -------------------------------------------------------------------- */

typedef struct {
  uint32_t flags, state, queued, backend;
  char     name[32], model[64], uri[112], reason[32];
} ps_printer_t;

/* Every printer PrintSpool has; count back. */
static ps_printer_t *printers(int *count)
{
  ps_printer_t *all = NULL;
  int           n = 0;
  long          next = 0;
  unsigned char buf[256 * 16];

  for (int rounds = 0; rounds < 64 && next != -1; rounds++) {
    long r[8] = { 0, (long)buf, (long)sizeof buf, next };
    if (swi(PrintSpool_EnumeratePrinters, r)) {
      set_error(IPP_STATUS_ERROR_INTERNAL, swi_error);
      break;
    }
    next = r[3];
    if (r[4] > 0) {
      ps_printer_t *more = realloc(all, (size_t)(n + r[4]) * sizeof *more);
      if (more == NULL)
        break;
      all = more;
      memcpy(all + n, buf, (size_t)r[4] * sizeof *all);
      for (long k = 0; k < r[4]; k++) {
        all[n + k].name[31] = all[n + k].model[63] = all[n + k].uri[111] = all[n + k].reason[31] = '\0';
      }
      n += (int)r[4];
    }
    if (r[4] == 0)
      break;
  }
  *count = n;
  return all;
}

/* One key's value from PrintSpool_PrinterAttributes' text. */
static char *attributes_of(const char *name)
{
  char *buf = malloc(8192);
  long  r[8] = { 0, (long)name, (long)buf, 8191 };

  if (buf == NULL)
    return NULL;
  if (swi(PrintSpool_PrinterAttributes, r)) {
    free(buf);
    return NULL;
  }
  buf[r[4] >= 0 && r[4] < 8191 ? r[4] : 8191] = '\0';
  return buf;
}

static const char *attr_value(const char *text, const char *key, char *out, size_t size)
{
  size_t kl = strlen(key);

  for (const char *p = text; p != NULL && *p != '\0';) {
    const char *eol = strchr(p, '\n');
    size_t      n = eol != NULL ? (size_t)(eol - p) : strlen(p);
    if (n > kl && strncmp(p, key, kl) == 0 && p[kl] == '=') {
      snprintf(out, size, "%.*s", (int)(n - kl - 1), p + kl + 1);
      return out;
    }
    p = eol != NULL ? eol + 1 : NULL;
  }
  return NULL;
}

static int printer_type(const ps_printer_t *p)
{
  return CUPS_PRINTER_LOCAL | CUPS_PRINTER_COPIES | CUPS_PRINTER_COLLATE |
         ((p->flags & 8u) != 0 ? CUPS_PRINTER_COLOR : CUPS_PRINTER_BW) |
         ((p->flags & 16u) != 0 ? CUPS_PRINTER_DUPLEX : 0) | ((p->flags & 1u) != 0 ? CUPS_PRINTER_DEFAULT : 0);
}

static void dest_of(cups_dest_t *d, const ps_printer_t *p)
{
  char  v[64], *text = attributes_of(p->name), loc[128];

  memset(d, 0, sizeof *d);
  d->name = strdup(p->name);
  d->is_default = (p->flags & 1u) != 0;
  d->num_options = cupsAddOption("printer-info", p->name, d->num_options, &d->options);
  d->num_options = cupsAddOption("printer-make-and-model", p->model[0] != '\0' ? p->model : "Printer",
                                 d->num_options, &d->options);
  snprintf(v, sizeof v, "%u", p->state != 0 ? p->state : 3);
  d->num_options = cupsAddOption("printer-state", v, d->num_options, &d->options);
  d->num_options = cupsAddOption("printer-state-reasons", p->reason[0] != '\0' ? p->reason : "none",
                                 d->num_options, &d->options);
  snprintf(v, sizeof v, "%d", printer_type(p));
  d->num_options = cupsAddOption("printer-type", v, d->num_options, &d->options);
  d->num_options = cupsAddOption("printer-is-accepting-jobs", (p->flags & 4u) != 0 ? "true" : "false",
                                 d->num_options, &d->options);
  d->num_options = cupsAddOption("printer-is-shared", "false", d->num_options, &d->options);
  d->num_options = cupsAddOption("device-uri", p->uri, d->num_options, &d->options);
  snprintf(loc, sizeof loc, "ipp://localhost/printers/%s", p->name);
  d->num_options = cupsAddOption("printer-uri-supported", loc, d->num_options, &d->options);
  if (text != NULL) {
    if (attr_value(text, "printer-location", loc, sizeof loc) != NULL)
      d->num_options = cupsAddOption("printer-location", loc, d->num_options, &d->options);
    if (attr_value(text, "media-default", loc, sizeof loc) != NULL)
      d->num_options = cupsAddOption("media", loc, d->num_options, &d->options);
    free(text);
  }
}

E int cupsGetDests2(http_t *http, cups_dest_t **dests)
{
  int           n = 0;
  ps_printer_t *p = printers(&n);
  cups_dest_t  *d;

  (void)http;
  *dests = NULL;
  if (n == 0) {
    free(p);
    return 0;
  }
  if ((d = calloc((size_t)n, sizeof *d)) == NULL) {
    free(p);
    return 0;
  }
  for (int i = 0; i < n; i++)
    dest_of(&d[i], &p[i]);
  free(p);
  *dests = d;
  set_error(IPP_STATUS_OK, NULL);
  return n;
}

E int cupsGetDests(cups_dest_t **dests)
{
  return cupsGetDests2(NULL, dests);
}

E void cupsFreeDests(int num_dests, cups_dest_t *dests)
{
  for (int i = 0; dests != NULL && i < num_dests; i++) {
    free(dests[i].name);
    free(dests[i].instance);
    cupsFreeOptions(dests[i].num_options, dests[i].options);
  }
  free(dests);
}

E cups_dest_t *cupsGetDest(const char *name, const char *instance, int num_dests, cups_dest_t *dests)
{
  for (int i = 0; dests != NULL && i < num_dests; i++)
    if ((name == NULL ? dests[i].is_default : strcasecmp(dests[i].name, name) == 0) &&
        (instance == NULL || (dests[i].instance != NULL && strcasecmp(dests[i].instance, instance) == 0)))
      return &dests[i];
  return NULL;
}

E cups_dest_t *cupsGetNamedDest(http_t *http, const char *name, const char *instance)
{
  int           n = 0;
  ps_printer_t *p = printers(&n);
  cups_dest_t  *d = NULL;

  (void)http;
  (void)instance;
  for (int i = 0; i < n && d == NULL; i++)
    if (name == NULL ? (p[i].flags & 1u) != 0 : strcasecmp(p[i].name, name) == 0) {
      if ((d = calloc(1, sizeof *d)) != NULL)
        dest_of(d, &p[i]);
    }
  free(p);
  if (d == NULL)
    set_error(IPP_STATUS_ERROR_NOT_FOUND, "No such printer");
  return d;
}

E int cupsCopyDest(cups_dest_t *dest, int num_dests, cups_dest_t **dests)
{
  cups_dest_t *more;

  if (dest == NULL || dests == NULL)
    return num_dests;
  if ((more = realloc(*dests, (size_t)(num_dests + 1) * sizeof *more)) == NULL)
    return num_dests;
  *dests = more;
  memset(&more[num_dests], 0, sizeof *more);
  more[num_dests].name = strdup(dest->name);
  more[num_dests].is_default = dest->is_default;
  for (int i = 0; i < dest->num_options; i++)
    more[num_dests].num_options = cupsAddOption(dest->options[i].name, dest->options[i].value,
                                                more[num_dests].num_options, &more[num_dests].options);
  return num_dests + 1;
}

typedef int (*cups_dest_cb_t)(void *user_data, unsigned flags, cups_dest_t *dest);

E int cupsEnumDests(unsigned flags, int msec, int *cancel, unsigned type, unsigned mask,
                    cups_dest_cb_t cb, void *user_data)
{
  cups_dest_t *d = NULL;
  int          n = cupsGetDests2(NULL, &d);

  (void)flags;
  (void)msec;
  for (int i = 0; i < n; i++) {
    int t = atoi(cupsGetOption("printer-type", d[i].num_options, d[i].options) ?: "0");
    if (cancel != NULL && *cancel)
      break;
    if ((t & (int)mask) != (int)(type & mask))
      continue;
    if (!cb(user_data, 0, &d[i]))
      break;
  }
  cupsFreeDests(n, d);
  return 1;
}

E const char *cupsGetDefault2(http_t *http)
{
  static __thread char name[32];
  int                  n = 0;
  ps_printer_t        *p = printers(&n);

  (void)http;
  name[0] = '\0';
  for (int i = 0; i < n; i++)
    if ((p[i].flags & 1u) != 0)
      snprintf(name, sizeof name, "%s", p[i].name);
  free(p);
  return name[0] != '\0' ? name : NULL;
}

E const char *cupsGetDefault(void)
{
  return cupsGetDefault2(NULL);
}

E int cupsSetDests2(http_t *http, int num_dests, cups_dest_t *dests)
{
  (void)http;
  (void)num_dests;
  (void)dests;
  return 0;                                   /* lpoptions files are not kept here */
}

E void cupsSetDests(int num_dests, cups_dest_t *dests)
{
  (void)cupsSetDests2(NULL, num_dests, dests);
}

/* --- printing ------------------------------------------------------------------------- */

static int submit(const char *printer, const char *path, const char *title, int n, cups_option_t *o,
                  bool take)
{
  char  riscos[1024], text[2048];
  int   type = -1;
  long  r[8];

  if (filename_to_riscos(path, riscos, sizeof riscos, &type) != 0) {
    set_error(IPP_STATUS_ERROR_NOT_FOUND, "The file has no RISC OS name");
    return 0;
  }
  options_text(n, o, text, sizeof text);
  memset(r, 0, sizeof r);
  r[0] = take ? 1 : 0;
  r[1] = (long)riscos;
  r[2] = (long)printer;
  r[3] = text[0] != '\0' ? (long)text : 0;
  r[4] = (long)title;
  if (swi(PrintSpool_Submit, r)) {
    set_error(IPP_STATUS_ERROR_NOT_POSSIBLE, swi_error);
    return 0;
  }
  set_error(IPP_STATUS_OK, NULL);
  return (int)r[0];
}

E int cupsPrintFile2(http_t *http, const char *name, const char *filename, const char *title,
                     int num_options, cups_option_t *options)
{
  (void)http;
  return submit(name, filename, title != NULL ? title : filename, num_options, options, false);
}

E int cupsPrintFile(const char *name, const char *filename, const char *title, int num_options,
                    cups_option_t *options)
{
  return cupsPrintFile2(NULL, name, filename, title, num_options, options);
}

E int cupsPrintFiles2(http_t *http, const char *name, int num_files, const char **files,
                      const char *title, int num_options, cups_option_t *options)
{
  int id = 0;

  (void)http;
  for (int i = 0; i < num_files; i++)
    id = submit(name, files[i], title != NULL ? title : files[i], num_options, options, false);
  return id;
}

E int cupsPrintFiles(const char *name, int num_files, const char **files, const char *title,
                     int num_options, cups_option_t *options)
{
  return cupsPrintFiles2(NULL, name, num_files, files, title, num_options, options);
}

/* Create-Job and its documents: the document gathered in a file here,
 * submitted (taken: renamed into the spool) when it is finished. */
#define PENDING_MOST 8
static struct {
  int            id;                    /* ours, until submitted */
  char           printer[64], title[128], path[256];
  int            num_options;
  cups_option_t *options;
  FILE          *f;
} pending[PENDING_MOST];
static int next_pending = 0x40000000;

E int cupsCreateJob(http_t *http, const char *name, const char *title, int num_options,
                    cups_option_t *options)
{
  (void)http;
  for (int i = 0; i < PENDING_MOST; i++)
    if (pending[i].id == 0) {
      const char *tmp = getenv("TMPDIR");
      pending[i].id = next_pending++;
      snprintf(pending[i].printer, sizeof pending[i].printer, "%s", name);
      snprintf(pending[i].title, sizeof pending[i].title, "%s", title != NULL ? title : "Untitled");
      snprintf(pending[i].path, sizeof pending[i].path, "%s/cupsjob-%d-%d", tmp != NULL ? tmp : "/tmp",
               (int)getpid(), pending[i].id & 0xFFFF);
      pending[i].num_options = 0;
      pending[i].options = NULL;
      for (int k = 0; k < num_options; k++)
        pending[i].num_options = cupsAddOption(options[k].name, options[k].value, pending[i].num_options,
                                               &pending[i].options);
      pending[i].f = NULL;
      set_error(IPP_STATUS_OK, NULL);
      return pending[i].id;
    }
  set_error(IPP_STATUS_ERROR_NOT_POSSIBLE, "Too many jobs being made");
  return 0;
}

static int pending_of(int id)
{
  for (int i = 0; i < PENDING_MOST; i++)
    if (pending[i].id == id && id != 0)
      return i;
  return -1;
}

/* http_status_t: HTTP_STATUS_CONTINUE 100, OK 200, ERROR -1. */
E int cupsStartDocument(http_t *http, const char *name, int job_id, const char *docname,
                        const char *format, int last_document)
{
  int i = pending_of(job_id);

  (void)http;
  (void)name;
  (void)docname;
  (void)format;
  (void)last_document;
  if (i < 0)
    return -1;
  if (pending[i].f == NULL && (pending[i].f = fopen(pending[i].path, "wb")) == NULL) {
    set_error(IPP_STATUS_ERROR_INTERNAL, strerror(errno));
    return -1;
  }
  return 100;
}

/* The document being written, by the http_t it is written to: the one
 * open (cupsStartDocument gives no handle back). */
static int current_pending(void)
{
  for (int i = 0; i < PENDING_MOST; i++)
    if (pending[i].id != 0 && pending[i].f != NULL)
      return i;
  return -1;
}

E int cupsWriteRequestData(http_t *http, const char *buffer, size_t length)
{
  int i = current_pending();

  (void)http;
  if (i < 0 || fwrite(buffer, 1, length, pending[i].f) != length)
    return -1;
  return 100;
}

E int cupsFinishDocument(http_t *http, const char *name)
{
  int i = current_pending(), id;

  (void)http;
  (void)name;
  if (i < 0)
    return IPP_STATUS_ERROR_NOT_FOUND;
  fclose(pending[i].f);
  pending[i].f = NULL;
  id = submit(pending[i].printer, pending[i].path, pending[i].title, pending[i].num_options,
              pending[i].options, true);
  if (id == 0)
    unlink(pending[i].path);
  cupsFreeOptions(pending[i].num_options, pending[i].options);
  memset(&pending[i], 0, sizeof pending[i]);
  return id != 0 ? IPP_STATUS_OK : last_status;
}

E int cupsCloseJob(http_t *http, const char *name, int job_id)
{
  int i = pending_of(job_id);

  (void)http;
  (void)name;
  if (i >= 0 && pending[i].f == NULL) {
    cupsFreeOptions(pending[i].num_options, pending[i].options);
    memset(&pending[i], 0, sizeof pending[i]);
  }
  return IPP_STATUS_OK;
}

/* The destination forms (CUPS 1.6's), which Chromium uses. */
E int cupsCreateDestJob(http_t *http, cups_dest_t *dest, cups_dinfo_t *info, int *job_id,
                        const char *title, int num_options, cups_option_t *options)
{
  (void)info;
  *job_id = cupsCreateJob(http, dest->name, title, num_options, options);
  return *job_id != 0 ? IPP_STATUS_OK : last_status;
}

E int cupsStartDestDocument(http_t *http, cups_dest_t *dest, cups_dinfo_t *info, int job_id,
                            const char *docname, const char *format, int num_options,
                            cups_option_t *options, int last_document)
{
  (void)info;
  (void)num_options;
  (void)options;
  return cupsStartDocument(http, dest->name, job_id, docname, format, last_document);
}

E int cupsFinishDestDocument(http_t *http, cups_dest_t *dest, cups_dinfo_t *info)
{
  (void)info;
  return cupsFinishDocument(http, dest->name);
}

E int cupsCloseDestJob(http_t *http, cups_dest_t *dest, cups_dinfo_t *info, int job_id)
{
  (void)info;
  return cupsCloseJob(http, dest->name, job_id);
}

E cups_dinfo_t *cupsCopyDestInfo(http_t *http, cups_dest_t *dest)
{
  (void)http;
  (void)dest;
  return calloc(1, sizeof(cups_dinfo_t));
}

E void cupsFreeDestInfo(cups_dinfo_t *dinfo)
{
  free(dinfo);
}

E int cupsCheckDestSupported(http_t *http, cups_dest_t *dest, cups_dinfo_t *info, const char *option,
                             const char *value)
{
  (void)http;
  (void)dest;
  (void)info;
  (void)option;
  (void)value;
  return 1;
}

E http_t *cupsConnectDest(cups_dest_t *dest, unsigned flags, int msec, int *cancel, char *resource,
                          size_t resourcesize, void *cb, void *user_data)
{
  static http_t local;

  (void)dest;
  (void)flags;
  (void)msec;
  (void)cancel;
  (void)cb;
  (void)user_data;
  if (resource != NULL && resourcesize > 0)
    snprintf(resource, resourcesize, "/printers/%s", dest != NULL ? dest->name : "");
  return &local;
}

/* --- jobs --------------------------------------------------------------------------- */

typedef struct {
  uint32_t id, state, flags, owner;
  uint32_t pages, pages_done, copies, size;
  uint8_t  submitted[8], finished[8];
  uint32_t format, filetype;
  char     printer[32], title[96], reason[72];
} ps_job_t;

static time_t riscos_time(const uint8_t t[8])
{
  uint64_t cs = (uint64_t)t[0] | (uint64_t)t[1] << 8 | (uint64_t)t[2] << 16 | (uint64_t)t[3] << 24 |
                (uint64_t)t[4] << 32;
  /* centiseconds since 1900 to seconds since 1970 */
  return cs == 0 ? 0 : (time_t)(cs / 100 - 2208988800ull);
}

E int cupsGetJobs2(http_t *http, cups_job_t **jobs, const char *name, int myjobs, int whichjobs)
{
  unsigned char buf[256 * 16];
  long          next = 0;
  int           n = 0;
  cups_job_t   *all = NULL;

  (void)http;
  *jobs = NULL;
  for (int rounds = 0; rounds < 64 && next != -1; rounds++) {
    long r[8] = { (myjobs ? 0 : 1) | (whichjobs != 0 ? 2 : 0), (long)name, (long)buf, (long)sizeof buf, next };
    if (swi(PrintSpool_EnumerateJobs, r)) {
      set_error(IPP_STATUS_ERROR_INTERNAL, swi_error);
      break;
    }
    next = r[4];
    for (long k = 0; k < r[5]; k++) {
      ps_job_t    j;
      cups_job_t *more;
      memcpy(&j, buf + k * 256, sizeof j);
      j.printer[31] = j.title[95] = '\0';
      if (whichjobs == 1 && j.state < 7)        /* CUPS_WHICHJOBS_COMPLETED */
        continue;
      if (whichjobs == 0 && j.state >= 7)       /* CUPS_WHICHJOBS_ACTIVE */
        continue;
      if ((more = realloc(all, (size_t)(n + 1) * sizeof *more)) == NULL)
        break;
      all = more;
      memset(&all[n], 0, sizeof all[n]);
      all[n].id = (int)j.id;
      all[n].dest = strdup(j.printer);
      all[n].title = strdup(j.title);
      all[n].user = strdup(user_name[0] != '\0' ? user_name : "user");
      all[n].format = strdup(j.format == 0 ? "application/pdf" : j.format == 1 ? "application/postscript"
                             : "application/octet-stream");
      all[n].state = (int)j.state;
      all[n].size = (int)(j.size / 1024);
      all[n].priority = 50;
      all[n].creation_time = riscos_time(j.submitted);
      all[n].completed_time = riscos_time(j.finished);
      n++;
    }
    if (r[5] == 0)
      break;
  }
  *jobs = all;
  return n;
}

E int cupsGetJobs(cups_job_t **jobs, const char *name, int myjobs, int whichjobs)
{
  return cupsGetJobs2(NULL, jobs, name, myjobs, whichjobs);
}

E void cupsFreeJobs(int num_jobs, cups_job_t *jobs)
{
  for (int i = 0; jobs != NULL && i < num_jobs; i++) {
    free(jobs[i].dest);
    free(jobs[i].title);
    free(jobs[i].user);
    free(jobs[i].format);
  }
  free(jobs);
}

E int cupsCancelJob2(http_t *http, const char *name, int job_id, int purge)
{
  long r[8] = { purge ? 9 : 4, job_id };

  (void)http;
  (void)name;
  if (swi(PrintSpool_Control, r)) {
    set_error(IPP_STATUS_ERROR_NOT_POSSIBLE, swi_error);
    return last_status;
  }
  set_error(IPP_STATUS_OK, NULL);
  return IPP_STATUS_OK;
}

E int cupsCancelJob(const char *name, int job_id)
{
  return cupsCancelJob2(NULL, name, job_id, 0) == IPP_STATUS_OK;
}

/* --- IPP messages --------------------------------------------------------------------- */

E ipp_t *ippNew(void)
{
  ipp_t *ipp = calloc(1, sizeof *ipp);

  if (ipp != NULL) {
    ipp->version[0] = 2;
    ipp->version[1] = 0;
    ipp->use = 1;
  }
  return ipp;
}

static ipp_attribute_t *add(ipp_t *ipp, int group, int tag, const char *name, int count)
{
  ipp_attribute_t *a;

  if (ipp == NULL || count < 1)
    return NULL;
  a = calloc(1, sizeof *a + (size_t)(count - 1) * sizeof(ipp_value_t));
  if (a == NULL)
    return NULL;
  a->group_tag = group;
  a->value_tag = tag & IPP_TAG_CUPS_MASK;
  a->name = name != NULL ? strdup(name) : NULL;
  a->num_values = count;
  if (ipp->last != NULL)
    ipp->last->next = a;
  else
    ipp->attrs = a;
  ipp->last = a;
  return a;
}

E ipp_attribute_t *ippAddString(ipp_t *ipp, int group, int tag, const char *name, const char *language,
                                const char *value)
{
  ipp_attribute_t *a = add(ipp, group, tag, name, 1);

  if (a != NULL) {
    a->values[0].string.language = language != NULL ? strdup(language) : NULL;
    a->values[0].string.text = value != NULL ? strdup(value) : NULL;
  }
  return a;
}

E ipp_attribute_t *ippAddStrings(ipp_t *ipp, int group, int tag, const char *name, int num_values,
                                 const char *language, const char *const *values)
{
  ipp_attribute_t *a = add(ipp, group, tag, name, num_values);

  for (int i = 0; a != NULL && i < num_values; i++) {
    a->values[i].string.language = i == 0 && language != NULL ? strdup(language) : NULL;
    a->values[i].string.text = values != NULL && values[i] != NULL ? strdup(values[i]) : NULL;
  }
  return a;
}

E ipp_attribute_t *ippAddInteger(ipp_t *ipp, int group, int tag, const char *name, int value)
{
  ipp_attribute_t *a = add(ipp, group, tag, name, 1);

  if (a != NULL)
    a->values[0].integer = value;
  return a;
}

E ipp_attribute_t *ippAddIntegers(ipp_t *ipp, int group, int tag, const char *name, int num_values,
                                  const int *values)
{
  ipp_attribute_t *a = add(ipp, group, tag, name, num_values);

  for (int i = 0; a != NULL && values != NULL && i < num_values; i++)
    a->values[i].integer = values[i];
  return a;
}

E ipp_attribute_t *ippAddBoolean(ipp_t *ipp, int group, const char *name, char value)
{
  ipp_attribute_t *a = add(ipp, group, IPP_TAG_BOOLEAN, name, 1);

  if (a != NULL)
    a->values[0].boolean = value;
  return a;
}

E ipp_attribute_t *ippAddRange(ipp_t *ipp, int group, const char *name, int lower, int upper)
{
  ipp_attribute_t *a = add(ipp, group, IPP_TAG_RANGE, name, 1);

  if (a != NULL) {
    a->values[0].range.lower = lower;
    a->values[0].range.upper = upper;
  }
  return a;
}

E ipp_attribute_t *ippAddResolution(ipp_t *ipp, int group, const char *name, int units, int xres,
                                    int yres)
{
  ipp_attribute_t *a = add(ipp, group, IPP_TAG_RESOLUTION, name, 1);

  if (a != NULL) {
    a->values[0].resolution.xres = xres;
    a->values[0].resolution.yres = yres;
    a->values[0].resolution.units = units;
  }
  return a;
}

E ipp_attribute_t *ippAddSeparator(ipp_t *ipp)
{
  return add(ipp, IPP_TAG_ZERO, IPP_TAG_ZERO, NULL, 1);
}

E ipp_t *ippNewRequest(int op)
{
  static int id;
  ipp_t     *ipp = ippNew();

  if (ipp == NULL)
    return NULL;
  ipp->op_status = op;
  ipp->request_id = ++id;
  ippAddString(ipp, IPP_TAG_OPERATION, IPP_TAG_CHARSET | IPP_TAG_CUPS_CONST, "attributes-charset", NULL,
               "utf-8");
  ippAddString(ipp, IPP_TAG_OPERATION, IPP_TAG_LANGUAGE | IPP_TAG_CUPS_CONST,
               "attributes-natural-language", NULL, "en-gb");
  return ipp;
}

E ipp_t *ippNewResponse(ipp_t *request)
{
  ipp_t *ipp = ippNew();

  if (ipp != NULL && request != NULL) {
    ipp->request_id = request->request_id;
    ipp->version[0] = request->version[0];
    ipp->version[1] = request->version[1];
  }
  return ipp;
}

static void free_attr(ipp_attribute_t *a)
{
  for (int i = 0; i < a->num_values; i++)
    switch (a->value_tag) {
    case IPP_TAG_TEXT: case IPP_TAG_NAME: case IPP_TAG_KEYWORD: case IPP_TAG_URI:
    case IPP_TAG_URISCHEME: case IPP_TAG_CHARSET: case IPP_TAG_LANGUAGE: case IPP_TAG_MIMETYPE:
    case IPP_TAG_TEXTLANG: case IPP_TAG_NAMELANG:
      free(a->values[i].string.language);
      free(a->values[i].string.text);
      break;
    }
  free(a->name);
  free(a);
}

E void ippDelete(ipp_t *ipp)
{
  ipp_attribute_t *a, *next;

  if (ipp == NULL || --ipp->use > 0)
    return;
  for (a = ipp->attrs; a != NULL; a = next) {
    next = a->next;
    free_attr(a);
  }
  free(ipp);
}

E void ippDeleteAttribute(ipp_t *ipp, ipp_attribute_t *attr)
{
  ipp_attribute_t *prev = NULL;

  if (ipp == NULL || attr == NULL)
    return;
  for (ipp_attribute_t *a = ipp->attrs; a != NULL; prev = a, a = a->next)
    if (a == attr) {
      if (prev != NULL)
        prev->next = a->next;
      else
        ipp->attrs = a->next;
      if (ipp->last == a)
        ipp->last = prev;
      if (ipp->current == a)
        ipp->current = NULL;
      free_attr(a);
      return;
    }
}

E ipp_attribute_t *ippFindNextAttribute(ipp_t *ipp, const char *name, int type)
{
  if (ipp == NULL || name == NULL)
    return NULL;
  for (ipp_attribute_t *a = ipp->current != NULL ? ipp->current->next : NULL; a != NULL; a = a->next)
    if (a->name != NULL && strcasecmp(a->name, name) == 0 &&
        (type == IPP_TAG_ZERO || (type & IPP_TAG_CUPS_MASK) == a->value_tag ||
         ((type & IPP_TAG_CUPS_MASK) == IPP_TAG_TEXT && a->value_tag == IPP_TAG_TEXTLANG) ||
         ((type & IPP_TAG_CUPS_MASK) == IPP_TAG_NAME && a->value_tag == IPP_TAG_NAMELANG))) {
      ipp->current = a;
      return a;
    }
  ipp->current = NULL;
  return NULL;
}

E ipp_attribute_t *ippFindAttribute(ipp_t *ipp, const char *name, int type)
{
  if (ipp == NULL || name == NULL)
    return NULL;
  ipp->current = NULL;
  {
    ipp_attribute_t head;
    memset(&head, 0, sizeof head);
    head.next = ipp->attrs;
    ipp->current = &head;
    ipp_attribute_t *a = ippFindNextAttribute(ipp, name, type);
    if (a == NULL)
      ipp->current = NULL;
    return a;
  }
}

E ipp_attribute_t *ippFirstAttribute(ipp_t *ipp)
{
  if (ipp == NULL)
    return NULL;
  return ipp->current = ipp->attrs;
}

E ipp_attribute_t *ippNextAttribute(ipp_t *ipp)
{
  if (ipp == NULL || ipp->current == NULL)
    return NULL;
  return ipp->current = ipp->current->next;
}

E const char *ippGetName(ipp_attribute_t *a) { return a != NULL ? a->name : NULL; }
E int ippGetValueTag(ipp_attribute_t *a) { return a != NULL ? a->value_tag : IPP_TAG_ZERO; }
E int ippGetGroupTag(ipp_attribute_t *a) { return a != NULL ? a->group_tag : IPP_TAG_ZERO; }
E int ippGetCount(ipp_attribute_t *a) { return a != NULL ? a->num_values : 0; }
E const char *ippGetString(ipp_attribute_t *a, int element, const char **language)
{
  if (a == NULL || element < 0 || element >= a->num_values)
    return NULL;
  if (language != NULL)
    *language = a->values[element].string.language;
  return a->values[element].string.text;
}
E int ippGetInteger(ipp_attribute_t *a, int element)
{
  return a != NULL && element >= 0 && element < a->num_values ? a->values[element].integer : 0;
}
E int ippGetBoolean(ipp_attribute_t *a, int element)
{
  return a != NULL && element >= 0 && element < a->num_values ? a->values[element].boolean : 0;
}
E int ippGetRange(ipp_attribute_t *a, int element, int *upper)
{
  if (a == NULL || element < 0 || element >= a->num_values)
    return 0;
  if (upper != NULL)
    *upper = a->values[element].range.upper;
  return a->values[element].range.lower;
}
E int ippGetResolution(ipp_attribute_t *a, int element, int *yres, int *units)
{
  if (a == NULL || element < 0 || element >= a->num_values)
    return 0;
  if (yres != NULL)
    *yres = a->values[element].resolution.yres;
  if (units != NULL)
    *units = a->values[element].resolution.units;
  return a->values[element].resolution.xres;
}
E ipp_t *ippGetCollection(ipp_attribute_t *a, int element)
{
  return a != NULL && element >= 0 && element < a->num_values && a->value_tag == IPP_TAG_BEGIN_COLLECTION
           ? a->values[element].collection : NULL;
}
E int ippGetStatusCode(ipp_t *ipp) { return ipp != NULL ? ipp->op_status : IPP_STATUS_ERROR_INTERNAL; }
E int ippGetOperation(ipp_t *ipp) { return ipp != NULL ? ipp->op_status : 0; }
E int ippGetRequestId(ipp_t *ipp) { return ipp != NULL ? ipp->request_id : 0; }
E int ippGetVersion(ipp_t *ipp, int *minor)
{
  if (minor != NULL)
    *minor = ipp != NULL ? ipp->version[1] : 0;
  return ipp != NULL ? ipp->version[0] : 0;
}
E int ippSetVersion(ipp_t *ipp, int major, int minor)
{
  if (ipp == NULL)
    return 0;
  ipp->version[0] = major;
  ipp->version[1] = minor;
  return 1;
}
E int ippSetStatusCode(ipp_t *ipp, int status) { if (ipp) ipp->op_status = status; return ipp != NULL; }
E int ippSetOperation(ipp_t *ipp, int op) { if (ipp) ipp->op_status = op; return ipp != NULL; }
E int ippSetRequestId(ipp_t *ipp, int id) { if (ipp) ipp->request_id = id; return ipp != NULL; }

E const char *ippTagString(int tag)
{
  switch (tag & IPP_TAG_CUPS_MASK) {
  case IPP_TAG_OPERATION: return "operation-attributes-tag";
  case IPP_TAG_JOB: return "job-attributes-tag";
  case IPP_TAG_PRINTER: return "printer-attributes-tag";
  case IPP_TAG_INTEGER: return "integer";
  case IPP_TAG_BOOLEAN: return "boolean";
  case IPP_TAG_ENUM: return "enum";
  case IPP_TAG_TEXT: return "textWithoutLanguage";
  case IPP_TAG_NAME: return "nameWithoutLanguage";
  case IPP_TAG_KEYWORD: return "keyword";
  case IPP_TAG_URI: return "uri";
  case IPP_TAG_MIMETYPE: return "mimeMediaType";
  }
  return "unknown";
}

E const char *ippOpString(int op)
{
  switch (op) {
  case IPP_OP_PRINT_JOB: return "Print-Job";
  case IPP_OP_VALIDATE_JOB: return "Validate-Job";
  case IPP_OP_CREATE_JOB: return "Create-Job";
  case IPP_OP_SEND_DOCUMENT: return "Send-Document";
  case IPP_OP_CANCEL_JOB: return "Cancel-Job";
  case IPP_OP_GET_JOB_ATTRIBUTES: return "Get-Job-Attributes";
  case IPP_OP_GET_JOBS: return "Get-Jobs";
  case IPP_OP_GET_PRINTER_ATTRIBUTES: return "Get-Printer-Attributes";
  case IPP_OP_CUPS_GET_DEFAULT: return "CUPS-Get-Default";
  case IPP_OP_CUPS_GET_PRINTERS: return "CUPS-Get-Printers";
  }
  return "unknown";
}

E const char *ippErrorString(int status)
{
  switch (status) {
  case IPP_STATUS_OK: return "successful-ok";
  case IPP_STATUS_ERROR_BAD_REQUEST: return "client-error-bad-request";
  case IPP_STATUS_ERROR_NOT_POSSIBLE: return "client-error-not-possible";
  case IPP_STATUS_ERROR_NOT_FOUND: return "client-error-not-found";
  case IPP_STATUS_ERROR_INTERNAL: return "server-error-internal-error";
  case IPP_STATUS_ERROR_OPERATION_NOT_SUPPORTED: return "server-error-operation-not-supported";
  case 0x0502: return "server-error-service-unavailable";
  }
  return "unknown";
}

E const char *ippStateString(int state)
{
  static const char *const s[] = { "pending", "held", "processing", "stopped", "canceled", "aborted",
                                   "completed" };
  return state >= 3 && state <= 9 ? s[state - 3] : "unknown";
}

/* --- requests answered here -------------------------------------------------------------- */

static const char *op_string(ipp_t *req, const char *name)
{
  ipp_attribute_t *a = ippFindAttribute(req, name, IPP_TAG_ZERO);

  return a != NULL && a->num_values > 0 ? a->values[0].string.text : NULL;
}

static void printer_group(ipp_t *r, const ps_printer_t *p)
{
  char  uri[160], v[512], *text = attributes_of(p->name);

  ippAddSeparator(r);
  snprintf(uri, sizeof uri, "ipp://localhost/printers/%s", p->name);
  ippAddString(r, IPP_TAG_PRINTER, IPP_TAG_NAME, "printer-name", NULL, p->name);
  ippAddString(r, IPP_TAG_PRINTER, IPP_TAG_URI, "printer-uri-supported", NULL, uri);
  ippAddString(r, IPP_TAG_PRINTER, IPP_TAG_URI, "device-uri", NULL, p->uri);
  ippAddString(r, IPP_TAG_PRINTER, IPP_TAG_TEXT, "printer-info", NULL, p->name);
  ippAddString(r, IPP_TAG_PRINTER, IPP_TAG_TEXT, "printer-make-and-model", NULL,
               p->model[0] != '\0' ? p->model : "Printer");
  ippAddInteger(r, IPP_TAG_PRINTER, IPP_TAG_ENUM, "printer-state", p->state != 0 ? (int)p->state : 3);
  ippAddString(r, IPP_TAG_PRINTER, IPP_TAG_KEYWORD, "printer-state-reasons", NULL,
               p->reason[0] != '\0' ? p->reason : "none");
  ippAddInteger(r, IPP_TAG_PRINTER, IPP_TAG_ENUM, "printer-type", printer_type(p));
  ippAddBoolean(r, IPP_TAG_PRINTER, "printer-is-accepting-jobs", (p->flags & 4u) != 0);
  ippAddBoolean(r, IPP_TAG_PRINTER, "printer-is-shared", 0);
  ippAddInteger(r, IPP_TAG_PRINTER, IPP_TAG_INTEGER, "queued-job-count", (int)p->queued);
  ippAddString(r, IPP_TAG_PRINTER, IPP_TAG_MIMETYPE, "document-format-supported", NULL, "application/pdf");
  if (text != NULL) {
    static const char *const lists[] = { "media-supported", "sides-supported", "print-color-mode-supported" };
    if (attr_value(text, "printer-location", v, sizeof v) != NULL)
      ippAddString(r, IPP_TAG_PRINTER, IPP_TAG_TEXT, "printer-location", NULL, v);
    if (attr_value(text, "media-default", v, sizeof v) != NULL)
      ippAddString(r, IPP_TAG_PRINTER, IPP_TAG_KEYWORD, "media-default", NULL, v);
    for (size_t k = 0; k < sizeof lists / sizeof lists[0]; k++)
      if (attr_value(text, lists[k], v, sizeof v) != NULL) {
        const char *parts[32];
        int         n = 0;
        for (char *s = strtok(v, ","); s != NULL && n < 32; s = strtok(NULL, ","))
          parts[n++] = s;
        if (n > 0)
          ippAddStrings(r, IPP_TAG_PRINTER, IPP_TAG_KEYWORD, lists[k], n, NULL, parts);
      }
    free(text);
  }
}

static ipp_t *answer(ipp_t *req, const char *filename)
{
  ipp_t           *r = ippNewResponse(req);
  int              op = req->op_status, n = 0;
  ps_printer_t    *p;
  const char      *uri = op_string(req, "printer-uri"), *name = NULL;

  if (r == NULL)
    return NULL;
  ippAddString(r, IPP_TAG_OPERATION, IPP_TAG_CHARSET, "attributes-charset", NULL, "utf-8");
  ippAddString(r, IPP_TAG_OPERATION, IPP_TAG_LANGUAGE, "attributes-natural-language", NULL, "en-gb");
  if (uri != NULL && (name = strstr(uri, "/printers/")) != NULL)
    name += 10;
  r->op_status = IPP_STATUS_OK;
  switch (op) {
  case IPP_OP_CUPS_GET_PRINTERS:
  case IPP_OP_CUPS_GET_DEFAULT:
  case IPP_OP_GET_PRINTER_ATTRIBUTES: {
    bool any = false;
    p = printers(&n);
    for (int i = 0; i < n; i++) {
      if (op == IPP_OP_CUPS_GET_DEFAULT && (p[i].flags & 1u) == 0)
        continue;
      if (op == IPP_OP_GET_PRINTER_ATTRIBUTES && (name == NULL || strcasecmp(name, p[i].name) != 0))
        continue;
      printer_group(r, &p[i]);
      any = true;
    }
    free(p);
    if (!any && op != IPP_OP_CUPS_GET_PRINTERS)
      r->op_status = IPP_STATUS_ERROR_NOT_FOUND;
    break;
  }
  case IPP_OP_PRINT_JOB: {
    const char      *title = op_string(req, "job-name");
    cups_option_t   *o = NULL;
    int              no = 0, id;
    ipp_attribute_t *a;
    if (filename == NULL || name == NULL) {
      r->op_status = IPP_STATUS_ERROR_BAD_REQUEST;
      break;
    }
    for (a = req->attrs; a != NULL; a = a->next)
      if (a->group_tag == IPP_TAG_JOB && a->name != NULL && a->num_values > 0) {
        char v[32];
        if (a->value_tag == IPP_TAG_INTEGER || a->value_tag == IPP_TAG_ENUM) {
          snprintf(v, sizeof v, "%d", a->values[0].integer);
          no = cupsAddOption(a->name, v, no, &o);
        } else if (a->values[0].string.text != NULL)
          no = cupsAddOption(a->name, a->values[0].string.text, no, &o);
      }
    id = submit(name, filename, title != NULL ? title : filename, no, o, false);
    cupsFreeOptions(no, o);
    if (id == 0)
      r->op_status = last_status;
    else {
      char juri[160];
      snprintf(juri, sizeof juri, "ipp://localhost/jobs/%d", id);
      ippAddSeparator(r);
      ippAddInteger(r, IPP_TAG_JOB, IPP_TAG_INTEGER, "job-id", id);
      ippAddString(r, IPP_TAG_JOB, IPP_TAG_URI, "job-uri", NULL, juri);
      ippAddInteger(r, IPP_TAG_JOB, IPP_TAG_ENUM, "job-state", 3);
    }
    break;
  }
  case IPP_OP_GET_JOBS: {
    cups_job_t *jobs = NULL;
    const char *which = op_string(req, "which-jobs");
    int         nj = cupsGetJobs2(NULL, &jobs, name, 0, which != NULL && strcmp(which, "completed") == 0);
    for (int i = 0; i < nj; i++) {
      ippAddSeparator(r);
      ippAddInteger(r, IPP_TAG_JOB, IPP_TAG_INTEGER, "job-id", jobs[i].id);
      ippAddInteger(r, IPP_TAG_JOB, IPP_TAG_ENUM, "job-state", jobs[i].state);
      ippAddString(r, IPP_TAG_JOB, IPP_TAG_NAME, "job-name", NULL, jobs[i].title);
      ippAddString(r, IPP_TAG_JOB, IPP_TAG_NAME, "job-printer-name", NULL, jobs[i].dest);
    }
    cupsFreeJobs(nj, jobs);
    break;
  }
  case IPP_OP_CANCEL_JOB: {
    ipp_attribute_t *a = ippFindAttribute(req, "job-id", IPP_TAG_INTEGER);
    r->op_status = a != NULL ? cupsCancelJob2(NULL, name, a->values[0].integer, 0)
                             : IPP_STATUS_ERROR_BAD_REQUEST;
    break;
  }
  default:
    r->op_status = IPP_STATUS_ERROR_OPERATION_NOT_SUPPORTED;
    break;
  }
  set_error(r->op_status, r->op_status == IPP_STATUS_OK ? NULL : ippErrorString(r->op_status));
  return r;
}

E ipp_t *cupsDoFileRequest(http_t *http, ipp_t *request, const char *resource, const char *filename)
{
  ipp_t *r;

  (void)http;
  (void)resource;
  if (request == NULL) {
    set_error(IPP_STATUS_ERROR_BAD_REQUEST, "No request");
    return NULL;
  }
  r = answer(request, filename);
  ippDelete(request);
  return r;
}

E ipp_t *cupsDoRequest(http_t *http, ipp_t *request, const char *resource)
{
  return cupsDoFileRequest(http, request, resource, NULL);
}

E ipp_t *cupsDoIORequest(http_t *http, ipp_t *request, const char *resource, int infile, int outfile)
{
  (void)infile;
  (void)outfile;
  return cupsDoFileRequest(http, request, resource, NULL);
}

/* --- the connection, the server, the user ------------------------------------------------ */

static http_t the_connection;

E http_t *httpConnect2(const char *host, int port, void *addrlist, int family, int encryption,
                       int blocking, int msec, int *cancel)
{
  (void)host; (void)port; (void)addrlist; (void)family; (void)encryption; (void)blocking;
  (void)msec; (void)cancel;
  return &the_connection;
}
E http_t *httpConnectEncrypt(const char *host, int port, int encryption)
{
  return httpConnect2(host, port, NULL, 0, encryption, 1, 30000, NULL);
}
E http_t *httpConnect(const char *host, int port) { return httpConnect2(host, port, NULL, 0, 0, 1, 30000, NULL); }
E void httpClose(http_t *http) { (void)http; }
E int httpReconnect2(http_t *http, int msec, int *cancel) { (void)http; (void)msec; (void)cancel; return 0; }
E int httpReconnect(http_t *http) { (void)http; return 0; }
E void httpSetTimeout(http_t *http, double timeout, void *cb, void *data) { (void)http; (void)timeout; (void)cb; (void)data; }
E int httpError(http_t *http) { (void)http; return 0; }
E void httpBlocking(http_t *http, int b) { (void)http; (void)b; }
E int httpGetFd(http_t *http) { (void)http; return -1; }
E int httpFlush(http_t *http) { (void)http; return 0; }
E const char *cupsServer(void) { return "localhost"; }
E void cupsSetServer(const char *server) { (void)server; }
E int ippPort(void) { return 631; }
E void ippSetPort(int port) { (void)port; }
E int cupsEncryption(void) { return 0; }
E void cupsSetEncryption(int e) { (void)e; }
E const char *cupsUser(void)
{
  if (user_name[0] == '\0') {
    const char *u = getenv("USER");
    snprintf(user_name, sizeof user_name, "%s", u != NULL ? u : "user");
  }
  return user_name;
}
E void cupsSetUser(const char *user) { snprintf(user_name, sizeof user_name, "%s", user != NULL ? user : ""); }
E const char *cupsUserAgent(void) { return "CUPS/2.4 (RiscOS-64 PrintSpool)"; }
E void cupsSetUserAgent(const char *ua) { (void)ua; }
E void cupsSetPasswordCB(void *cb) { (void)cb; }
E void cupsSetPasswordCB2(void *cb, void *data) { (void)cb; (void)data; }
E const char *cupsGetPassword(const char *prompt) { (void)prompt; return NULL; }
E int cupsLastError(void) { return last_status; }
E const char *cupsLastErrorString(void) { return last_message[0] != '\0' ? last_message : ippErrorString(last_status); }
E int cupsTempFd(char *filename, int len)
{
  const char *tmp = getenv("TMPDIR");
  snprintf(filename, (size_t)len, "%s/cupsXXXXXX", tmp != NULL ? tmp : "/tmp");
  return mkstemp(filename);
}

/* PPDs: none (driverless printers, as on a CUPS 3 system). */
E const char *cupsGetPPD(const char *name) { (void)name; return NULL; }
E const char *cupsGetPPD2(http_t *http, const char *name) { (void)http; (void)name; return NULL; }
E int cupsGetPPD3(http_t *http, const char *name, time_t *modtime, char *buffer, size_t bufsize)
{
  (void)http; (void)name; (void)modtime;
  if (buffer != NULL && bufsize > 0)
    buffer[0] = '\0';
  return 404;                                 /* HTTP_STATUS_NOT_FOUND */
}
E void *ppdOpenFile(const char *f) { (void)f; return NULL; }
E void *ppdOpenFd(int fd) { (void)fd; return NULL; }
E void ppdClose(void *ppd) { (void)ppd; }
E int ppdLastError(int *line) { if (line) *line = 0; return 1; }
E const char *ppdErrorString(int status) { (void)status; return "No PPD: the printer is driverless"; }
E void ppdMarkDefaults(void *ppd) { (void)ppd; }
E int cupsMarkOptions(void *ppd, int n, cups_option_t *o) { (void)ppd; (void)n; (void)o; return 0; }
E void *ppdFindOption(void *ppd, const char *k) { (void)ppd; (void)k; return NULL; }
E void *ppdFindChoice(void *o, const char *c) { (void)o; (void)c; return NULL; }
E void *ppdFindMarkedChoice(void *ppd, const char *k) { (void)ppd; (void)k; return NULL; }
E void *ppdFindAttr(void *ppd, const char *n, const char *s) { (void)ppd; (void)n; (void)s; return NULL; }
E void *pwgMediaForPWG(const char *n) { (void)n; return NULL; }
E void *pwgMediaForPPD(const char *n) { (void)n; return NULL; }
E void *pwgMediaForSize(int w, int l) { (void)w; (void)l; return NULL; }

/* --- the rest of CUPS's HTTP and IPP connection calls (abicheck, 14/12/2026) --
 * There is no CUPS server and the connection above is PrintSpool's, so a
 * program that drives HTTP itself (htmldoc fetching a URL) is told the
 * request failed, as CUPS tells it when the server cannot be reached:
 * HTTP_STATUS_ERROR, HTTP_STATE_ERROR, IPP_STATE_ERROR (all -1), -1 from
 * the reads and writes.  What needs no server is done: Base64, URI
 * assembly, the host name, the language. */

typedef struct cups_lang_s {
  struct cups_lang_s *next;
  int                 used;
  int                 encoding;         /* cups_encoding_t: CUPS_UTF8 is 11 */
  char                language[16];
  void               *strings;
} cups_lang_t;
static cups_lang_t the_lang = { NULL, 1, 11, "en", NULL };

E void *cupsArrayFirst(void *a) { (void)a; return NULL; }
E cups_lang_t *cupsLangDefault(void) { return &the_lang; }
E void cupsLangFree(cups_lang_t *l) { (void)l; }

E void httpAddrFreeList(void *list) { (void)list; }
E void *httpAddrGetList(const char *host, int family, const char *service)
{
  (void)host; (void)family; (void)service;
  return NULL;
}
E int httpAddrLength(const void *addr) { (void)addr; return 0; }
E int httpAddrPort(void *addr) { (void)addr; return -1; }
E void *httpGetAddress(http_t *http) { (void)http; return NULL; }

/* http_uri_status_t: OK 0, BAD_ARGUMENTS -7, OVERFLOW -8. */
E int httpAssembleURIf(int encoding, char *uri, int urilen, const char *scheme, const char *username,
                       const char *host, int port, const char *resourcef, ...)
{
  char res[1024];
  va_list ap;
  int n;
  (void)encoding;
  if (!uri || urilen < 1 || !scheme || !resourcef) {
    if (uri && urilen > 0) *uri = 0;
    return -7;
  }
  va_start(ap, resourcef);
  n = vsnprintf(res, sizeof res, resourcef, ap);
  va_end(ap);
  if (n < 0 || n >= (int)sizeof res) { *uri = 0; return -8; }
  if (host && port > 0)
    n = snprintf(uri, urilen, "%s://%s%s%s:%d%s", scheme, username && *username ? username : "",
                 username && *username ? "@" : "", host, port, res);
  else if (host)
    n = snprintf(uri, urilen, "%s://%s%s%s%s", scheme, username && *username ? username : "",
                 username && *username ? "@" : "", host, res);
  else
    n = snprintf(uri, urilen, "%s:%s", scheme, res);
  if (n < 0 || n >= urilen) { *uri = 0; return -8; }
  return 0;
}

static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

E char *httpEncode64_2(char *out, int outlen, const char *in, int inlen)
{
  const unsigned char *s = (const unsigned char *)in;
  int o = 0, i;
  if (!out || outlen < 1) return NULL;
  for (i = 0; s && i < inlen; i += 3) {
    unsigned v = s[i] << 16 | (i + 1 < inlen ? s[i + 1] << 8 : 0) | (i + 2 < inlen ? s[i + 2] : 0);
    char q[4] = { b64[v >> 18 & 63], b64[v >> 12 & 63],
                  i + 1 < inlen ? b64[v >> 6 & 63] : '=', i + 2 < inlen ? b64[v & 63] : '=' };
    if (o + 4 >= outlen) break;
    memcpy(out + o, q, 4);
    o += 4;
  }
  out[o] = 0;
  return out;
}

E char *httpDecode64_2(char *out, int *outlen, const char *in)
{
  unsigned v = 0;
  int bits = 0, o = 0;
  if (!out || !outlen || *outlen < 1) return NULL;
  for (; in && *in && *in != '='; in++) {
    const char *p = strchr(b64, *in);
    if (!p) continue;
    v = v << 6 | (unsigned)(p - b64);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (o >= *outlen - 1) break;
      out[o++] = (char)(v >> bits & 255);
    }
  }
  out[o] = 0;
  *outlen = o;
  return out;
}

E char *httpGetHostname(http_t *http, char *s, int slen)
{
  (void)http;
  if (!s || slen < 1) return NULL;
  if (gethostname(s, slen) != 0) snprintf(s, slen, "localhost");
  s[slen - 1] = 0;
  return s;
}

E int httpCheck(http_t *http) { (void)http; return 0; }
E void httpClearFields(http_t *http) { (void)http; }
E int httpEncryption(http_t *http, int e) { (void)http; (void)e; return 0; }
E char *httpGetAuthString(http_t *http) { (void)http; return NULL; }
E const char *httpGetField(http_t *http, int field) { (void)http; (void)field; return ""; }
E long long httpGetLength2(http_t *http) { (void)http; return 0; }
E int httpGet(http_t *http, const char *uri) { (void)http; (void)uri; return -1; }
E int httpPost(http_t *http, const char *uri) { (void)http; (void)uri; return -1; }
E long httpRead2(http_t *http, char *buf, size_t len) { (void)http; (void)buf; (void)len; errno = EIO; return -1; }
E long httpWrite2(http_t *http, const char *buf, size_t len) { (void)http; (void)buf; (void)len; errno = EIO; return -1; }
E void httpSetCookie(http_t *http, const char *cookie) { (void)http; (void)cookie; }
E void httpSetField(http_t *http, int field, const char *value) { (void)http; (void)field; (void)value; }
E int httpUpdate(http_t *http) { (void)http; return -1; }

E size_t ippLength(ipp_t *ipp) { (void)ipp; return 0; }
E int ippRead(http_t *http, ipp_t *ipp) { (void)http; (void)ipp; return -1; }
E int ippWrite(http_t *http, ipp_t *ipp) { (void)http; (void)ipp; return -1; }
E int ippSetState(ipp_t *ipp, int state)
{
  if (!ipp) return 0;
  ipp->state = state;
  return 1;
}
