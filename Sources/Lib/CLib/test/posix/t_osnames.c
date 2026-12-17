/* RISC OS names given to the C library's file calls (riscos64/syscalls/src/
 * riscos/sys_names.c, __riscos_os_name): fopen, freopen, rename, remove,
 * opendir, stat and mkdir with a path variable ("TOSNames:a/txt") and a
 * system variable ("<TOSNames$Dir>.a/txt"), as 5.30's SharedCLibrary took
 * any RISC OS name; and POSIX names that look a little like them ("pos:ix"
 * in the current directory, "./x:y") left as they are.  The variables
 * name the test's directory beside its output.  Anything left by an
 * earlier run is removed first, so it can run again. */
#include "common.h"
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include "filenames.h"
#include "filetypes.h"
#include "swis.h"

static char dir[600];

static const char *in(const char *leaf)
{
	static char name[2][700];
	static int which;
	which ^= 1;
	snprintf(name[which], sizeof name[which], "%s/%s", dir, leaf);
	return name[which];
}

static int there(const char *leaf)
{
	struct stat st;
	return stat(in(leaf), &st) == 0;
}

static int listed(const char *riscos, const char *leaf)
{
	DIR *d = opendir(riscos);
	struct dirent *e;
	int found = 0;
	if (d == NULL) return 0;
	while ((e = readdir(d)) != NULL)
		if (strcmp(e->d_name, leaf) == 0) found = 1;
	closedir(d);
	return found;
}

static void set(const char *variable, const char *value)
{
	(void)_swix(OS_SetVarVal, _INR(0, 4), variable, value, (long)strlen(value), 0L, 0L);
}

static void unset(const char *variable)
{
	(void)_swix(OS_SetVarVal, _INR(0, 4), variable, "", -1L, 0L, 0L);
}

static void clear(void)
{
	static const char *const leaves[] = { "a.txt", "b.txt", "c", "pos:ix", "x:y", "sub/f" };
	for (size_t i = 0; i < sizeof leaves / sizeof leaves[0]; i++) unlink(in(leaves[i]));
	rmdir(in("sub"));
	rmdir(dir);
}

int main(int argc, char **argv)
{
	char riscos[1024], value[1100], line[64];
	struct stat st;
	FILE *f;
	int type = -1;

	test_start(argc, argv);
	snprintf(dir, sizeof dir, "%s/t_osnames.d", test_dir);
	clear();
	CHECK(mkdir(dir, 0755) == 0);
	CHECK(filename_to_riscos(dir, riscos, sizeof riscos, NULL) == 0);
	snprintf(value, sizeof value, "%s.", riscos);
	set("TOSNames$Path", value);
	set("TOSNames$Dir", riscos);

	/* fopen through a path variable: the file is the directory's. */
	f = fopen("TOSNames:a/txt", "w");
	CHECK(f != NULL);
	if (f != NULL) {
		CHECK(fputs("through Path\n", f) >= 0);
		CHECK(fclose(f) == 0);
	}
	CHECK(there("a.txt"));
	printf("fopen TOSNames:a/txt: %s\n", there("a.txt") ? "made a.txt" : "not made");

	/* And through a system variable, read back. */
	f = fopen("<TOSNames$Dir>.a/txt", "r");
	CHECK(f != NULL);
	line[0] = 0;
	if (f != NULL) {
		CHECK(fgets(line, sizeof line, f) != NULL);
		/* freopen with a RISC OS name too. */
		f = freopen("TOSNames:a/txt", "r", f);
		CHECK(f != NULL);
		if (f != NULL) {
			char again[64] = "";
			CHECK(fgets(again, sizeof again, f) != NULL && strcmp(again, line) == 0);
			fclose(f);
		}
	}
	CHECK(strcmp(line, "through Path\n") == 0);
	printf("fopen <TOSNames$Dir>.a/txt: %s", line);

	/* stat, rename, opendir and remove. */
	CHECK(stat("TOSNames:a/txt", &st) == 0 && st.st_size == 13);
	CHECK(rename("TOSNames:a/txt", "<TOSNames$Dir>.b/txt") == 0);
	CHECK(!there("a.txt") && there("b.txt"));
	CHECK(listed("<TOSNames$Dir>", "b.txt") && listed("TOSNames:", "b.txt"));
	printf("rename to <TOSNames$Dir>.b/txt: %s\n", there("b.txt") ? "listed" : "missing");
	CHECK(mkdir("TOSNames:sub", 0755) == 0);
	f = fopen("TOSNames:sub.f", "w");
	CHECK(f != NULL);
	if (f != NULL) fclose(f);
	CHECK(there("sub/f"));
	CHECK(remove("TOSNames:sub.f") == 0 && remove("<TOSNames$Dir>.sub") == 0);
	CHECK(remove("TOSNames:b/txt") == 0);
	CHECK(!there("b.txt") && !there("sub"));
	printf("mkdir and remove: %s\n", !there("b.txt") && !there("sub") ? "gone" : "still there");

	/* A file type by the name, as for a POSIX name (t_typed). */
	f = fopen("TOSNames:c,ffb", "w");
	CHECK(f != NULL);
	if (f != NULL) fclose(f);
	CHECK(there("c") && filetype_read(in("c"), &type) == 0 && type == 0xFFB);
	printf("fopen TOSNames:c,ffb: type &%03X\n", type);

	/* POSIX names with a ':' in them are still POSIX names. */
	CHECK(chdir(dir) == 0);
	f = fopen("pos:ix", "w");
	CHECK(f != NULL);
	if (f != NULL) fclose(f);
	CHECK(there("pos:ix") && listed(dir, "pos:ix"));
	f = fopen("./x:y", "w");
	CHECK(f != NULL);
	if (f != NULL) fclose(f);
	CHECK(there("x:y") && stat("x:y", &st) == 0);
	CHECK(remove("pos:ix") == 0 && remove("x:y") == 0);
	printf("POSIX pos:ix and x:y: kept as they are\n");

	CHECK(chdir(test_dir) == 0);
	unset("TOSNames$Path");
	unset("TOSNames$Dir");
	clear();
	return test_end("t_osnames");
}
