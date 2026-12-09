/* ".." and a walk up by device and inode, which is how glibc's getcwd
 * (and bash's, without PWD) finds the name of the current directory when
 * it has to: stat ".", read ".." for the entry with that device and
 * inode, repeat a level higher until "/".  A disc's name is
 * /FSNAME/DiscName/..., so the disc's root's ".." must be /FSNAME, which
 * lists the discs, and /FSNAME's is "/", which lists FSNAME; and every
 * number must agree: stat of a path, fstat of the open directory, and
 * the d_ino readdir gives in the directory above (09/12/2026: ".." of a
 * disc's root was "/" and d_ino was the entry's position, so bash
 * said "getcwd: cannot access parent directories"). */
#include "common.h"
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <sys/stat.h>

static int same_object(const struct stat *a, const struct stat *b)
{
	return a->st_dev == b->st_dev && a->st_ino == b->st_ino;
}

/* The name of the current directory, found as getcwd's fallback finds it.
 * Returns 0 and fills out with the path, or -1 and says where it stopped. */
static int walk_up(char *out, size_t size)
{
	static char names[64][NAME_MAX + 1];
	char up[PATH_MAX], entry[PATH_MAX];
	struct stat here, parent, root, child;
	int depth = 0;

	if (stat("/", &root) != 0) { printf("stat / failed, errno %d\n", errno); return -1; }
	snprintf(up, sizeof up, ".");
	for (;;) {
		DIR *d;
		struct dirent *e;
		int found = 0;

		if (stat(up, &here) != 0) { printf("stat %s failed, errno %d\n", up, errno); return -1; }
		if (same_object(&here, &root)) break;
		if (depth >= 64) { printf("no end to the walk\n"); return -1; }
		snprintf(up + strlen(up), sizeof up - strlen(up), "/..");
		if (up[0] == '.' && up[1] == '/') memmove(up, up + 2, strlen(up + 2) + 1);
		if (stat(up, &parent) != 0) { printf("stat %s failed, errno %d\n", up, errno); return -1; }
		if (same_object(&here, &parent)) {
			printf("%s is its own parent but not /\n", up);
			return -1;
		}
		if ((d = opendir(up)) == NULL) { printf("opendir %s failed, errno %d\n", up, errno); return -1; }
		while ((e = readdir(d)) != NULL) {
			if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
			snprintf(entry, sizeof entry, "%s/%s", up, e->d_name);
			if (lstat(entry, &child) != 0) continue;
			if (!same_object(&child, &here)) continue;
			/* The listing's number is the object's own. */
			if (e->d_ino != here.st_ino) {
				printf("%s: d_ino %llu but stat says %llu\n", entry,
				       (unsigned long long)e->d_ino, (unsigned long long)here.st_ino);
				failures++;
			}
			snprintf(names[depth], sizeof names[depth], "%s", e->d_name);
			found = 1;
			break;
		}
		closedir(d);
		if (!found) { printf("%s lists nothing that is %s\n", up, depth ? "the level below" : "."); return -1; }
		depth++;
		/* up is now the parent: the next level starts there. */
	}
	out[0] = '\0';
	if (depth == 0) snprintf(out, size, "/");
	for (int i = depth - 1; i >= 0; i--)
		snprintf(out + strlen(out), size - strlen(out), "/%s", names[i]);
	return 0;
}

/* chdir to where, walk up, and check the walk names it as getcwd does. */
static void walk_from(const char *where, int real_differs)
{
	char cwd[PATH_MAX], walked[PATH_MAX];

	if (chdir(where) != 0) {
		printf("chdir %s failed, errno %d\n", where, errno);
		CHECK(0);
		return;
	}
	if (getcwd(cwd, sizeof cwd) == NULL) { printf("getcwd failed\n"); CHECK(0); return; }
	if (walk_up(walked, sizeof walked) != 0) {
		printf("walk from %s failed\n", where);
		CHECK(0);
		return;
	}
	if (strcmp(walked, cwd) != 0) {
		printf("walk from %s: %s, getcwd %s\n", where, walked, cwd);
		CHECK(0);
		return;
	}
	if (real_differs && !strcmp(cwd, where)) {
		printf("%s: getcwd gave the alias, not the real path\n", where);
		CHECK(0);
		return;
	}
	if (real_differs)
		printf("walk from %s reaches / by the real path\n", where);
	else
		printf("walk from %s reaches / as %s\n", where, cwd);
}

