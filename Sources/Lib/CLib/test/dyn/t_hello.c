/* t_hello: the smallest dynamic program (Doc.Plans.UnixEnv 1, step L1):
 * linked with riscos64-dynamic.specs against libc.so, so the kernel starts
 * it in /lib/ld-musl-aarch64.so.1, which relocates it and binds printf. */
#include "../posix/common.h"

int main(int argc, char **argv)
{
	test_start(argc, argv);
	printf("hello from a dynamically linked program\n");
	return test_end("t_hello");
}
