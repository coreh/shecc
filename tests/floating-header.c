/* The macros of <math.h>, its functions through pointers, and strtod(). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
struct S {
    double (*f)(double);
    const char *n;
};
int main(void)
{
    double x[] = {0.3, -0.0, 2.5, 1e22, INFINITY, NAN, 5e-324};
    float g = 1e-40f;
    for (int i = 0; i < 7; i++)
        printf("%d%d%d%d%d%d ", fpclassify(x[i]) == FP_NORMAL, isnan(x[i]),
               isinf(x[i]) != 0, isfinite(x[i]), isnormal(x[i]),
               signbit(x[i]) != 0);
    printf("%d%d %d%d%d ", fpclassify(g) == FP_SUBNORMAL, isnormal((double) g),
           isgreater(1.0, 2.0), isless(1.0, 2.0), isunordered(NAN, 1.0));
    printf("%d%d%d\n", islessgreater(1.0, 2.0), islessequal(1.0, NAN),
           isgreaterequal(2.0, 2.0));
    double (*fp)(double) = atan;
    struct S s[3] = {{sin, "sin"}, {exp, "exp"}, {fabs, "fabs"}};
    for (int i = 0; i < 3; i++)
        printf("%s %.15g\n", s[i].n, s[i].f(0.7));
    printf("%.15g %.7g %.15Lg\n", fp(1) * 4 - M_PI, sinf(1.0f), cosl(1.0L));
    char *e;
    double v = strtod("2.5abc", &e);
    printf("%g %s %g %g %g\n", v, e, atof("1e3"), strtof("0.1", NULL),
           HUGE_VAL);
    int n;
    double w;
    printf("%g %d ", frexp(10, &n), n);
    printf("%g %g\n", modf(3.25, &w), w);
    printf("%.15g %.15g %ld %lld\n", pow(2, 0.5), hypot(3, 4), lround(2.5),
           llrint(3.5));
    printf("%.15g %.15g\n", fma(0.1, 10, -1), remainder(5, 3));
    return 0;
}
