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
/* updtest.c: the System page's online check (c.sysinstall si_check's
 * steps) run on this computer against test.updserver as a private
 * repository: kb_get's GET (c.kbhttp) over the host's sockets in place
 * of AcornSSL's, the release list read by c.sysupdate.  It holds what
 * the page must do with andrewtimmins/riscos-64 (private, pre-releases):
 * the list asked for, not releases/latest; a release without an index
 * (the card image's) passed over; the token sent to the API alone, never
 * after a redirect to another host nor to an address a reply names; a
 * 404 without a token said to be a private repository.  Run after
 * systest, whose work/upd/rel (a signed release, Tools.card.publish-
 * update) it serves. */

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "kbhttp.h"
#include "sysupdate.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

#define TOKEN "ghp_TestToken_0123456789"
#define REL   "work/upd/rel"

/* --- the host's sockets as kb_http_get's connection ----------------------------- */

static bool h_open(void *ctx, bool tls, const char *host, unsigned port, char *why, size_t why_size)
{
  int            *fd = ctx;
  struct addrinfo hints, *ai = NULL;
  char            service[8];
  struct timeval  tv = { 10, 0 };

  *fd = -1;
  if (tls) {
    snprintf(why, why_size, "no TLS here");
    return false;
  }
  memset(&hints, 0, sizeof hints);
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  snprintf(service, sizeof service, "%u", port);
  if (getaddrinfo(host, service, &hints, &ai) != 0 || ai == NULL) {
    snprintf(why, why_size, "the server could not be found");
    return false;
  }
  if ((*fd = socket(ai->ai_family, ai->ai_socktype, 0)) < 0 ||
      setsockopt(*fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv) != 0 ||
      connect(*fd, ai->ai_addr, ai->ai_addrlen) != 0) {
    snprintf(why, why_size, "the server could not be reached");
    if (*fd >= 0)
      close(*fd);
    *fd = -1;
    freeaddrinfo(ai);
    return false;
  }
  freeaddrinfo(ai);
  return true;
}

static const char *h_send(void *ctx, const void *p, long n, long *done)
{
  *done = (long)send(*(int *)ctx, p, (size_t)n, 0);
  return *done < 0 ? strerror(errno) : NULL;
}

static const char *h_recv(void *ctx, void *p, long n, long *got)
{
  *got = (long)recv(*(int *)ctx, p, (size_t)n, 0);
  return *got < 0 ? strerror(errno) : NULL;
}

static void h_close(void *ctx)
{
  int *fd = ctx;

  if (*fd >= 0)
    close(*fd);
  *fd = -1;
}

static int      sock = -1;
static kb_net_t net = { &sock, h_open, h_send, h_recv, h_close };
static char     api[64];

static bool get(const char *url, const char *accept, const char *token, uint8_t **data, size_t *size, int *status,
                char *why, size_t why_size)
{
  kb_req_t req = { accept, token, api, 0 };
  bool     ok = kb_http_get(&net, url, &req, NULL, data, size, 64u << 20, NULL, why, why_size);

  *status = req.status;
  return ok;
}

/* The requests updserver saw since last asked: n of them, as JSON text. */
static char *requests(void)
{
  uint8_t *d = NULL;
  size_t   n = 0;
  int      st;
  char     url[100], why[200];

  snprintf(url, sizeof url, "%s/__requests", api);
  if (!get(url, NULL, NULL, &d, &n, &st, why, sizeof why))
    return calloc(1, 1);                 /* not listening yet */
  return (char *)d;
}

/* Whether the request log holds one for path (a prefix) with auth as said. */
static bool saw(const char *log, const char *path, bool auth)
{
  char want[300];

  snprintf(want, sizeof want, "\"path\": \"%s", path);
  for (const char *p = strstr(log, want); p != NULL; p = strstr(p + 1, want)) {
    const char *a = strstr(p, "\"auth\": ");

    if (a != NULL && strncmp(a + 8, auth ? "true" : "false", auth ? 4 : 5) == 0)
      return true;
  }
  return false;
}

static char *slurp(const char *name, size_t *n)
{
  FILE *f = fopen(name, "rb");
  char *b = NULL;
  long  l;

  *n = 0;
  if (f == NULL)
    return NULL;
  if (fseek(f, 0, SEEK_END) == 0 && (l = ftell(f)) >= 0 && (b = malloc((size_t)l + 1)) != NULL) {
    rewind(f);
    *n = fread(b, 1, (size_t)l, f);
    b[*n] = 0;
  }
  fclose(f);
  return b;
}

/* The Messages each su_api_failure token names, each with the repository
 * and the token file's place (%s twice); NoRepo saying a token is wanted. */
