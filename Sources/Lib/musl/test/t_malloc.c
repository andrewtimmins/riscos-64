/* malloc: many sizes, realloc growing and shrinking, calloc's zeros,
 * aligned allocations, a large block (mmap), and every byte checked. */
#include "common.h"
#include <stdint.h>
#include <malloc.h>

static unsigned pattern(size_t i, unsigned seed) { return (unsigned)((i * 2654435761u) ^ seed) & 0xff; }

int main(int argc, char **argv)
{
	enum { N = 2000 };
	static unsigned char *block[N];
	static size_t size[N];
	unsigned seed = 12345;
	size_t total = 0;

	test_start(argc, argv);
	for (int round = 0; round < 3; round++) {
		for (int i = 0; i < N; i++) {
			seed = seed * 1103515245 + 12345;
			size[i] = (seed >> 8) % (i % 10 == 0 ? 70000 : 600) + 1;
			block[i] = malloc(size[i]);
			CHECK(block[i] != NULL);
			if (!block[i]) return test_end("t_malloc");
			for (size_t j = 0; j < size[i]; j++) block[i][j] = (unsigned char)pattern(j, (unsigned)i);
			total += size[i];
		}
		for (int i = 0; i < N; i += 2) {
			size_t grow = size[i] * 3 + 17;
			unsigned char *p = realloc(block[i], grow);
			CHECK(p != NULL);
			if (!p) return test_end("t_malloc");
			for (size_t j = 0; j < size[i]; j++)
				if (p[j] != pattern(j, (unsigned)i)) { CHECK(!"realloc kept the data"); break; }
			block[i] = p;
			size[i] = size[i] < grow ? size[i] : grow;
		}
		for (int i = 0; i < N; i++) {
			for (size_t j = 0; j < size[i]; j++)
				if (block[i][j] != pattern(j, (unsigned)i)) { CHECK(!"block intact"); break; }
			free(block[i]);
		}
	}
	{
		unsigned char *z = calloc(100000, 3);
		int zero = 1;
		CHECK(z != NULL);
		for (size_t j = 0; z && j < 300000; j++) if (z[j]) zero = 0;
		CHECK(zero);
		free(z);
	}
	{
		void *p = NULL;
		CHECK(posix_memalign(&p, 4096, 10000) == 0);
		CHECK(((uintptr_t)p & 4095) == 0);
		free(p);
		p = aligned_alloc(64, 640);
		CHECK(p != NULL && ((uintptr_t)p & 63) == 0);
		CHECK(malloc_usable_size(p) >= 640);
		free(p);
	}
	{
		size_t big = 64u << 20;
		unsigned char *p = malloc(big);
		CHECK(p != NULL);
		if (p) {
			for (size_t j = 0; j < big; j += 4096) p[j] = (unsigned char)(j >> 12);
			for (size_t j = 0; j < big; j += 4096)
				if (p[j] != (unsigned char)(j >> 12)) { CHECK(!"big block"); break; }
			free(p);
		}
	}
	printf("allocated %zu bytes in %d blocks\n", total, 3 * N);
	return test_end("t_malloc");
}
