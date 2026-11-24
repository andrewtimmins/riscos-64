/* dirent: a directory made, files made in it, listed with readdir (and
 * scandir), rewound, described with stat, removed. */
#include "common.h"
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>

static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

int main(int argc, char **argv)
{
	char dir[600], name[700];
	const char *files[] = { "alpha", "beta", "gamma", "delta", "epsilon" };
	char *seen[16];
	int n = 0, again = 0;
	DIR *d;
	struct dirent *e;
	struct stat st;

	test_start(argc, argv);
	snprintf(dir, sizeof dir, "%s/dirtest", test_dir);
	CHECK(mkdir(dir, 0755) == 0 || errno == EEXIST);
	CHECK(stat(dir, &st) == 0 && S_ISDIR(st.st_mode));
	for (unsigned i = 0; i < 5; i++) {
		FILE *f;
		snprintf(name, sizeof name, "%s/%s", dir, files[i]);
		f = fopen(name, "w");
		CHECK(f != NULL);
		if (f) { fprintf(f, "%*s", (int)(i + 1) * 10, "x"); fclose(f); }
	}
	CHECK(mkdir(name, 0755) == -1 && errno == EEXIST);
	d = opendir(dir);
	CHECK(d != NULL);
	if (!d) return test_end("t_dirent");
	while ((e = readdir(d)) != NULL && n < 16) {
		CHECK(e->d_type == DT_REG);
		seen[n++] = strdup(e->d_name);
	}
	rewinddir(d);
	while (readdir(d) != NULL) again++;
	CHECK(closedir(d) == 0);
	qsort(seen, (size_t)n, sizeof seen[0], by_name);
	printf("%d entries, %d after rewinddir:", n, again);
	for (int i = 0; i < n; i++) {
		snprintf(name, sizeof name, "%s/%s", dir, seen[i]);
		CHECK(stat(name, &st) == 0);
		printf(" %s(%ld)", seen[i], (long)st.st_size);
		free(seen[i]);
	}
	printf("\n");
	{
		struct dirent **list;
		int m = scandir(dir, &list, NULL, alphasort);
		printf("scandir %d first %s\n", m, m > 0 ? list[0]->d_name : "-");
		for (int i = 0; i < m; i++) free(list[i]);
		if (m >= 0) free(list);
	}
	for (unsigned i = 0; i < 5; i++) {
		snprintf(name, sizeof name, "%s/%s", dir, files[i]);
		CHECK(unlink(name) == 0);
	}
	CHECK(rmdir(dir) == 0);
	CHECK(opendir(dir) == NULL && errno == ENOENT);
	{
		/* /dev is listed (libdrm and Firefox look through it for the GPU). */
		DIR *dev = opendir("/dev");
		int null_seen = 0;
		CHECK(dev != NULL);
		if (dev != NULL) {
			while ((e = readdir(dev)) != NULL)
				if (strcmp(e->d_name, "null") == 0) null_seen = e->d_type == DT_CHR;
			CHECK(closedir(dev) == 0);
		}
		CHECK(null_seen);
	}
	return test_end("t_dirent");
}
