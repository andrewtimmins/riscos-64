/* Host stand-in for a program's demand-paged memory, behind h.mmu and
 * h.memcheck's stand-ins: off (every address is there) until a test
 * points host_pages at a model, whose pages are there only once
 * memcheck has brought them in, as the kernel's memcheck pages in what a
 * program has not touched yet (heaptest.c, test_descriptor_at_page_edge).
 * host_pages is defined by the test. */
#ifndef hostpages_h
#define hostpages_h
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HOST_PAGE 4096u
typedef struct {
  uintptr_t base;                 /* page aligned */
  size_t    pages;
  bool      in[16];
} host_pages_t;
extern host_pages_t *host_pages;

/* -1 outside the model, else the page's number. */
static inline long host_page_of(uintptr_t a)
{
  if (a < host_pages->base || a >= host_pages->base + host_pages->pages * HOST_PAGE)
    return -1;
  return (long)((a - host_pages->base) / HOST_PAGE);
}

static inline bool host_pages_present(uintptr_t a, uint64_t n)
{
  if (host_pages == NULL)
    return true;
  for (uintptr_t p = a & ~(uintptr_t)(HOST_PAGE - 1); p < a + n; p += HOST_PAGE)
    if (host_page_of(p) < 0 || !host_pages->in[host_page_of(p)])
      return false;
  return true;
}

static inline bool host_pages_bring_in(uintptr_t a, uint64_t n)
{
  if (host_pages == NULL)
    return true;
  for (uintptr_t p = a & ~(uintptr_t)(HOST_PAGE - 1); p < a + n; p += HOST_PAGE) {
    if (host_page_of(p) < 0)
      return false;
    host_pages->in[host_page_of(p)] = true;
  }
  return true;
}
#endif