/* The made-up directories above a disc: "/FS" lists the discs. */
static void fs_directory(const char *fs, const char *disc)
{
	char path[PATH_MAX];
	struct stat fsdir, root, up, again;
	struct dirent *e;
	DIR *d;
	int fd, listed = 0, in_root = 0;

	snprintf(path, sizeof path, "/%s", fs);
	CHECK(stat(path, &fsdir) == 0 && S_ISDIR(fsdir.st_mode));
	snprintf(path, sizeof path, "/%s/%s", fs, disc);
	CHECK(stat(path, &root) == 0 && S_ISDIR(root.st_mode));
	/* ".." of the disc's root is the filing system's directory. */
	snprintf(path, sizeof path, "/%s/%s/..", fs, disc);
	CHECK(stat(path, &up) == 0 && same_object(&up, &fsdir));
	/* and its ".." is "/". */
	snprintf(path, sizeof path, "/%s/..", fs);
	CHECK(stat(path, &up) == 0);
	CHECK(stat("/", &again) == 0 && same_object(&up, &again));
	/* fstat of the open directory is stat of its name. */
	snprintf(path, sizeof path, "/%s/%s", fs, disc);
	fd = open(path, O_RDONLY | O_DIRECTORY);
	CHECK(fd >= 0);
	if (fd >= 0) {
		CHECK(fstat(fd, &again) == 0 && same_object(&again, &root));
		close(fd);
	}
	snprintf(path, sizeof path, "/%s", fs);
	fd = open(path, O_RDONLY | O_DIRECTORY);
	CHECK(fd >= 0);
	if (fd >= 0) {
		CHECK(fstat(fd, &again) == 0 && same_object(&again, &fsdir));
		close(fd);
	}
	/* /FS lists the disc with the root's number, and "/" lists /FS with its. */
	if ((d = opendir(path)) != NULL) {
		while ((e = readdir(d)) != NULL)
			if (!strcmp(e->d_name, disc)) {
				listed = 1;
				CHECK(e->d_ino == root.st_ino);
			}
		closedir(d);
	}
	CHECK(listed);
	if ((d = opendir("/")) != NULL) {
		while ((e = readdir(d)) != NULL)
			if (!strcmp(e->d_name, fs)) {
				in_root = 1;
				CHECK(e->d_ino == fsdir.st_ino);
			}
		closedir(d);
	}
	CHECK(in_root);
	printf("/%s lists %s, with the numbers stat gives; .. goes disc, /%s, /\n", fs, disc, fs);
}

int main(int argc, char **argv)
{
	char cwd[PATH_MAX], walked[PATH_MAX];
	struct stat st;
	int deep = 0;

	test_start(argc, argv);

	fs_directory("RAM", "RamDisc0");
	if (stat("/ADFS/HardDisc", &st) == 0)
		fs_directory("ADFS", "HardDisc");

	/* A directory several levels down, and the disc's root. */
	(void)rmdir("/RAM/RamDisc0/dd/ee/ff");
	(void)rmdir("/RAM/RamDisc0/dd/ee");
	(void)rmdir("/RAM/RamDisc0/dd");
	CHECK(mkdir("/RAM/RamDisc0/dd", 0755) == 0);
	CHECK(mkdir("/RAM/RamDisc0/dd/ee", 0755) == 0);
	CHECK(mkdir("/RAM/RamDisc0/dd/ee/ff", 0755) == 0);
	deep = 1;
	walk_from("/RAM/RamDisc0/dd/ee/ff", 0);
	walk_from("/RAM/RamDisc0", 0);
	walk_from("/RAM", 0);

	/* A relative chdir and ".." climbed from the disc's root. */
	CHECK(chdir("/RAM/RamDisc0/dd") == 0);
	CHECK(chdir("../..") == 0);
	CHECK(getcwd(cwd, sizeof cwd) != NULL && strcmp(cwd, "/RAM") == 0);
	CHECK(chdir("..") == 0);
	CHECK(getcwd(cwd, sizeof cwd) != NULL && strcmp(cwd, "/") == 0);
	CHECK(chdir("/RAM/RamDisc0/dd/ee/ff/../../..") == 0);
	CHECK(getcwd(cwd, sizeof cwd) != NULL && strcmp(cwd, "/RAM/RamDisc0") == 0);
	printf("chdir with .. above a disc's root goes to /FS, then /\n");

	/* The board's disc: a deep path, its root, and the aliases. */
	if (stat("/ADFS/HardDisc/!Boot/Resources", &st) == 0)
		walk_from("/ADFS/HardDisc/!Boot/Resources", 0);
	if (stat("/ADFS/HardDisc", &st) == 0)
		walk_from("/ADFS/HardDisc", 0);
	if (stat("/usr", &st) == 0)
		walk_from("/usr", 1);
	if (stat("/home", &st) == 0)
		walk_from("/home", 1);
	if (stat("/ADFS/!Boot", &st) == 0) {
		/* A name in the filing system's first disc, as it always was. */
		walk_from("/ADFS/!Boot", 1);
	}
	CHECK(chdir("/") == 0);
	CHECK(walk_up(walked, sizeof walked) == 0 && strcmp(walked, "/") == 0);

	if (deep) {
		CHECK(rmdir("/RAM/RamDisc0/dd/ee/ff") == 0);
		CHECK(rmdir("/RAM/RamDisc0/dd/ee") == 0);
		CHECK(rmdir("/RAM/RamDisc0/dd") == 0);
	}
	return test_end("t_dotdot");
}
