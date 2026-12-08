/* A file's pages mapped across fork: the pages a task has mapped from a
 * file stay the file's while it has them, however many children it
 * forked that have since ended, unmapped them or written to their own
 * copies.  The page cache counts who has each page mapped, and a fork
 * gave the child the pages without the counts (until 08/12/2026), so
 * each child's end took one of its parent's: the cache then took the
 * pages for nobody's and gave them back when it next let go of what was
 * unused, with the parent still reading them (on the Pinebook Pro, the C
 * library's code under every running program).
 *
 * The cache is made to let go of the file's unused pages without any
 * shortage of memory: the file is on the kept list (a read-only mapping
 * puts it there), a byte is added to it, and mapping it again finds its
 * size is not what was kept, which lets go of every page nothing holds
 * (Kernel c.progimage, progimage_keep).  Memory is then taken and filled,
 * which is where a page wrongly let go turns up again. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define PAGE   4096u
#define PAGES  256u                     /* 1 MB */
#define WORDS  (PAGE / 4u)
#define FILL   (8u * 1024u * 1024u)     /* taken afterwards */
#define MARK   0xDEADC0DEu

static uint32_t word_of(unsigned page, unsigned word)
{
	return (page + 1u) * 0x01000193u ^ word * 0x9E3779B1u;
}

static int make_file(const char *name)
{
	static uint32_t buffer[WORDS];
	int fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0644);

	if (fd < 0) return -1;
	for (unsigned p = 0; p < PAGES; p++) {
		for (unsigned w = 0; w < WORDS; w++) buffer[w] = word_of(p, w);
		if (write(fd, buffer, PAGE) != (ssize_t)PAGE) { close(fd); return -1; }
	}
	return fd;
}

/* How many of the mapping's pages are not the file's. */
static unsigned wrong(const uint32_t *map)
{
	unsigned bad = 0;

	for (unsigned p = 0; p < PAGES; p++)
		for (unsigned w = 0; w < WORDS; w++)
			if (map[p * WORDS + w] != word_of(p, w)) { bad++; break; }
	return bad;
}

/* The cache made to let go of what nothing holds of the file, and the
 * memory it gave back taken and written. */
static void *let_go_and_fill(int fd, const char *name)
{
	void *again, *fill;

	(void)name;
	if (lseek(fd, 0, SEEK_END) < 0 || write(fd, "x", 1) != 1) return NULL;
	fsync(fd);
	again = mmap(NULL, PAGE, PROT_READ, MAP_PRIVATE, fd, 0);
	if (again == MAP_FAILED) return NULL;
	munmap(again, PAGE);
	fill = mmap(NULL, FILL, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (fill == MAP_FAILED) return NULL;
	for (unsigned i = 0; i < FILL / 4u; i++) ((uint32_t *)fill)[i] = MARK;
	return fill;
}

enum { ENDS, UNMAPS, WRITES, EXECS, KINDS };
static const char *const kind_name[KINDS] = {
	"ended", "unmapped it and ended", "wrote to every page and ended",
	"became another program"
};

static void one(int kind, unsigned children)
{
	char name[700];
	uint32_t *map;
	void *fill;
	unsigned bad, child_bad = 0;
	int fd, prot = PROT_READ | (kind == WRITES ? PROT_WRITE : 0);

	snprintf(name, sizeof name, "%s/mapfork%d.tmp", test_dir, kind);
	fd = make_file(name);
	CHECK(fd >= 0);
	if (fd < 0) return;
	/* On the kept list, by a read-only mapping (the one written through
	 * is not kept for it). */
	map = mmap(NULL, PAGE, PROT_READ, MAP_PRIVATE, fd, 0);
	CHECK(map != MAP_FAILED);
	munmap(map, PAGE);
	map = mmap(NULL, PAGES * PAGE, prot, MAP_PRIVATE, fd, 0);
	CHECK(map != MAP_FAILED);
	if (map == MAP_FAILED) { close(fd); unlink(name); return; }
	CHECK(wrong(map) == 0);             /* every page touched: mapped, and counted */

	for (unsigned i = 0; i < children; i++) {
		int status = -1;
		pid_t pid = fork();

		CHECK(pid >= 0);
		if (pid == 0) {
			unsigned seen = wrong(map);
			if (kind == UNMAPS)
				munmap(map, PAGES * PAGE);
			else if (kind == WRITES) {
				for (unsigned p = 0; p < PAGES; p++) map[p * WORDS] ^= 0xFFFFFFFFu;
				for (unsigned p = 0; p < PAGES; p++)
					if (map[p * WORDS] != (word_of(p, 0) ^ 0xFFFFFFFFu)) seen++;
			} else if (kind == EXECS) {
				if (seen == 0) execl("/bin/true", "true", (char *)NULL);
				_exit(seen == 0 ? 100 : 1);   /* no /bin/true: ending does as well */
			}
			_exit(seen == 0 ? 0 : 1);
		}
		if (pid > 0) {
			CHECK(waitpid(pid, &status, 0) == pid);
			if (!WIFEXITED(status) || (WEXITSTATUS(status) != 0 && WEXITSTATUS(status) != 100))
				child_bad++;
		}
	}
	CHECK(child_bad == 0);

	fill = let_go_and_fill(fd, name);
	CHECK(fill != NULL);
	bad = wrong(map);
	CHECK(bad == 0);
	if (bad != 0) {
		unsigned ours = 0;
		for (unsigned p = 0; p < PAGES; p++)
			if (map[p * WORDS] == MARK) ours++;
		printf("%u of %u pages are no longer the file's (%u hold what this program "
		       "wrote to other memory since)\n", bad, PAGES, ours);
	}
	printf("%u children that %s: %s\n", children, kind_name[kind],
	       bad == 0 && child_bad == 0 ? "the parent's pages are still the file's"
	                                  : "WRONG");
	if (fill != NULL) munmap(fill, FILL);
	munmap(map, PAGES * PAGE);
	close(fd);
	unlink(name);
}

int main(int argc, char **argv)
{
	test_start(argc, argv);
	one(ENDS, 0);                       /* the control: nothing forked */
	one(ENDS, 1);
	one(ENDS, 3);
	one(UNMAPS, 2);
	one(WRITES, 2);
	one(EXECS, 2);
	return test_end("t_mapfork");
}
