/* ADFS's own C (Sources.FileSys.ADFS), run on the host to copy a host
 * folder into a disc image of any format the module writes (E, E+, F,
 * F+ or G), as Tools.adfs adfsput builds it.  For the Risc PC machine in
 * !VMs (Sources.Apps.VMs c.rpc): a disc that RISC OS 3.7, 4.39 or 5.30
 * formatted (HForm, or *Format on a floppy) is filled from a HostFS
 * folder here, by the same code that writes discs on RiscOS-64.
 *
 *   put <image> <host folder> [<directory on the disc>]
 *
 * Typed files are stamped with the host file's modification time.
 *
 * Names keep a ",xxx" suffix as the file type (RPCEmu's HostFS and
 * Tools.pi.mkimage name files so); a file without one is type FFF (Text)
 * unless its name ends ",lxa" (load and execution addresses: name,
 * llllllll-eeeeeeee).  An object already on the disc is replaced.  Exit
 * status 0 when every object was written and the lengths are on the disc. */

#define HOST_NO_MAIN
#include "host.c"

#include <dirent.h>
#include <sys/stat.h>

static unsigned copied_files, copied_dirs;

static uint64_t path_dir(const char *path)
{
  char     name[256];
  uint64_t at = ROOT_INO, next;

  while (*path != 0) {
    size_t n = strcspn(path, ".");
    vfs_attr_t attr;

    memcpy(name, path, n);
    name[n] = 0;
    next = find(at, name);
    if (next == 0) {
      memset(&attr, 0, sizeof attr);
      attr.kind = VFS_DIRECTORY;
      attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
      step(l_create(&disc, at, name, &attr, &next), name);
    }
    at = next;
    path += n + (path[n] == '.');
  }
  return at;
}

/* A host name to RISC OS's: the type suffix taken off, '.' as '/'. */
static void riscos_name(const char *host, char *out, size_t size, uint32_t *load, uint32_t *exec)
{
  const char *comma = strrchr(host, ',');
  size_t      n = strlen(host);
  unsigned    type = 0xFFF;

  *load = 0;
  *exec = 0;
  if (comma != NULL && n - (size_t)(comma - host) == 4 &&
      sscanf(comma + 1, "%3x", &type) == 1)
    n = (size_t)(comma - host);
  else if (comma != NULL && strlen(comma) == 18 && comma[9] == '-' &&
           sscanf(comma + 1, "%8x-%8x", load, exec) == 2) {
    n = (size_t)(comma - host);
    type = 0x1000;
  }
  if (n >= size)
    n = size - 1;
  for (size_t k = 0; k < n; k++)
    out[k] = host[k] == '.' ? '/' : host[k];
  out[n] = 0;
  if (type != 0x1000) {
    *load = 0xFFF00000u | (uint32_t)type << 8;
    *exec = 0;
  }
}

static void put_tree(const char *host, uint64_t dir)
{
  DIR           *d = opendir(host);
  struct dirent *e;

  if (d == NULL) {
    step(&(_kernel_oserror){ 3, "cannot read the host folder" }, host);
    return;
  }
  while ((e = readdir(d)) != NULL) {
    char        path[4096], name[256];
    struct stat st;
    uint32_t    load, exec;
    uint64_t    ino, old;
    vfs_attr_t  attr;

    if (e->d_name[0] == '.')
      continue;
    snprintf(path, sizeof path, "%s/%s", host, e->d_name);
    if (stat(path, &st) != 0)
      continue;
    riscos_name(e->d_name, name, sizeof name, &load, &exec);
    memset(&attr, 0, sizeof attr);
    attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
    if (S_ISDIR(st.st_mode)) {
      ino = find(dir, name);
      if (ino == 0) {
        attr.kind = VFS_DIRECTORY;
        step(l_create(&disc, dir, name, &attr, &ino), path);
      }
      copied_dirs++;
      if (ino != 0)
        put_tree(path, ino);
      continue;
    }
    if (!S_ISREG(st.st_mode))
      continue;
    if ((old = find(dir, name)) != 0)
      step(l_remove(&disc, dir, name, old), "replace");
    attr.kind = VFS_FILE;
    attr.access |= VFS_ACCESS_PUBLIC_READ;
    attr.load = load;
    attr.exec = exec;
    if ((load >> 20) == 0xFFFu) {         /* typed: the time stamp from the host's (centiseconds from 1900) */
      uint64_t cs = ((uint64_t)st.st_mtime + 2208988800ull) * 100u;
      attr.load = (load & 0xFFFFFF00u) | (uint32_t)(cs >> 32 & 0xFF);
      attr.exec = (uint32_t)cs;
    }
    ino = 0;
    if (l_create(&disc, dir, name, &attr, &ino) != NULL) {
      step(&(_kernel_oserror){ 3, "could not be made" }, path);
      continue;
    }
    if (st.st_size > 0) {
      FILE  *f = fopen(path, "rb");
      char  *buf = malloc((size_t)st.st_size);
      size_t got = f && buf ? fread(buf, 1, (size_t)st.st_size, f) : 0;

      if (f)
        fclose(f);
      if (got != (size_t)st.st_size || l_write(&disc, ino, NULL, 0, buf, got) != NULL)
        step(&(_kernel_oserror){ 3, "could not be written" }, path);
      free(buf);
    }
    copied_files++;
  }
  closedir(d);
}

int main(int argc, char *argv[])
{
  FILE *f;

  if (argc < 3 || (f = fopen(argv[1], "r+b")) == NULL) {
    fprintf(stderr, "put <image> <host folder> [<directory on the disc>]\n");
    return 2;
  }
  step(adfs_mount(f, &disc), "mount");
  if (failures != 0)
    return 1;
  printf("put: the disc is %s\n", format_name(&disc));
  put_tree(argv[2], argc > 3 ? path_dir(argv[3]) : ROOT_INO);
  lengths_written(&disc);                 /* as the module's worker would, a second later */

  fclose(f);
  printf("put: %u files and %u directories, %u failed\n", copied_files, copied_dirs, failures);
  return failures == 0 ? 0 : 1;
}