static void messages_checks(void)
{
  static const char *const tokens[] = { "NoRepo", "NoRepoToken", "BadToken", "TokenRefused", "RateLimit" };
  size_t                   n;
  char                    *text = slurp("../SystemSetup/Messages", &n);

  CHECK(text != NULL);
  if (text == NULL)
    return;
  for (size_t i = 0; i < sizeof tokens / sizeof tokens[0]; i++) {
    char        key[40];
    const char *line;
    int         pc = 0;

    snprintf(key, sizeof key, "\n%s:", tokens[i]);
    line = strstr(text, key);
    CHECK(line != NULL);
    if (line == NULL)
      continue;
    line += strlen(key);
    for (const char *c = line; *c != '\n' && *c != 0; c++)
      if (c[0] == '%')
        pc += c[1] == 's' ? 1 : 100;
    CHECK(pc == 2);
    if (i == 0)
      CHECK(strstr(line, "private") != NULL && strstr(line, "token") != NULL);
  }
  CHECK(strstr(text, "\nNoIndex:") != NULL);
  free(text);
}

static int free_port(void)
{
  struct sockaddr_in a;
  socklen_t          l = sizeof a;
  int                s = socket(AF_INET, SOCK_STREAM, 0), port = 0;

  memset(&a, 0, sizeof a);
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (s >= 0 && bind(s, (struct sockaddr *)&a, sizeof a) == 0 && getsockname(s, (struct sockaddr *)&a, &l) == 0)
    port = ntohs(a.sin_port);
  if (s >= 0)
    close(s);
  return port;
}

