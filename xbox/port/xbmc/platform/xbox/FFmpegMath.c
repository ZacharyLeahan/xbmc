/* XBDK's PDCLib currently asserts in the lrint family. The x87 conversion
 * uses the active rounding mode and raises invalid for overflow or NaN. */
#include <math.h>
#include <float.h>

#define X87_ROUND(type, name, input_type, instruction) \
    type name(input_type value)                        \
    {                                                  \
        type result;                                   \
        __asm__ volatile(instruction " %0" : "=m"(result) : "t"(value) : "st"); \
        return result;                                 \
    }

X87_ROUND(long, lrint, double, "fistpl")
X87_ROUND(long, lrintf, float, "fistpl")
X87_ROUND(long, lrintl, long double, "fistpl")
X87_ROUND(long long, llrint, double, "fistpll")
X87_ROUND(long long, llrintf, float, "fistpll")
X87_ROUND(long long, llrintl, long double, "fistpll")

// AAC initializes its inverse-quantization table with cube roots. Reduce the
// exponent first so Newton iteration stays in range for subnormals as well.
long double cbrtl(long double x)
{
    if (!isfinite(x) || x == 0) return x;
    int exponent;
    long double fraction = frexpl(x < 0 ? -x : x, &exponent);
    int quotient = exponent / 3;
    fraction = ldexpl(fraction, exponent - 3 * quotient);
    long double root = 1;
    for (int i = 0; i < 8; ++i)
        root = (2 * root + fraction / (root * root)) / 3;
    root = ldexpl(root, quotient);
    return x < 0 ? -root : root;
}
double cbrt(double x) { return (double)cbrtl(x); }
float cbrtf(float x) { return (float)cbrtl(x); }

// FFmpeg builds the MP3 intensity-stereo tables at decoder startup. The pinned
// Xbox C library has no exp2 implementation. Scale by an exact power of two
// after evaluating the bounded fractional part.
long double exp2l(long double x)
{
    if (!isfinite(x)) return x < 0 ? 0 : x;
    if (x >= LDBL_MAX_EXP) return HUGE_VALL;
    if (x < LDBL_MIN_EXP - LDBL_MANT_DIG - 1) return 0;
    int exponent = (int)x;
    return ldexpl(expl((x - exponent) * 0.693147180559945309417232121458176568L), exponent);
}
double exp2(double x) { return (double)exp2l(x); }
float exp2f(float x) { return (float)exp2l(x); }
