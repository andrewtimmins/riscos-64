/* File change notifications (Doc.Interface.Discs, "Changes made outside
 * FileSwitch"; 13/12/2026): a POSIX program's changes reach FSExtend's
 * subscribers (by FileSwitch's UpCall 3 for changes it did not make) as
 * changed, created, deleted, renamed and info on their RISC OS names;
 * the exact flag hears one object; an inotify watch made from a RISC OS
 * name (inotify_add_watch_riscos) hears each change once, not twice; a
 * RISC OS program's save is heard by both.  Each line of output is one
 * group; a failure prints FAIL with the line. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <stdint.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <time.h>
#include "filenames.h"
#include "inotifyname.h"
#include "swis.h"

#define FSExtend_Subscribe 0x8338A
#define EVENTS_MOST 128

static struct fev {
	char key[16];
	char object[240];
	int contents;
} fev[EVENTS_MOST];
static int fev_count;

static uint32_t u32(const uint8_t *p)
{
	return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint16_t u16(const uint8_t *p)
{
	return (uint16_t)(p[0] | p[1] << 8);
}

/* One "event" list's key and object (Doc.Interface.FSExtensions; KernelLib
 * h.fsx's layout: a 16-byte header, then entries). */
static void one_event(const uint8_t *list, uint32_t size)
{
	struct fev *e;
	uint32_t at = 16;

	if (fev_count == EVENTS_MOST)
		return;
	e = &fev[fev_count++];
	memset(e, 0, sizeof *e);
	while (at + 16 <= size) {
		uint32_t esize = u32(list + at), vlen = u32(list + at + 12);
		uint16_t type = u16(list + at + 4), klen = u16(list + at + 8);
		const char *key = (const char *)list + at + 16;
		const uint8_t *value = list + at + 16 + ((klen + 7u) & ~7u);

		if (esize < 16 || at + esize > size)
			break;
		if (klen == 3 && memcmp(key, "key", 3) == 0)
			snprintf(e->key, sizeof e->key, "%.*s", (int)vlen, (const char *)value);
		else if (klen == 6 && memcmp(key, "object", 6) == 0)
			snprintf(e->object, sizeof e->object, "%.*s", (int)vlen, (const char *)value);
		else if (klen == 8 && memcmp(key, "contents", 8) == 0 && type == 1)
			e->contents = value[0];
		at += esize;
	}
}

/* Everything subscription sub has waiting, added to fev. */
static void take_fsx(long sub)
{
	static uint8_t buffer[16384] __attribute__((aligned(8)));
	long need = sizeof buffer;
	uint32_t size, at = 16;

	if (_swix(FSExtend_Subscribe, _INR(0, 3) | _OUT(3), 2, sub, buffer, sizeof buffer, &need) != NULL ||
	    need > (long)sizeof buffer)
		return;
	size = u32(buffer);
	while (at + 16 <= size) {
		uint32_t esize = u32(buffer + at);
		uint16_t type = u16(buffer + at + 4), klen = u16(buffer + at + 8);

		if (esize < 16)
			break;
		if (type == 9 && klen == 5 && memcmp(buffer + at + 16, "event", 5) == 0)
			one_event(buffer + at + 16 + ((klen + 7u) & ~7u), u32(buffer + at + 12));
		at += esize;
	}
}

static int fsx_has(const char *key, const char *object)
{
	int n = 0;
	for (int i = 0; i < fev_count; i++)
		if (strcmp(fev[i].key, key) == 0 && strcasecmp(fev[i].object, object) == 0)
			n++;
	return n;
}

static void fsx_show(void)
{
	for (int i = 0; i < fev_count; i++)
		printf("  fsx %s %s%s\n", fev[i].key, fev[i].object, fev[i].contents ? " (contents)" : "");
}

static struct got {
	uint32_t mask;
	char name[64];
} got[EVENTS_MOST];
static int got_count;

static void take_inotify(int fd)
{
	static char buffer[8192] __attribute__((aligned(8)));
	ssize_t done, at = 0;

	done = read(fd, buffer, sizeof buffer);
	while (done > 0 && at + (ssize_t)sizeof(struct inotify_event) <= done && got_count < EVENTS_MOST) {
		struct inotify_event *e = (struct inotify_event *)(buffer + at);
		got[got_count].mask = e->mask;
		snprintf(got[got_count++].name, sizeof got[0].name, "%s", e->len ? e->name : "");
		at += sizeof *e + e->len;
	}
}

static int inotify_has(uint32_t mask, const char *name)
{
	int n = 0;
	for (int i = 0; i < got_count; i++)
		if ((got[i].mask & mask) == mask && strcmp(got[i].name, name) == 0)
			n++;
	return n;
}

static void pause_ms(long ms)
{
	struct timespec t = { ms / 1000, (ms % 1000) * 1000000L };
	nanosleep(&t, NULL);
}

