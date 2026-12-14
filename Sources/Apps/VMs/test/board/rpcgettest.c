/* rpcgettest.c: the New VM wizard's Risc PC job (c.rpcget) run on the board without the desktop, as !VMs runs it
 * for a machine the wizard made: the downloads over AcornSSL and their checks, the ROM, the disc.  Then the machine
 * is written as a VMachine file, for vmrun -shot to boot.
 *
 *   rpcgettest <catalogue> <downloads folder> <machine folder> <rom id | ROM file> <disc group> <disc MB> <log>
 *
 * e.g. WimpTask <this> <VMs$Dir>.Catalogue $.Scratch.T.Downloads $.Scratch.T.RPC530 riscpc-rool-530 rool-hd4 1024
 * $.Scratch.T.log (built by gmake test-board; run with rd's cmd "WimpTask ...", which shows nothing). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "filenames.h"
#include "kernel.h"
#include "swis.h"

#include "rpcget.h"
#include "vmcat.h"
#include "vmdef.h"
#include "vmm.h"

static vcat_t cat[VCAT_MAX];

int main(int argc, char *argv[])
{
  rpcget_plan_t p;
  rpcget_t     *g;
  FILE         *log;
  char         *text, file[400], *leaf;
  size_t        n;
  int           st, last = -1;
  vmdef_t       d;
  char          lastwhat[80] = "";

  if (argc != 8)
    return 2;
  {
    char px[400];

    log = filename_to_posix(argv[7], px, sizeof px) == 0 ? fopen(px, "w") : NULL;
  }
  if (log == NULL)
    return 1;
  text = vmdef_read_text(argv[1], NULL);
  n = text != NULL ? vcat_parse(text, cat, VCAT_MAX) : 0;
  memset(&p, 0, sizeof p);
  snprintf(p.cache, sizeof p.cache, "%s", argv[2]);
  snprintf(p.rom_out, sizeof p.rom_out, "%s.ROM", argv[3]);
  for (size_t i = 0; i < n; i++) {
    if (strcmp(cat[i].id, argv[4]) == 0)
      p.rom = &cat[i];
    if (strcmp(cat[i].os, "riscpc") == 0 && strcmp(cat[i].role, "disc") == 0 && strcmp(cat[i].group, argv[5]) == 0 &&
        p.ndisc < RPCGET_PARTS)
      p.disc[p.ndisc++] = &cat[i];
    if (strcmp(cat[i].os, "riscpc") == 0 && strcmp(cat[i].role, "system") == 0 && strcmp(argv[5], "rool-hd4") == 0)
      p.system = &cat[i];
  }
  if (p.rom == NULL)
    snprintf(p.user_rom, sizeof p.user_rom, "%s", argv[4]);
  snprintf(p.disc_out, sizeof p.disc_out, "%s.Disc", argv[3]);
  p.disc_mb = (uint64_t)strtoul(argv[6], NULL, 10);
  vmdef_mkdirs(argv[3]);
  fprintf(log, "rpcgettest: %zu catalogue entries, rom %s, %d disc archives, system %s\n", n,
          p.rom != NULL ? p.rom->id : p.user_rom, p.ndisc, p.system != NULL ? p.system->id : "none");
  fflush(log);
  g = rpcget_new(&p);
  while ((st = rpcget_step(g, 200)) == RG_BUSY) {
    int pc = rpcget_percent(g) / 10;

    if (pc != last || strcmp(lastwhat, rpcget_stage(g)) != 0) {
      fprintf(log, "  %s %d%%\n", rpcget_stage(g), rpcget_percent(g));
      fflush(log);
      last = pc;
      snprintf(lastwhat, sizeof lastwhat, "%s", rpcget_stage(g));
    }
    (void)_swix(OS_Byte, _INR(0, 1), 19L, 0L);              /* a frame's pause, as null events would give */
  }
  fprintf(log, "rpcgettest: %s%s, ROM version %d\n", st == RG_DONE ? "done" : "FAILED: ",
          st == RG_DONE ? "" : rpcget_error(g), rpcget_rom_version(g));
  rpcget_free(g);
  if (st == RG_DONE) {
    vmdef_defaults(&d, VM_KIND_RISCPC);
    leaf = strrchr(argv[3], '.');
    snprintf(d.name, sizeof d.name, "%s", leaf != NULL ? leaf + 1 : argv[3]);
    snprintf(d.os, sizeof d.os, "riscpc");
    snprintf(d.rom, sizeof d.rom, "%s.ROM", argv[3]);
    snprintf(d.disc, sizeof d.disc, "%s.Disc", argv[3]);
    d.disc_mb = (unsigned)p.disc_mb;
    d.memory_mb = 64;
    d.cpus = 1;
    d.vram_mb = 2;
    d.riscpc_cpu = 1;
    d.net = false;
    snprintf(file, sizeof file, "%s.%s", argv[3], d.name);
    fprintf(log, "rpcgettest: machine %s %s\n", file, vmdef_save(file, &d) ? "saved" : "NOT SAVED");
  }
  fclose(log);
  return st == RG_DONE ? 0 : 1;
}
