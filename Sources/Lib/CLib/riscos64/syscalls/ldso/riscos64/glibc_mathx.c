/* glibc's front door: the maths functions musl lacks that Debian's
 * desktop programs import (Doc.Plans.DebianApps-Compat, the catalogue
 * sweep of 25/11/2026): C23's half-revolution functions (sinpi, cospi,
 * tanpi, atanpi, asinpi, acospi, atan2pi, and their float forms; glibc
 * 2.41), the complex base-10 logarithm (clog10, Guile), the long double
 * Bessel functions and scalbl.  Written from C23 (F.10.1.13-19 and
 * 7.12.4) and glibc's manual: nothing of glibc's code.  In libc.so only
 * (ldso/riscos64).
 *
 * The long double ones work in double: long double is binary128 here,
 * and musl has no binary128 Bessel functions, so their results carry
 * double's precision. */

#define _GNU_SOURCE
#include <complex.h>
#include <float.h>
#include <math.h>

/* x reduced to r in [-1/4, 1/4] and the quarter turn q (0-3) it is in:
 * x = q/2 + r (mod 2).  Exact: fmod and the halving are. */
static double halfturn(double x, int *q)
{
	double y = fmod(fabs(x), 2.0);        /* [0, 2) */
	double n = rint(y * 2.0);             /* nearest quarter: 0..4 */
	double r = y - n * 0.5;
	*q = (int)n & 3;
	return r;
}

double sinpi(double x)
{
	if (isnan(x))
		return x + x;
	if (isinf(x))
		return (x - x) / (x - x);   /* invalid: NaN */
	if (fabs(x) >= 0x1p52)              /* every such double is an integer */
		return copysign(0.0, x);
	int q;
	double r = halfturn(x, &q), s;
	switch (q) {
	case 0: s = sin(M_PI * r); break;
	case 1: s = cos(M_PI * r); break;
	case 2: s = -sin(M_PI * r); break;
	default: s = -cos(M_PI * r); break;
	}
	/* sinpi(-x) = -sinpi(x); an integer gives +0 (or -0 for x < 0). */
	if (s == 0.0)
		return copysign(0.0, x);
	return x < 0 ? -s : s;
}

double cospi(double x)
{
	if (isnan(x))
		return x + x;
	if (isinf(x))
		return (x - x) / (x - x);
	x = fabs(x);
	if (x >= 0x1p53)                    /* even integers */
		return 1.0;
	int q;
	double r = halfturn(x, &q), c;
	switch (q) {
	case 0: c = cos(M_PI * r); break;
	case 1: c = -sin(M_PI * r); break;
	case 2: c = -cos(M_PI * r); break;
	default: c = sin(M_PI * r); break;
	}
	return c == 0.0 ? 0.0 : c;          /* n + 1/2 gives +0 */
}

double tanpi(double x)
{
	if (isnan(x))
		return x + x;
	if (isinf(x))
		return (x - x) / (x - x);
	double ax = fabs(x);
	if (ax >= 0x1p53) {                 /* even integers: sign as C23 says */
		return copysign(0.0, x);
	}
	double y = fmod(ax, 1.0);           /* tanpi has period 1 */
	double n = ax - y;                  /* the integer part */
	int odd = fmod(n, 2.0) != 0.0;
	double t;
	if (y == 0.0)
		t = odd ? -0.0 : 0.0;
	else if (y == 0.5)
		t = odd ? -HUGE_VAL : HUGE_VAL; /* the pole: +inf after an even n */
	else if (y == 0.25 || y == 0.75)
		t = y == 0.25 ? 1.0 : -1.0;     /* exact, as at the integers */
	else if (y < 0.25)
		t = tan(M_PI * y);
	else if (y <= 0.75)
		t = -1.0 / tan(M_PI * (y - 0.5));
	else
		t = tan(M_PI * (y - 1.0));
	return x < 0 ? -t : t;              /* tanpi(-x) = -tanpi(x) */
}

double atanpi(double x) { return atan(x) * M_1_PI; }
double asinpi(double x) { return asin(x) * M_1_PI; }
double acospi(double x) { return acos(x) * M_1_PI; }
double atan2pi(double y, double x) { return atan2(y, x) * M_1_PI; }

float sinpif(float x) { return (float)sinpi(x); }
float cospif(float x) { return (float)cospi(x); }
float tanpif(float x) { return (float)tanpi(x); }
float atanpif(float x) { return (float)atanpi(x); }
float asinpif(float x) { return (float)asinpi(x); }
float acospif(float x) { return (float)acospi(x); }
float atan2pif(float y, float x) { return (float)atan2pi(y, x); }

/* log10 of a complex number: log10|z| + i arg(z)/ln 10. */
double complex clog10(double complex z)
{
	return __builtin_complex(log10(cabs(z)), carg(z) / M_LN10);
}

float complex clog10f(float complex z)
{
	return __builtin_complex(log10f(cabsf(z)), cargf(z) / (float)M_LN10);
}

long double complex clog10l(long double complex z)
{
	return __builtin_complex(log10l(cabsl(z)), cargl(z) / 2.302585092994045684017991454684364208L);
}

long double j0l(long double x) { return j0((double)x); }
long double j1l(long double x) { return j1((double)x); }
long double y0l(long double x) { return y0((double)x); }
long double y1l(long double x) { return y1((double)x); }

/* x times 2 to the fn, fn a whole number (else NaN, invalid). */
long double scalbl(long double x, long double fn)
{
	if (isnan(x) || isnan(fn))
		return x * fn;
	if (isinf(fn)) {
		if (fn > 0)
			return x * fn;              /* x * inf; 0 * inf is NaN */
		return x / -fn;                 /* towards 0; inf / inf is NaN */
	}
	if (rintl(fn) != fn)
		return (fn - fn) / (fn - fn);
	if (fn > 65000.0L)
		return scalbnl(x, 65000);
	if (fn < -65000.0L)
		return scalbnl(x, -65000);
	return scalbnl(x, (int)fn);
}
