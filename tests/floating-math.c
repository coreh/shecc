/* Every function of <math.h> on 40 sets of arguments. The hash of the bits of
 * its results is checked against tests/floating-math.txt, which comes from the
 * same functions built by another compiler, after their accuracy was measured
 * against exact arithmetic.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
unsigned long long s = 88172645463325252ULL;
unsigned long long r(void)
{
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return s;
}
double pick(int k)
{
    unsigned long long b = r();
    double d;
    if (k < 5)
        b = (b & ~(0x7ffULL << 52)) | ((1023ULL - 12 + r() % 24) << 52);
    if (k == 6)
        return (double) (r() % 80) / 4 - 10;
    if (k == 7)
        return (double) (r() % 1000000) / 1000001;
    memcpy(&d, &b, 8);
    return d;
}
unsigned hash[100];
int bad;
void mix(int i, double v)
{
    unsigned w[2];
    if (v != v)
        v = 0;
    memcpy(w, &v, 8);
    hash[i] = (hash[i] * 31 + w[0]) * 31 + w[1];
}
double (*u[])(double) = {acos,  asin,      atan,  cos,   sin,    tan,    acosh,
                         asinh, atanh,     cosh,  sinh,  tanh,   exp,    exp2,
                         expm1, log,       log10, log1p, log2,   logb,   cbrt,
                         fabs,  sqrt,      erf,   erfc,  lgamma, tgamma, ceil,
                         floor, nearbyint, rint,  round, trunc};
float (*uf[])(float) = {
    acosf, asinf,  atanf,      cosf,  sinf,   tanf,   acoshf, asinhf,  atanhf,
    coshf, sinhf,  tanhf,      expf,  exp2f,  expm1f, logf,   log10f,  log1pf,
    log2f, logbf,  cbrtf,      fabsf, sqrtf,  erff,   erfcf,  lgammaf, tgammaf,
    ceilf, floorf, nearbyintf, rintf, roundf, truncf};
double (*b[])(double, double) = {atan2,    hypot,     pow,  fmod, remainder,
                                 copysign, nextafter, fdim, fmax, fmin};
float (*bf[])(float, float) = {atan2f,    hypotf,     powf,  fmodf, remainderf,
                               copysignf, nextafterf, fdimf, fmaxf, fminf};
int main(void)
{
    int e;
    double w;
    char t[40];
    char *q;
    for (int i = 0; i < 40; i++) {
        double x = pick(i % 8), y = pick(i / 8 % 8), z = pick(r() % 8);
        for (int j = 0; j < 33; j++) {
            mix(j, u[j](x));
            mix(j, uf[j](x));
        }
        for (int j = 0; j < 10; j++) {
            mix(40 + j, b[j](x, y));
            mix(40 + j, bf[j](x, y));
        }
        mix(60, fma(x, y, z));
        mix(61, fmaf(x, y, z));
        mix(62, frexp(x, &e));
        mix(62, x - x == 0 ? e : 0);
        mix(63, scalbn(x, e));
        mix(64, modf(x, &w));
        mix(64, w);
        mix(65, remquof(x, y, &e));
        mix(65, e);
        mix(66, x - x == 0 ? ilogb(x) : 1);
        if (fabs(x) < 2e9) {
            mix(67, lrint(x));
            mix(68, lround(x));
            mix(69, llrint(x * 1e6));
            mix(70, llroundf(x));
        }
        mix(71, nexttowardf(x, y));
        sprintf(t, "%.17g", x);
        mix(72, strtod(t, &q));
        if (strtod(t, &q) != x && x == x)
            bad++;
        sprintf(t, "%.9g", y);
        mix(73, strtof(t, &q));
    }
    for (int i = 0; i < 74; i++)
        printf("%d %08x\n", i, hash[i]);
    printf("bad %d\n", bad);
    return 0;
}
