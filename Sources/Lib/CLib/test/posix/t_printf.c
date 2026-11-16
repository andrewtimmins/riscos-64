/* printf's floating point: %f, %e, %g and %a, widths and precisions,
 * rounding, long double, and the integers beside them. */
#include "common.h"
#include <stdint.h>
#include <inttypes.h>

int main(int argc, char **argv)
{
	volatile double v[] = { 0.0, -0.0, 1.0, 0.1, 2.5, 3.14159265358979, 1e100, 1.5e-300, 123456.789,
	                        -987.654321, 0.5, 1.0 / 3.0 };

	test_start(argc, argv);
	for (unsigned i = 0; i < sizeof v / sizeof v[0]; i++)
		printf("%f|%.3f|%e|%.2e|%g|%.10g|%a\n", v[i], v[i], v[i], v[i], v[i], v[i], v[i]);
	printf("[%10.4f][%-10.2f][%+.1f][% .0f][%010.3f]\n", 3.14159, 2.71828, 1.05, 2.5, -1.5);
	printf("rounding %.0f %.0f %.0f %.0f %.1f %.2f\n", 0.5, 1.5, 2.5, 3.5, 0.25, 1.005);
	printf("long double %Lf %.20Lg\n", (long double)1 / 3, (long double)2 / 3);
	printf("%d %i %u %ld %lld %hd %hhu\n", -1, 2147483647, 4294967295u, -9223372036854775807L - 1,
	       9223372036854775807LL, (short)-32768, (unsigned char)255);
	printf("%x %X %o %#x %#o %" PRIx64 "\n", 0xdeadbeefu, 0xcafeu, 0777u, 255u, 8u,
	       UINT64_C(0x0123456789abcdef));
	printf("%s|%10s|%-10s|%.3s|%c%c\n", "musl", "right", "left", "truncate", 'O', 'K');
	printf("%5.1f%%\n", 99.5);
	return test_end("t_printf");
}