int main(int argc, char **argv)
{
	char dir[600], posix_a[700], posix_b[700], posix_sub[700], posix_c[700];
	char riscos[600], r_a[700], r_b[700], r_sub[700], r_c[700], leaf[64];
	long sub = 0, exact = 0, word = 0;
	int fd, wd, f;

	test_start(argc, argv);
	snprintf(dir, sizeof dir, "%s/fschg", test_dir);
	mkdir(dir, 0755);
	snprintf(posix_a, sizeof posix_a, "%s/a.txt", dir);
	snprintf(posix_b, sizeof posix_b, "%s/b.txt", dir);
	snprintf(posix_sub, sizeof posix_sub, "%s/sub", dir);
	snprintf(posix_c, sizeof posix_c, "%s/c.txt", dir);
	unlink(posix_a); unlink(posix_b); unlink(posix_c); rmdir(posix_sub);
	CHECK(filename_to_riscos(dir, riscos, sizeof riscos, NULL) == 0);
	snprintf(r_a, sizeof r_a, "%s.a/txt", riscos);
	snprintf(r_b, sizeof r_b, "%s.b/txt", riscos);
	snprintf(r_sub, sizeof r_sub, "%s.sub", riscos);
	snprintf(r_c, sizeof r_c, "%s.c/txt", riscos);

	/* A subscription on the directory and everything in it, and one on
	 * b/txt alone (bit 1, exact); an inotify watch by the RISC OS name. */
	CHECK(_swix(FSExtend_Subscribe, _INR(0, 3) | _OUTR(0, 1), 0, 0, riscos, 0, &sub, &word) == NULL);
	CHECK(_swix(FSExtend_Subscribe, _INR(0, 3) | _OUT(0), 0, 2, r_b, 0, &exact) == NULL);
	fd = inotify_init1(IN_NONBLOCK);
	CHECK(fd >= 0);
	wd = inotify_add_watch_riscos(fd, riscos, IN_ALL_EVENTS);
	CHECK(wd >= 0);
	CHECK(inotify_leaf_riscos("notes.txt", leaf, sizeof leaf) == 0 && strcmp(leaf, "notes/txt") == 0);
	printf("subscribed: %s\n", failures ? "FAILED" : "ok");

	/* A POSIX program's changes. */
	f = open(posix_a, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	CHECK(f >= 0 && write(f, "hello\n", 6) == 6);
	close(f);
	CHECK(mkdir(posix_sub, 0755) == 0);
	CHECK(rename(posix_a, posix_b) == 0);
	CHECK(chmod(posix_b, 0600) == 0);
	CHECK(unlink(posix_b) == 0);
	CHECK(rmdir(posix_sub) == 0);
	/* A RISC OS program's save, through FileSwitch. */
	CHECK(_swix(OS_File, _INR(0, 2) | _INR(4, 5), 10, r_c, 0xFFF, "data", "data" + 4) == NULL);
	for (int i = 0; i < 20; i++) {         /* FileSwitch's worker tells them a little later */
		pause_ms(100);
		take_fsx(sub);
	}
	take_inotify(fd);

	{
		int before = failures;
		CHECK(fsx_has("created", r_a) >= 1);
		CHECK(fsx_has("changed", r_a) >= 1);
		CHECK(fsx_has("created", r_sub) >= 1);
		CHECK(fsx_has("renamed", r_a) >= 1);
		CHECK(fsx_has("renamed", r_b) >= 1);
		CHECK(fsx_has("info", r_b) >= 1);
		CHECK(fsx_has("deleted", r_b) >= 1);
		CHECK(fsx_has("deleted", r_sub) >= 1);
		CHECK(fsx_has("changed", r_c) >= 1);
		printf("FSExtend hears a POSIX program: %s\n", failures != before ? "FAILED" : "ok");
		if (failures != before)
			fsx_show();
	}
	{
		int before = failures, n = fev_count;
		fev_count = 0;
		take_fsx(exact);
		CHECK(fsx_has("renamed", r_b) == 1);
		CHECK(fsx_has("info", r_b) == 1);
		CHECK(fsx_has("deleted", r_b) == 1);
		CHECK(fsx_has("created", r_sub) == 0 && fsx_has("changed", r_c) == 0);
		printf("exact: %s\n", failures != before ? "FAILED" : "ok");
		if (failures != before)
			fsx_show();
		fev_count = n;
	}
	{
		int before = failures;
		CHECK(inotify_has(IN_CREATE, "a.txt") == 1);
		CHECK(inotify_has(IN_CLOSE_WRITE, "a.txt") == 1);
		CHECK(inotify_has(IN_CREATE | IN_ISDIR, "sub") == 1);
		CHECK(inotify_has(IN_MOVED_FROM, "a.txt") == 1);
		CHECK(inotify_has(IN_MOVED_TO, "b.txt") == 1);
		/* chmod's, once; the unlink gives its own for the count of links,
		 * as Linux's does, after IN_DELETE. */
		{
			int attrib = 0;
			for (int i = 0; i < got_count && !((got[i].mask & IN_DELETE) && strcmp(got[i].name, "b.txt") == 0); i++)
				if ((got[i].mask & IN_ATTRIB) && strcmp(got[i].name, "b.txt") == 0)
					attrib++;
			CHECK(attrib == 1);
		}
		CHECK(inotify_has(IN_DELETE, "b.txt") == 1);
		CHECK(inotify_has(IN_DELETE | IN_ISDIR, "sub") == 1);
		CHECK(inotify_has(IN_CREATE, "c.txt") == 1);
		CHECK(inotify_has(IN_Q_OVERFLOW, "") == 0);
		printf("inotify hears each once: %s\n", failures != before ? "FAILED" : "ok");
		if (failures != before)
			for (int i = 0; i < got_count; i++)
				printf("  inotify %#x %s\n", got[i].mask, got[i].name);
	}
	CHECK(_swix(FSExtend_Subscribe, _INR(0, 1), 1, sub) == NULL);
	CHECK(_swix(FSExtend_Subscribe, _INR(0, 1), 1, exact) == NULL);
	close(fd);
	unlink(posix_c);
	rmdir(dir);
	return test_end("t_fschange");
}
