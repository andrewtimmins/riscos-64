/* stdio: formatted output, a file written, read back, seeked and
 * renamed, line input, scanf, ungetc, and buffering. */
#include "common.h"
#include <errno.h>
#include <sys/stat.h>

int main(int argc, char **argv)
{
	char name[600], other[600], line[128];
	FILE *f;
	int a = 0, b = 0;
	struct stat st;

	test_start(argc, argv);
	printf("hello from musl %d %s %c %5.2f|%-4d|%04x|%lu\n", 42, "str", 'c', 3.14159, 7, 255,
	       (unsigned long)sizeof(long));
	snprintf(name, sizeof name, "%s/stdio_a", test_dir);
	snprintf(other, sizeof other, "%s/stdio_b", test_dir);
	remove(name);
	remove(other);
	f = fopen(name, "w");
	CHECK(f != NULL);
	if (!f) return test_end("t_stdio");
	for (int i = 0; i < 100; i++) fprintf(f, "line %d of %d\n", i, 100);
	CHECK(ftell(f) > 0);
	CHECK(fclose(f) == 0);
	CHECK(stat(name, &st) == 0);
	printf("size %ld\n", (long)st.st_size);
	CHECK(rename(name, other) == 0);
	CHECK(stat(name, &st) != 0 && errno == ENOENT);
	f = fopen(other, "r+");
	CHECK(f != NULL);
	if (!f) return test_end("t_stdio");
	CHECK(fgets(line, sizeof line, f) != NULL);
	printf("first: %s", line);
	CHECK(fseek(f, -15, SEEK_END) == 0);
	CHECK(fgets(line, sizeof line, f) != NULL);
	printf("last: %s", line);
	rewind(f);
	CHECK(fscanf(f, "line %d of %d", &a, &b) == 2);
	printf("scanned %d %d\n", a, b);
	CHECK(ungetc('Z', f) == 'Z');
	CHECK(fgetc(f) == 'Z');
	CHECK(fseek(f, 0, SEEK_SET) == 0);
	CHECK(fputs("LINE", f) >= 0);
	CHECK(fflush(f) == 0);
	rewind(f);
	CHECK(fgets(line, sizeof line, f) != NULL);
	printf("changed: %s", line);
	CHECK(fclose(f) == 0);
	CHECK(remove(other) == 0);
	CHECK(fopen(other, "r") == NULL && errno == ENOENT);
	f = fopen(other, "wx");
	CHECK(f != NULL);
	if (f) fclose(f);
	CHECK(fopen(other, "wx") == NULL && errno == EEXIST);
	remove(other);
	{
		char buffer[64];
		int n = sprintf(buffer, "%s-%d-%x", "abc", -5, 0xbeef);
		printf("sprintf %d %s\n", n, buffer);
	}
	return test_end("t_stdio");
}
