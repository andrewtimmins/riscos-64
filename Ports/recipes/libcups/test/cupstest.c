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

/* cupstest: libcups.so.2 on the board, as the programs use it.
 *
 *   cupstest dests                      cupsGetDests: the printers
 *   cupstest print <printer> <file> [k=v ...]   cupsPrintFile
 *   cupstest stream <printer> <file>    cupsCreateDestJob, cupsStartDestDocument,
 *                                       cupsWriteRequestData, cupsFinishDestDocument
 *   cupstest jobs [<printer>]           cupsGetJobs, everyone's not finished
 *   cupstest ipp                        cupsDoRequest(CUPS-Get-Printers)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *name, *value; } cups_option_t;
typedef struct { char *name, *instance; int is_default, num_options; cups_option_t *options; } cups_dest_t;
typedef struct { int id; char *dest, *title, *user, *format; int state, size, priority; long c, cr, p; } cups_job_t;
typedef struct ipp_s ipp_t;
typedef struct ipp_attribute_s ipp_attribute_t;

int cupsGetDests(cups_dest_t **);
void cupsFreeDests(int, cups_dest_t *);
cups_dest_t *cupsGetNamedDest(void *, const char *, const char *);
int cupsAddOption(const char *, const char *, int, cups_option_t **);
int cupsPrintFile(const char *, const char *, const char *, int, cups_option_t *);
int cupsCreateDestJob(void *, cups_dest_t *, void *, int *, const char *, int, cups_option_t *);
int cupsStartDestDocument(void *, cups_dest_t *, void *, int, const char *, const char *, int,
                          cups_option_t *, int);
int cupsWriteRequestData(void *, const char *, size_t);
int cupsFinishDestDocument(void *, cups_dest_t *, void *);
int cupsGetJobs(cups_job_t **, const char *, int, int);
void cupsFreeJobs(int, cups_job_t *);
const char *cupsLastErrorString(void);
ipp_t *ippNewRequest(int);
ipp_t *cupsDoRequest(void *, ipp_t *, const char *);
ipp_attribute_t *ippFirstAttribute(ipp_t *);
ipp_attribute_t *ippNextAttribute(ipp_t *);
const char *ippGetName(ipp_attribute_t *);
const char *ippGetString(ipp_attribute_t *, int, const char **);
int ippGetValueTag(ipp_attribute_t *);
int ippGetInteger(ipp_attribute_t *, int);
int ippGetStatusCode(ipp_t *);
void ippDelete(ipp_t *);

int main(int argc, char **argv)
{
  if (argc >= 2 && strcmp(argv[1], "dests") == 0) {
    cups_dest_t *d = NULL;
    int          n = cupsGetDests(&d);
    printf("%d printer(s)\n", n);
    for (int i = 0; i < n; i++) {
      printf("%s%s\n", d[i].name, d[i].is_default ? " (default)" : "");
      for (int k = 0; k < d[i].num_options; k++)
        printf("  %s=%s\n", d[i].options[k].name, d[i].options[k].value);
    }
    cupsFreeDests(n, d);
    return 0;
  }
  if (argc >= 4 && strcmp(argv[1], "print") == 0) {
    cups_option_t *o = NULL;
    int            no = 0, id;
    for (int i = 4; i < argc; i++) {
      char *eq = strchr(argv[i], '=');
      if (eq != NULL) {
        *eq = '\0';
        no = cupsAddOption(argv[i], eq + 1, no, &o);
      }
    }
    id = cupsPrintFile(argv[2], argv[3], "cupstest", no, o);
    printf(id > 0 ? "job %d\n" : "failed: %d %s\n", id, cupsLastErrorString());
    return id > 0 ? 0 : 1;
  }
  if (argc >= 4 && strcmp(argv[1], "stream") == 0) {
    cups_dest_t *d = cupsGetNamedDest(NULL, argv[2], NULL);
    FILE        *f = fopen(argv[3], "rb");
    char         buf[8192];
    size_t       n;
    int          id = 0;
    if (d == NULL || f == NULL) {
      printf("failed: %s\n", d == NULL ? cupsLastErrorString() : "no file");
      return 1;
    }
    if (cupsCreateDestJob(NULL, d, NULL, &id, "cupstest stream", 0, NULL) != 0 ||
        cupsStartDestDocument(NULL, d, NULL, id, "doc", "application/pdf", 0, NULL, 1) != 100) {
      printf("failed: %s\n", cupsLastErrorString());
      return 1;
    }
    while ((n = fread(buf, 1, sizeof buf, f)) > 0)
      cupsWriteRequestData(NULL, buf, n);
    fclose(f);
    if (cupsFinishDestDocument(NULL, d, NULL) != 0) {
      printf("failed: %s\n", cupsLastErrorString());
      return 1;
    }
    printf("submitted\n");
    return 0;
  }
  if (argc >= 2 && strcmp(argv[1], "jobs") == 0) {
    cups_job_t *j = NULL;
    int         n = cupsGetJobs(&j, argc > 2 ? argv[2] : NULL, 0, -1);
    for (int i = 0; i < n; i++)
      printf("%d %s \"%s\" state %d %d KB\n", j[i].id, j[i].dest, j[i].title, j[i].state, j[i].size);
    cupsFreeJobs(n, j);
    return 0;
  }
  if (argc >= 2 && strcmp(argv[1], "ipp") == 0) {
    ipp_t *r = cupsDoRequest(NULL, ippNewRequest(0x4002), "/");
    printf("status %#x\n", r != NULL ? ippGetStatusCode(r) : -1);
    for (ipp_attribute_t *a = r != NULL ? ippFirstAttribute(r) : NULL; a != NULL; a = ippNextAttribute(r))
      if (ippGetName(a) != NULL)
        printf("  %s = %s\n", ippGetName(a),
               ippGetValueTag(a) >= 0x40 ? ippGetString(a, 0, NULL) : "(number)");
    ippDelete(r);
    return 0;
  }
  fprintf(stderr, "cupstest dests | print <printer> <file> [k=v...] | stream <printer> <file> | jobs | ipp\n");
  return 2;
}
