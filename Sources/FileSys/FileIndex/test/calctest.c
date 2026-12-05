/* calctest: c.calc on the host (gmake test). */
#include <stdio.h>
#include <string.h>

#include "calc.h"

static int failed, checks;

static void want(const char *words, const char *answer)
{
  char shown[200], got[200];
  bool ok = calc_evaluate(words, shown, sizeof shown, got, sizeof got);

  checks++;
  if (answer == NULL ? ok : (!ok || strcmp(got, answer) != 0)) {
    failed++;
    printf("FAIL '%s': got %s'%s', want '%s'\n", words, ok ? "" : "(none) ", ok ? got : "",
           answer != NULL ? answer : "(none)");
  }
}

int main(void)
{
  want("12*7", "84");
  want("12 x 7", "84");
  want("12\xD7" "7", "84");
  want("2+3*4", "14");
  want("(2+3)*4", "20");
  want("2^10", "1,024");
  want("15% of 80", "12");
  want("1,000 * 3", "3,000");
  want("10/4", "2.5");
  want("1/3", "0.333333333333");
  want("sqrt(2)", "1.41421356237");
  want("-5+2", "-3");
  want("=2+2", "4");
  want("1/0", NULL);
  want("42", NULL);
  want("e", NULL);
  want("pi", NULL);
  want("report", NULL);
  want("2 *", NULL);
  want("5 miles in km", "8.04672 km");
  want("5 mi to km", "8.04672 km");
  want("100 km in miles", "62.1371 mi");
  want("\xB0" "F to \xB0" "C", "-17.2222 \xB0" "C");
  want("\xC2\xB0" "F to \xC2\xB0" "C", "-17.2222 \xB0" "C");
  want("100 \xB0" "C in \xB0" "F", "212 \xB0" "F");
  want("20 C to F", "68 \xB0" "F");
  want("70 kg", "154.324 lb");
  want("70kg", "154.324 lb");
  want("1 pint in ml", "568.261 ml");
  want("2 gallons to litres", "9.09218 l");
  want("1 GB in MiB", "953.674 MiB");
  want("30 mph in km/h", "48.2803 km/h");
  want("6 ft in cm", "182.88 cm");
  want("5 inches in cm", "12.7 cm");
  want("2*3 m in ft", "19.685 ft");
  want("5 kg in miles", NULL);
  want("5 apples", NULL);
  printf("calctest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
