/* ADFS's own C (Sources.FileSys.ADFS) on the host: a G disc repaired as
 * the module repairs one (c.grepair), through the module's own calls, so
 * that Tools.adfs testgrepair can prove it on damaged images.
 *
 *   repair <image> ask       *CheckMap -Repair -AtBoot: the disc mounted
 *                            as the module mounts one (mount_device), then
 *                            its check with VFS_CHECK_REPAIR |
 *                            VFS_CHECK_AT_MOUNT, as OS_VFS 54 calls it
 *   repair <image> mount     the next start: the disc mounted, which makes
 *                            the repair if the request is there
 *   repair <image> offline   *CheckMap -Repair on a disc not in use: the
 *                            disc mounted, then checked with
 *                            VFS_CHECK_REPAIR (dismounted, repaired as it
 *                            is mounted again)
 *
 * What the module says goes to standard output; exit status 0 if the
 * disc was mounted (and, for ask, the request made).
 */

#define HOST_NO_MAIN
#include "host.c"

int main(int argc, char *argv[])
{
  FILE            *f;
  static char      report[64 * 1024];
  _kernel_oserror *e = NULL;

  if (argc < 3 || (f = fopen(argv[1], "r+b")) == NULL) {
    fprintf(stderr, "repair <image> ask|mount|offline\n");
    return 2;
  }
  if (!mount_device((long)(uintptr_t)f) || discs[0].mount == NULL) {
    printf("repair: FAILED: the disc was not mounted\n");
    return 1;
  }
  if (strcmp(argv[2], "ask") == 0)
    e = l_check(&discs[0], VFS_CHECK_REPAIR | VFS_CHECK_AT_MOUNT, report, sizeof report);
  else if (strcmp(argv[2], "offline") == 0)
    e = l_check(&discs[0], VFS_CHECK_REPAIR, report, sizeof report);
  if (e != NULL) {
    printf("repair: FAILED: %s\n", e->errmess);
    return 1;
  }
  if (report[0] != 0)
    printf("repair: report:\n%s", report);
  fclose(f);
  printf("repair: done\n");
  return 0;
}
