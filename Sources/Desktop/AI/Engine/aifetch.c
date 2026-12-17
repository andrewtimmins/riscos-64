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
/* AIFetch: fetches a model for Configure's AI page (Doc.Plans.AI 6).
 *
 *   AIFetch <url> <file> <sha256> <size> <status>
 *
 * Over HTTPS (libcurl and OpenSSL, static; the certificates are
 * Certs:CABundle, !Certs's), into <file>-part, checking the SHA-256 as it
 * comes; only a whole, matching file is renamed to <file>, so a model is
 * never under its real name half-written or wrong.  A part already there
 * is carried on from (an HTTP range), its bytes hashed first.  Every
 * second it writes <status>: "<bytes> <total> <state> <words>", state
 * fetching, checking, done or failed; the page reads it.  Also
 *
 *   AIFetch -copy <from> <file> <status>
 *
 * copies a model file given (dragged onto the page) the same way, so a
 * machine without the internet can have one. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <curl/curl.h>
#include <openssl/evp.h>

extern int filename_to_posix(const char *, char *, size_t);

static char      status_name[600];
static long long got, total;
static time_t    last;
static EVP_MD_CTX *md;
static FILE     *out;

static void posix(const char *ro, char *buf, size_t size)
{
  if (filename_to_posix(ro, buf, size) < 0) snprintf(buf, size, "%s", ro);
}

static void status(const char *state, const char *words, bool now)
{
  FILE *f;
  time_t t = time(NULL);
  if (!now && t == last) return;
  last = t;
  if ((f = fopen(status_name, "w")) != NULL) {
    fprintf(f, "%lld %lld %s %s\n", got, total, state, words);
    fclose(f);
  }
}

static size_t write_cb(char *p, size_t size, size_t n, void *ctx)
{
  (void)ctx;
  size_t k = size * n;
  if (fwrite(p, 1, k, out) != k) return 0;
  EVP_DigestUpdate(md, p, k);
  got += (long long)k;
  status("fetching", "", false);
  return k;
}

static bool hash_existing(const char *part)
{
  static char b[1 << 16];
  FILE *f = fopen(part, "rb");
  size_t n;
  if (f == NULL) return false;
  while ((n = fread(b, 1, sizeof b, f)) > 0) {
    EVP_DigestUpdate(md, b, n);
    got += (long long)n;
  }
  fclose(f);
  return true;
}

static bool finish(const char *part, const char *file, const char *want)
{
  unsigned char h[32];
  unsigned int hl = 0;
  char hex[65];
  status("checking", "", true);
  EVP_DigestFinal_ex(md, h, &hl);
  for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", h[i]);
  if (strcasecmp(hex, want) != 0) {
    remove(part);
    status("failed", "the file's SHA-256 does not match the catalogue's: it was not kept", true);
    return false;
  }
  remove(file);
  if (rename(part, file) != 0) {
    status("failed", "it could not be renamed into place", true);
    return false;
  }
  status("done", "", true);
  return true;
}

int main(int argc, char **argv)
{
  char file[600], part[620], ca[600];
  if (argc == 5 && !strcmp(argv[1], "-copy")) {
    static char b[1 << 16];
    char from[600];
    FILE *in;
    size_t n;
    posix(argv[2], from, sizeof from);
    posix(argv[3], file, sizeof file);
    posix(argv[4], status_name, sizeof status_name);
    snprintf(part, sizeof part, "%s-part", file);
    if ((in = fopen(from, "rb")) == NULL || (out = fopen(part, "wb")) == NULL) {
      status("failed", "the file could not be read or the copy made", true);
      return 1;
    }
    fseek(in, 0, SEEK_END);
    total = ftell(in);
    fseek(in, 0, SEEK_SET);
    while ((n = fread(b, 1, sizeof b, in)) > 0) {
      if (fwrite(b, 1, n, out) != n) { fclose(in); fclose(out); remove(part); status("failed", "the disc is full", true); return 1; }
      got += (long long)n;
      status("fetching", "", false);
    }
    fclose(in);
    fclose(out);
    /* a model of one's own: no checksum to hold it to, but it must be GGUF */
    {
      char magic[4] = { 0 };
      FILE *f = fopen(part, "rb");
      if (f) { fread(magic, 1, 4, f); fclose(f); }
      if (memcmp(magic, "GGUF", 4) != 0) { remove(part); status("failed", "that is not a GGUF model file", true); return 1; }
    }
    remove(file);
    if (rename(part, file) != 0) { status("failed", "it could not be renamed into place", true); return 1; }
    status("done", "", true);
    return 0;
  }
  if (argc != 6) {
    fprintf(stderr, "Syntax: AIFetch <url> <file> <sha256> <size> <status>\n");
    return 1;
  }
  posix(argv[2], file, sizeof file);
  posix(argv[5], status_name, sizeof status_name);
  snprintf(part, sizeof part, "%s-part", file);
  total = atoll(argv[4]);
  md = EVP_MD_CTX_new();
  EVP_DigestInit_ex(md, EVP_sha256(), NULL);
  hash_existing(part);
  if (got > total) { remove(part); got = 0; EVP_DigestInit_ex(md, EVP_sha256(), NULL); }
  if (got == total && total > 0) return finish(part, file, argv[3]) ? 0 : 1;
  if ((out = fopen(part, got ? "ab" : "wb")) == NULL) {
    status("failed", "the model's file could not be made (is the disc full?)", true);
    return 1;
  }
  status("fetching", "", true);
  curl_global_init(CURL_GLOBAL_DEFAULT);
  CURL *c = curl_easy_init();
  curl_easy_setopt(c, CURLOPT_URL, argv[1]);
  curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(c, CURLOPT_USERAGENT, "RISC OS 8 AI");
  curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
  curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L);
  curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 60L);
  posix("Certs:CABundle", ca, sizeof ca);
  if (access(ca, R_OK) == 0) curl_easy_setopt(c, CURLOPT_CAINFO, ca);
  if (got > 0) curl_easy_setopt(c, CURLOPT_RESUME_FROM_LARGE, (curl_off_t)got);
  CURLcode rc = curl_easy_perform(c);
  fclose(out);
  curl_easy_cleanup(c);
  if (rc != CURLE_OK) {
    char w[300];
    snprintf(w, sizeof w, "the download stopped: %s (it carries on from here next time)", curl_easy_strerror(rc));
    status("failed", w, true);
    return 1;
  }
  return finish(part, file, argv[3]) ? 0 : 1;
}
