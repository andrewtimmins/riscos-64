/* sectry: the Security page's proof in QEMU (Kernel h.security).  Asks the
 * kernel to run a HAL entry that is for modules only (HAL_Timers, which
 * only counts the timers) from this program, as a 5.30 program could: with
 * SecProgramCode on it is refused (NotPrivileged), with it off, or with
 * this program excepted, it runs and answers. */
#include <stdio.h>
#include "kernel.h"
#include "swis.h"

int main(void)
{
  long             timers = -1, word = 0;
  _kernel_oserror *e = _swix(OS_Hardware, _INR(8, 9) | _OUT(0), 0L, 12L, &timers);

  char why[256];
  if (e != NULL)
    snprintf(why, sizeof why, "%s", e->errmess);   /* the error block is shared */
  FILE *f = fopen("/tmp/sectry.txt", "a");

  (void)_swix(0x94, _IN(0) | _OUT(0), 0L, &word);
  if (f == NULL)
    f = stdout;
  fprintf(f, "sectry: switches &%lX (ProgramCode %s, this program %sexcepted)\n", word,
         (word & 1) ? "on" : "off", (word & 0x10000) ? "" : "not ");
  if (e != NULL)
    fprintf(f, "sectry: REFUSED: %s\n", why);
  else
    fprintf(f, "sectry: RAN: HAL_Timers says %ld timers\n", timers);
  if (f != stdout)
    fclose(f);
  return 0;
}
