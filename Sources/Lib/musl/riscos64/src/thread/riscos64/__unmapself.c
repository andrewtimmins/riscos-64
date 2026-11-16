/* A detached thread freeing its own stack and ending: the word to clear
 * is read here, while the stack is still there, and __riscos_unmap_end
 * does the rest with registers alone. */

#include "pthread_impl.h"
#include "../../riscos/riscos.h"

void __unmapself(void *base, size_t size)
{
	__riscos_unmap_end(base, size, *__riscos_cleartid(), 0);
}
