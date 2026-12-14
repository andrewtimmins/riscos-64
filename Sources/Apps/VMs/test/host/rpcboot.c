/* rpcboot.c: host test of the Risc PC machine (h.rpc): boot a ROM headless and write the screen as
 * PNG pictures.
 *
 *   rpcboot <rom> [-cpu arm710|sa110] [-ram MB] [-vram MB] [-secs N] [-every N] [-out DIR]
 *           [-hd image] [-fd image] [-cmos file] [-keys "text" at secs]... [-script file]
 *
 * -script follows a file of commands, a line at a time, waiting for more as tail -f does (append
 * lines to drive a machine by hand; the machine runs on while it waits): run SECS,
 * type TEXT ('|' is Return, '~' F12, '`' Escape), shot FILE.PNG, quit.
 *
 * Runs the machine for N seconds of its own time, writing DIR/frame-<secs>.png every `every`
 * seconds and DIR/last.png at the end, with the log on stderr. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <time.h>

#include "rpc.h"

/* -realtime: run the machine as c.rpcvm's thread does, against the host's clock. */
static uint64_t host_ns(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void realtime_run(rpc_t *r, uint64_t secs)
{
  uint64_t base = host_ns(), stop = base + secs * 1000000000ull;

  while (host_ns() < stop) {
    uint64_t host = host_ns() - base, emu = rpc_now(r);

    if (emu > host + 2000000u) {
      struct timespec ts = { 0, (long)(emu - host > 10000000u ? 10000000u : emu - host) };
      nanosleep(&ts, NULL);
      continue;
    }
    if (host > emu + 200000000u)
      rpc_skip(r, host - emu - 200000000u);
    rpc_run(r, 10000000u);
  }
}

/* -wav FILE: the machine's sound, as raw 16-bit stereo with a WAV header written at the end. */
static FILE    *wav;
static uint32_t wav_bytes, wav_rate;
static void sound_out(void *ctx, const void *data, uint32_t bytes, unsigned rate)
{
  (void)ctx;
  if (wav == NULL)
    return;
  fwrite(data, 1, bytes, wav);
  wav_bytes += bytes;
  wav_rate = rate;
}

static void wav_close(void)
{
  uint8_t h[44];
  uint32_t v[11] = { 0x46464952u, 36 + wav_bytes, 0x45564157u, 0x20746D66u, 16, 0x00020001u, wav_rate,
                     wav_rate * 4, 0x00100004u, 0x61746164u, wav_bytes };
  if (wav == NULL)
    return;
  memcpy(h, v, 44);
  fseek(wav, 0, SEEK_SET);
  fwrite(h, 1, 44, wav);
  fclose(wav);
  fprintf(stderr, "[rpcboot] sound: %u bytes at %u Hz\n", wav_bytes, wav_rate);
}

static void say(void *ctx, const char *line)
{
  (void)ctx;
  fprintf(stderr, "[rpc] %s\n", line);
}

/* ---- PNG, stored (uncompressed deflate) ---- */
static uint32_t crc_table[256];
static uint32_t crc(uint32_t c, const uint8_t *p, size_t n)
{
  if (crc_table[1] == 0)
    for (uint32_t k = 0; k < 256; k++) {
      uint32_t v = k;
      for (int j = 0; j < 8; j++)
        v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
      crc_table[k] = v;
    }
  c = ~c;
  while (n--)
    c = crc_table[(c ^ *p++) & 0xFF] ^ (c >> 8);
  return ~c;
}
static void be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void chunk(FILE *f, const char *type, const uint8_t *d, uint32_t n)
{
  uint8_t h[8];
  be32(h, n);
  memcpy(h + 4, type, 4);
  fwrite(h, 1, 8, f);
  fwrite(d, 1, n, f);
  uint32_t c = crc(crc(0, (const uint8_t *)type, 4), d, n);
  be32(h, c);
  fwrite(h, 1, 4, f);
}
static bool write_png(const char *path, const uint8_t *bgrx, unsigned w, unsigned h, unsigned stride)
{
  FILE   *f = fopen(path, "wb");
  size_t  raw_n = (size_t)h * (1 + 3 * w), z_n = 2 + raw_n + 5 * (raw_n / 65535 + 1) + 4, zi = 0;
  uint8_t *raw = malloc(raw_n), *z = malloc(z_n), ihdr[13];
  uint32_t a = 1, b = 0;

  if (f == NULL || raw == NULL || z == NULL)
    return false;
  for (unsigned y = 0; y < h; y++) {
    uint8_t *o = raw + (size_t)y * (1 + 3 * w);
    *o++ = 0;
    for (unsigned x = 0; x < w; x++) {
      const uint8_t *p = bgrx + (size_t)y * stride + 4 * x;
      *o++ = p[2]; *o++ = p[1]; *o++ = p[0];
    }
  }
  z[zi++] = 0x78; z[zi++] = 0x01;
  for (size_t at = 0; at < raw_n || raw_n == 0;) {
    size_t n = raw_n - at > 65535 ? 65535 : raw_n - at;
    z[zi++] = at + n >= raw_n ? 1 : 0;
    z[zi++] = n & 0xFF; z[zi++] = n >> 8; z[zi++] = ~n & 0xFF; z[zi++] = (~n >> 8) & 0xFF;
    memcpy(z + zi, raw + at, n);
    zi += n;
    at += n;
    if (raw_n == 0) break;
  }
  for (size_t k = 0; k < raw_n; k++) { a = (a + raw[k]) % 65521; b = (b + a) % 65521; }
  be32(z + zi, b << 16 | a);
  zi += 4;
  fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
  be32(ihdr, w); be32(ihdr + 4, h);
  ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = ihdr[11] = ihdr[12] = 0;
  chunk(f, "IHDR", ihdr, 13);
  chunk(f, "IDAT", z, (uint32_t)zi);
  chunk(f, "IEND", NULL, 0);
  fclose(f);
  free(raw);
  free(z);
  return true;
}

static uint8_t *load(const char *path, size_t *n)
{
  FILE    *f = fopen(path, "rb");
  uint8_t *p;

  if (f == NULL)
    return NULL;
  fseek(f, 0, SEEK_END);
  *n = (size_t)ftell(f);
  fseek(f, 0, SEEK_SET);
  p = malloc(*n ? *n : 1);
  if (p != NULL && fread(p, 1, *n, f) != *n) {
    free(p);
    p = NULL;
  }
  fclose(f);
  return p;
}

static bool disc_read(void *ctx, uint64_t off, void *buf, size_t n)
{
  return fseek(ctx, (long)off, SEEK_SET) == 0 && fread(buf, 1, n, ctx) == n;
}
static bool disc_write(void *ctx, uint64_t off, const void *buf, size_t n)
{
  return fseek(ctx, (long)off, SEEK_SET) == 0 && fwrite(buf, 1, n, ctx) == n;
}

static bool shot(rpc_t *r, const char *path)
{
  static uint8_t buf[2048 * 2048 * 4];
  unsigned w, h, gen;

  if (!rpc_display_size(r, &w, &h, &gen) || !rpc_frame(r, buf, 2048 * 4, 2048, 2048)) {
    fprintf(stderr, "[rpcboot] no display: VIDCR &%X control &%X H %X-%X V %X-%X\n", r->iomd.reg[0x1E0 / 4],
            r->vidc.control, r->vidc.reg[8][3], r->vidc.reg[8][4], r->vidc.reg[9][3], r->vidc.reg[9][4]);
    return false;
  }
  if (w > 2048) w = 2048;
  if (h > 2048) h = 2048;
  return write_png(path, buf, w, h, 2048 * 4);
}

/* Set 2 codes for typing text (letters, digits, space, return, '*', '.'). */
static unsigned set2(char ch, bool *shift)
{
  static const char *letters = "abcdefghijklmnopqrstuvwxyz";
  static const uint8_t lc[26] = { 0x1C, 0x32, 0x21, 0x23, 0x24, 0x2B, 0x34, 0x33, 0x43, 0x3B, 0x42, 0x4B, 0x3A,
                                  0x31, 0x44, 0x4D, 0x15, 0x2D, 0x1B, 0x2C, 0x3C, 0x2A, 0x1D, 0x22, 0x35, 0x1A };
  static const uint8_t dc[10] = { 0x45, 0x16, 0x1E, 0x26, 0x25, 0x2E, 0x36, 0x3D, 0x3E, 0x46 };
  const char *p;

  *shift = false;
  if (ch >= 'A' && ch <= 'Z') { *shift = true; ch = (char)(ch - 'A' + 'a'); }
  if ((p = strchr(letters, ch)) != NULL && ch) return lc[p - letters];
  if (ch >= '0' && ch <= '9') return dc[ch - '0'];
  switch (ch) {
  case ' ': return 0x29;
  case '\n': return 0x5A;
  case '.': return 0x49;
  case '*': *shift = true; return 0x3E;
  case '-': return 0x4E;
  case ':': *shift = true; return 0x4C;
  case '$': *shift = true; return 0x25;
  case '!': *shift = true; return 0x16;
  case '"': *shift = true; return 0x1E;
  case '~': return 0x07;                 /* F12: the desktop's command line */
  case '`': return 0x76;                 /* Escape */
  case '&': *shift = true; return 0x3D;
  case '_': *shift = true; return 0x4E;
  case '<': *shift = true; return 0x41;
  case '>': *shift = true; return 0x49;
  default: return 0;
  }
}

/* RPC_WATCH=addr,addr,...: the registers each time the CPU reaches one (the first 20 times). */
static uint32_t watch_pc[16];
static unsigned watch_n, watch_hits;
static int watch_reg = -1;
static uint32_t watch_last, watch_last_pc;
static void watch_trace(arm_cpu_t *c)
{
  if (getenv("RPC_WATCHZERO") != NULL) {
    static unsigned n;
    static uint32_t prev[8];
    static unsigned at;
    static uint32_t target = 0, last = 0xFFFFFFFF;
    if (getenv("RPC_WATCHPREV") != NULL && target == 0)
      target = (uint32_t)strtoul(getenv("RPC_WATCHPREV"), NULL, 16);
    /* a jump (not the next word) to the target */
    if (c->pc == target && last + 4 != c->pc && n++ < 6) {
      fprintf(stderr, "[watch0] reached 0; before:");
      for (unsigned k = 0; k < 8; k++)
        fprintf(stderr, " %08X", prev[(at + k) & 7]);
      fprintf(stderr, " cpsr %08X\n", arm_sys_cpsr(c));
    }
    if (c->pc != last + 4) prev[at++ & 7] = last;
    last = c->pc;
  }
  if (getenv("RPC_WATCHDROP") != NULL) {    /* from the ROM's high addresses down into page zero */
    static uint32_t lastpc;
    static unsigned n;
    if (lastpc >= 0x03000000u && lastpc < 0x04000000u && c->pc < 0x03000000u && n++ < 10)
      fprintf(stderr, "[drop] %08X -> %08X cpsr %08X r14 %08X\n", lastpc, c->pc, arm_sys_cpsr(c), c->r[14]);
    lastpc = c->pc;
  }
  if (getenv("RPC_WATCH26") != NULL) {
    static int last = -1;
    static unsigned n;
    if ((int)c->r26 != last && n++ < 30)
      fprintf(stderr, "[watch26] r26 %d at pc %08X cpsr %08X (after %08X)\n", c->r26, c->pc, arm_sys_cpsr(c), watch_last_pc);
    last = c->r26;
    watch_last_pc = c->pc;
  }
  if (watch_reg >= 0) {
    if (c->r[watch_reg] != watch_last && watch_hits < 200) {
      watch_hits++;
      fprintf(stderr, "[watchreg] r%d %08X -> %08X after pc %08X\n", watch_reg, watch_last, c->r[watch_reg], watch_last_pc);
      watch_last = c->r[watch_reg];
    }
    watch_last_pc = c->pc;
  }
  for (unsigned k = 0; k < watch_n; k++)
    if (c->pc == watch_pc[k] && watch_hits < 20) {
      watch_hits++;
      fprintf(stderr, "[watch] pc %08X:", c->pc);
      for (unsigned j = 0; j < 15; j++)
        fprintf(stderr, " r%u=%X", j, c->r[j]);
      fprintf(stderr, " cpsr=%08X\n", arm_sys_cpsr(c));
    }
}

static void type_text(rpc_t *r, const char *text)
{
  for (const char *p = text; *p; p++) {
    bool sh;
    unsigned code = set2(*p == '|' ? '\n' : *p, &sh);
    if (code == 0) continue;
    if (sh) { rpc_key(r, 0x12, true); rpc_run(r, 20000000u); }
    rpc_key(r, code, true); rpc_run(r, 30000000u);
    rpc_key(r, code, false); rpc_run(r, 30000000u);
    if (sh) { rpc_key(r, 0x12, false); rpc_run(r, 20000000u); }
  }
}

int main(int argc, char **argv)
{
  rpc_config_t cfg;
  size_t       rom_n = 0;
  unsigned     secs = 20, every = 5;
  const char  *out = ".", *keys[32] = { 0 };
  double       keys_at[32];
  unsigned     nkeys = 0;
  const char  *cmos_file = NULL, *script = NULL;
  rpc_t       *r;
  char         path[512];

  if (argc < 2) {
    fprintf(stderr, "rpcboot <rom> [-cpu arm710|sa110] [-ram MB] [-vram MB] [-secs N] [-every N] [-out DIR] [-hd img] [-cmos f] [-keys text secs]\n");
    return 1;
  }
  memset(&cfg, 0, sizeof cfg);
  cfg.cpu = RPC_CPU_SA110;
  cfg.ram_mb = 64;
  cfg.vram_mb = 2;
  cfg.log = say;
  cfg.rom = load(argv[1], &rom_n);
  cfg.rom_size = (uint32_t)rom_n;
  if (cfg.rom == NULL) {
    fprintf(stderr, "rpcboot: cannot read %s\n", argv[1]);
    return 1;
  }
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "-cpu") && i + 1 < argc) cfg.cpu = !strcmp(argv[++i], "arm710") ? RPC_CPU_ARM710 : RPC_CPU_SA110;
    else if (!strcmp(argv[i], "-ram") && i + 1 < argc) cfg.ram_mb = (unsigned)atoi(argv[++i]);
    else if (!strcmp(argv[i], "-vram") && i + 1 < argc) cfg.vram_mb = (unsigned)atoi(argv[++i]);
    else if (!strcmp(argv[i], "-secs") && i + 1 < argc) secs = (unsigned)atoi(argv[++i]);
    else if (!strcmp(argv[i], "-every") && i + 1 < argc) every = (unsigned)atoi(argv[++i]);
    else if (!strcmp(argv[i], "-out") && i + 1 < argc) out = argv[++i];
    else if (!strcmp(argv[i], "-cmos") && i + 1 < argc) cmos_file = argv[++i];
    else if (!strcmp(argv[i], "-script") && i + 1 < argc) script = argv[++i];
    else if (!strcmp(argv[i], "-wav") && i + 1 < argc) {
      wav = fopen(argv[++i], "wb");
      if (wav != NULL) fseek(wav, 44, SEEK_SET);
      cfg.sound = sound_out;
    }
    else if (!strcmp(argv[i], "-keys") && i + 2 < argc && nkeys < 32) { keys[nkeys] = argv[++i]; keys_at[nkeys++] = atof(argv[++i]); }
    else if ((!strcmp(argv[i], "-hd") || !strcmp(argv[i], "-fd")) && i + 1 < argc) {
      rpc_disc_t *d = argv[i][1] == 'h' ? &cfg.hd[0] : &cfg.fd[0];
      FILE *f = fopen(argv[++i], "r+b");
      if (f == NULL) { fprintf(stderr, "rpcboot: cannot open %s\n", argv[i]); return 1; }
      fseek(f, 0, SEEK_END);
      d->size = (uint64_t)ftell(f);
      d->ctx = f;
      d->read = disc_read;
      d->write = disc_write;
    }
  }
  if (cmos_file != NULL) {
    size_t n;
    uint8_t *c = load(cmos_file, &n);
    if (c != NULL && n == 256) memcpy(cfg.cmos, c, 256);   /* else a new machine's, written at the end */
    free(c);
  }
  r = rpc_new(&cfg);
  if (r == NULL) {
    fprintf(stderr, "rpcboot: cannot make the machine\n");
    return 1;
  }
  r->log_aborts = getenv("RPC_ABORTS") != NULL;
  r->trace_dev = getenv("RPC_DEVLOG") != NULL;
  if (getenv("RPC_IOLOG") != NULL) {             /* RPC_IOLOG=count,seconds */
    r->io_log = (unsigned)atoi(getenv("RPC_IOLOG"));
    r->io_log_after = strchr(getenv("RPC_IOLOG"), ',') ? (uint64_t)atoi(strchr(getenv("RPC_IOLOG"), ',') + 1) * 1000000000ull : 0;
  }
  if (getenv("RPC_WATCH26") != NULL || getenv("RPC_WATCHZERO") != NULL || getenv("RPC_WATCHDROP") != NULL)
    r->cpu.trace = watch_trace;
  if (getenv("RPC_WATCHREG") != NULL) {
    watch_reg = atoi(getenv("RPC_WATCHREG"));
    r->cpu.trace = watch_trace;
  }
  if (getenv("RPC_WATCH") != NULL) {
    for (char *p = getenv("RPC_WATCH"); *p && watch_n < 16; ) {
      watch_pc[watch_n++] = (uint32_t)strtoul(p, &p, 16);
      if (*p == ',') p++;
    }
    r->cpu.trace = watch_trace;
  }
  if (script != NULL) {                    /* commands, one a line: run SECS, type TEXT, shot FILE, quit */
    FILE *f = fopen(script, "r");
    char  line[600];

    while (f != NULL) {
      if (fgets(line, sizeof line, f) == NULL) {   /* followed as tail -f does: lines appended later */
        clearerr(f);
        rpc_run(r, 20000000u);                  /* the machine runs on meanwhile */
        continue;
      }
      line[strcspn(line, "\n")] = 0;
      if (!strncmp(line, "run ", 4))
        for (double left = atof(line + 4); left > 0; left -= 0.1)
          rpc_run(r, 100000000u);
      else if (!strncmp(line, "realtime ", 9))
        realtime_run(r, (uint64_t)atoi(line + 9));
      else if (!strncmp(line, "type ", 5))
        type_text(r, line + 5);
      else if (!strncmp(line, "shot ", 5))
        fprintf(stderr, "[rpcboot] %s\n", shot(r, line + 5) ? line + 5 : "(no display)");
      else if (!strcmp(line, "quit"))
        break;
      fflush(stderr);
    }
    secs = 0;
  }
  for (unsigned t = 0; t < secs * 10; t++) {
    rpc_run(r, 100000000u);
    for (unsigned k = 0; k < nkeys; k++)
      if (keys[k] != NULL && t / 10.0 >= keys_at[k]) {
        type_text(r, keys[k]);
        keys[k] = NULL;
      }
    if (every && (t + 1) % (every * 10) == 0) {
      snprintf(path, sizeof path, "%s/frame-%03u.png", out, (t + 1) / 10);
      fprintf(stderr, "[rpcboot] %.1f s: pc &%08X mode %02X steps %llu %s\n", (t + 1) / 10.0, r->cpu.pc,
              arm_sys_cpsr(&r->cpu) & 0x1F, (unsigned long long)r->cpu.steps, shot(r, path) ? path : "(no display)");
    }
  }
  if (cmos_file != NULL) {
    uint8_t c[256];
    FILE *f;
    rpc_cmos(r, c);
    if ((f = fopen(cmos_file, "wb")) != NULL) {
      fwrite(c, 1, 256, f);
      fclose(f);
    }
  }
  wav_close();
  fprintf(stderr, "[rpcboot] regs:");
  for (unsigned k = 0; k < 15; k++)
    fprintf(stderr, " r%u=%08X", k, r->cpu.r[k]);
  fprintf(stderr, " cpsr=%08X\n", arm_sys_cpsr(&r->cpu));
  snprintf(path, sizeof path, "%s/last.png", out);
  fprintf(stderr, "[rpcboot] end: pc &%08X %s\n", r->cpu.pc, shot(r, path) ? path : "(no display)");
  return 0;
}

