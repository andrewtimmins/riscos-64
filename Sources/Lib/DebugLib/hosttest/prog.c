/* prog.c: the program the host tests debug (hosttest/test.c): a
 * structure, an array, a pointer, recursion, a global to watch, and a
 * fault on request.  Line numbers matter to the tests: they find lines
 * by the markers in comments, not by number. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  int x0, y0, x1, y1;
} box_t;

enum colour { RED, GREEN = 5, BLUE };

struct shape {
  char        name[16];
  box_t       box;
  enum colour colour;
  unsigned    visible : 1;
  unsigned    depth : 7;
  double      scale;
  struct shape *next;
};

int         counter;                    /* watched */
static int  table[8] = { 1, 2, 3, 5, 8, 13, 21, 34 };
const char *greeting = "hello";

static int area(const box_t *b)
{
  int w = b->x1 - b->x0;                /* MARK area-first */
  int h = b->y1 - b->y0;
  return w * h;                         /* MARK area-return */
}

static int factorial(int n)
{
  if (n <= 1)                           /* MARK fact-test */
    return 1;
  return n * factorial(n - 1);
}

static void bump(void)
{
  counter += 3;                         /* MARK bump */
}

static int crash(struct shape *s)
{
  return s->next->box.x0;               /* MARK crash */
}

int main(int argc, char **argv)
{
  struct shape  first, second;
  struct shape *p = &first;
  int           total = 0;

  memset(&first, 0, sizeof first);
  memset(&second, 0, sizeof second);
  strcpy(first.name, "first");
  first.box.x0 = 10;
  first.box.y0 = 20;
  first.box.x1 = 110;
  first.box.y1 = 70;
  first.colour = GREEN;
  first.visible = 1;
  first.depth = 42;
  first.scale = 1.5;
  first.next = &second;
  strcpy(second.name, "second");
  second.colour = BLUE;
  total = area(&p->box);                /* MARK call-area */
  total += factorial(5);                /* MARK call-fact */
  total += table[3];
  bump();                               /* MARK call-bump */
  printf("total %d counter %d %s\n", total, counter, greeting);
  if (argc > 1 && strcmp(argv[1], "crash") == 0) {
    first.next = NULL;
    total += crash(&first);             /* MARK call-crash */
  }
  return total & 0x7F;                  /* MARK end */
}
