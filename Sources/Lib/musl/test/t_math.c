/* math.h: the usual functions, printed to 15 significant figures, so
 * that the expected output, worked out on another machine, does not
 * depend on the last bit of a function both get within an ulp. */
#include "common.h"
#include <math.h>
#include <fenv.h>

int main(int argc, char **argv)
{
	volatile double x = 0.7, y = 2.5, z = -3.25;

	test_start(argc, argv);
	printf("sin %.15g cos %.15g tan %.15g\n", sin(x), cos(x), tan(x));
	printf("asin %.15g acos %.15g atan2 %.15g\n", asin(x), acos(x), atan2(z, y));
	printf("exp %.15g log %.15g log10 %.15g log2 %.15g\n", exp(y), log(y), log10(y), log2(y));
	printf("pow %.15g sqrt %.15g cbrt %.15g hypot %.15g\n", pow(y, z), sqrt(y), cbrt(z), hypot(y, z));
	printf("sinh %.15g cosh %.15g tanh %.15g\n", sinh(x), cosh(x), tanh(x));
	printf("floor %g ceil %g round %g trunc %g rint %g\n", floor(z), ceil(z), round(z), trunc(z),
	       rint(y));
	printf("fmod %.15g remainder %.15g fma %.15g\n", fmod(y, 0.7), remainder(y, 0.7), fma(x, y, z));
	printf("erf %.15g lgamma %.15g tgamma %.15g\n", erf(x), lgamma(y), tgamma(y));
	{
		int e;
		double m = frexp(1000.0, &e);
		printf("frexp %g %d ldexp %g modf %g\n", m, e, ldexp(0.75, 4), modf(z, &(double){0}));
	}
	printf("sinf %.6g expf %.6g sqrtf %.6g\n", (double)sinf(0.5f), (double)expf(1.5f),
	       (double)sqrtf(2.0f));
	printf("inf %g nan %g isnan %d isinf %d signbit %d\n", 1.0 / 0.0 * x, NAN, isnan(NAN),
	       isinf(-INFINITY), signbit(z) != 0);
	printf("nextafter %a\n", nextafter(1.0, 2.0));
	CHECK(fesetround(FE_DOWNWARD) == 0);
	printf("rint down %g\n", rint(y));
	CHECK(fesetround(FE_TONEAREST) == 0);
	feclearexcept(FE_ALL_EXCEPT);
	{
		volatile double zero = 0.0, q = 1.0 / zero;
		(void)q;
		CHECK(fetestexcept(FE_DIVBYZERO));
	}
	return test_end("t_math");
}