int main(void)
{
  int      port = free_port();
  pid_t    pid;
  char     ports[8], url[300], why[300], j[300], s[300], tag[64], pkg[300], local[100];
  uint8_t *d = NULL;
  size_t   n = 0;
  int      st = 0;
  char    *log;
  struct stat sb;

  messages_checks();
  {
    /* Where a token may go. */
    bool        tls;
    char        host[64];
    unsigned    p;
    const char *path;

    CHECK(kb_url_split("https://api.github.com/repos/a/b", &tls, host, sizeof host, &p, &path) && tls && p == 443 &&
          strcmp(host, "api.github.com") == 0 && strcmp(path, "/repos/a/b") == 0);
    CHECK(kb_url_split("http://127.0.0.1:8080", &tls, host, sizeof host, &p, &path) && !tls && p == 8080 &&
          strcmp(path, "/") == 0);
    CHECK(!kb_url_split("ftp://x/y", &tls, host, sizeof host, &p, &path));
    CHECK(kb_same_origin("https://api.github.com/repos/x", "https://API.github.com"));
    CHECK(!kb_same_origin("https://objects.githubusercontent.com/x", "https://api.github.com"));
    CHECK(!kb_same_origin("http://api.github.com/x", "https://api.github.com"));
    CHECK(!kb_same_origin("https://api.github.com:444/x", "https://api.github.com"));
    CHECK(!kb_same_origin("https://api.github.com.evil.example/x", "https://api.github.com"));
    CHECK(!kb_same_origin("https://api.github.com/x", NULL));
  }
  if (port == 0 || stat(REL "/riscos64-release.json", &sb) != 0) {
    printf("updtest: no port, or no %s (run systest first)\n", REL);
    return 1;
  }
  snprintf(ports, sizeof ports, "%d", port);
  snprintf(api, sizeof api, "http://127.0.0.1:%d", port);
  snprintf(local, sizeof local, "http://localhost:%d", port);
  fflush(stdout);
  if ((pid = fork()) == 0) {
    if (freopen("work/updserver.log", "w", stdout) == NULL || freopen("/dev/null", "w", stderr) == NULL)
      _exit(127);
    execlp("python3", "python3", "-I", "updserver", ports, REL, "--host", "127.0.0.1", "--store-host", "localhost",
           "--token", TOKEN, (char *)NULL);
    _exit(127);
  }
  CHECK(pid > 0);
  if (pid <= 0)
    return 1;
  for (int i = 0; i < 100; i++) {         /* up to 10 s for it to listen */
    char *l = requests();
    bool  up = l != NULL && l[0] == '[';

    free(l);
    if (up)
      break;
    usleep(100000);
  }

  /* No token: a private repository is 404, said so. */
  snprintf(url, sizeof url, "%s/repos/andrewtimmins/riscos-64/releases?per_page=20", api);
  CHECK(!get(url, "application/vnd.github+json", NULL, &d, &n, &st, why, sizeof why) && st == 404);
  CHECK(su_api_failure(st, false) != NULL && strcmp(su_api_failure(st, false), "NoRepo") == 0);
  free(d);
  log = requests();
  CHECK(saw(log, "/repos/andrewtimmins/riscos-64/releases?per_page=20", false));
  free(log);

  /* The token, to the API: the list; the card image and the draft passed over. */
  CHECK(get(url, "application/vnd.github+json", TOKEN, &d, &n, &st, why, sizeof why) && st == 200);
  CHECK(d != NULL && strstr((char *)d, "preview-18122026") != NULL &&
        strstr((char *)d, "preview-18122026") < strstr((char *)d, "\"tag_name\": \"test\""));
  CHECK(su_github_assets((char *)d, n, true, j, s, sizeof j, tag, sizeof tag) && strcmp(tag, "test") == 0);
  CHECK(strstr(j, "/repos/andrewtimmins/riscos-64/releases/assets/") != NULL && strncmp(j, api, strlen(api)) == 0);
  {
    char b[300];

    CHECK(su_github_assets((char *)d, n, false, b, s, sizeof b, tag, sizeof tag) && strstr(b, "/download/") != NULL &&
          strstr(b, "draft-") == NULL);
  }
  log = requests();
  CHECK(saw(log, "/repos/andrewtimmins/riscos-64/releases?per_page=20", true));
  CHECK(strstr(log, "\"version\": \"2022-11-28\"") != NULL);
  free(log);

  /* The index by its API url with the token, through the redirect to the
   * store on another host (localhost): the token not sent there. */
  {
    uint8_t     *index = NULL, *sig = NULL;
    size_t       in = 0, sn = 0, kn = 0;
    char        *pem = slurp("work/upd/test.pub", &kn);
    su_keys_t    keys;
    su_release_t r;

    su_github_assets((char *)d, n, true, j, s, sizeof j, tag, sizeof tag);
    CHECK(get(j, "application/octet-stream", TOKEN, &index, &in, &st, why, sizeof why) && st == 200);
    CHECK(get(s, "application/octet-stream", TOKEN, &sig, &sn, &st, why, sizeof why) && sn == 64);
    log = requests();
    CHECK(saw(log, j + strlen(api), true));
    CHECK(saw(log, "/store/riscos64-release.json", false) && !saw(log, "/store/riscos64-release.json", true));
    CHECK(saw(log, "/store/riscos64-release.sig", false) && !saw(log, "/store/riscos64-release.sig", true));
    CHECK(strstr(log, "\"accept\": \"application/octet-stream\"") != NULL);
    CHECK(strstr(log, "\"host\": \"localhost:") != NULL);
    free(log);
    memset(&keys, 0, sizeof keys);
    CHECK(pem != NULL && su_keys_add_pem(&keys, pem) == 1);
    CHECK(index != NULL && sig != NULL && sn == 64 && su_verify(&keys, sig, index, in));
    CHECK(su_release_parse((char *)index, in, "BCM2837", &r, why, sizeof why));
    /* The package, by its API url, checked against the index. */
    CHECK(su_github_asset((char *)d, n, r.asset, true, pkg, sizeof pkg));
    {
      uint8_t *p = NULL, sha[32];
      size_t   pn = 0;

      CHECK(get(pkg, "application/octet-stream", TOKEN, &p, &pn, &st, why, sizeof why));
      su_sha256(p, pn, sha);
      CHECK(p != NULL && pn == r.size && memcmp(sha, r.sha, 32) == 0);
      free(p);
    }
    log = requests();
    CHECK(saw(log, "/store/", false) && !saw(log, "/store/", true));
    free(log);
    free(pem);
    free(index);
    free(sig);
  }

  /* An address a reply names on another host never gets the token: the
   * same list asked of localhost is refused (404) for want of it. */
  snprintf(url, sizeof url, "%s/repos/andrewtimmins/riscos-64/releases?per_page=20", local);
  {
    uint8_t *x = NULL;
    size_t   xn = 0;

    CHECK(!get(url, NULL, TOKEN, &x, &xn, &st, why, sizeof why) && st == 404);
    CHECK(strstr(why, TOKEN) == NULL);
    free(x);
  }
  log = requests();
  CHECK(saw(log, "/repos/andrewtimmins/riscos-64/releases", false) && !saw(log, "/repos/andrewtimmins/riscos-64/releases", true));
  free(log);
  free(d);

  kill(pid, SIGTERM);
  waitpid(pid, NULL, 0);
  {
    /* Nothing logged the token. */
    char *server = slurp("work/updserver.log", &n);

    CHECK(server != NULL && strstr(server, TOKEN) == NULL);
    free(server);
  }
  printf("updtest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
