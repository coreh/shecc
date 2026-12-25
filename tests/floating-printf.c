/* Floating conversions of printf(), checked against tests/floating-printf.txt.
 * Every digit is exact, whatever the precision asks for. An exact tie rounds to
 * even.
 */
#include <stdio.h>
unsigned long long state = 88172645463325252ULL;
unsigned long long r(void)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}
union U {
    unsigned long long u;
    double d;
};
int main(void)
{
    char *f[] = {"%f",      "%e",        "%g",    "%.0f",    "%.0e",     "%.0g",
                 "%.17g",   "%.3f",      "%.12e", "%10.2f|", "%-12.3e|", "%+g",
                 "% f",     "%#.0f",     "%#g",   "%012.4f", "%.40g",    "%G",
                 "%E",      "%a",        "%.3a",  "%A",      "%.20a",    "%.1a",
                 "%020.5a", "%-+20.8a|", "%.10a", "%.5a",    "%.6a"};
    double v[] = {0,
                  -0.0,
                  1,
                  0.5,
                  1.5,
                  2.5,
                  0.1,
                  9.995,
                  99999.95,
                  999999.5,
                  1e15,
                  123456789,
                  1e-5,
                  0.0001,
                  0.00012345,
                  1e100,
                  1.7976931348623157e308,
                  4.9e-324,
                  2.2250738585072014e-308,
                  1e22,
                  1e23,
                  0.95};
    for (int i = 0; i < 29; i++)
        for (int j = 0; j < 22; j++) {
            if (i >= 19 && j == 17)
                continue;
            printf(f[i], v[j]);
            printf(i % 2 ? " " : "\n");
        }
    for (int i = 0; i < 40; i++) {
        union U x;
        x.u = r();
        if (i % 3)
            x.u = (x.u & ~(0x7ffULL << 52)) |
                  ((unsigned long long) (1023 - 40 + (r() >> 20) % 80) << 52);
        if (((x.u >> 52) & 2047) == 2047 || ((x.u >> 52) & 2047) == 0)
            continue;
        int p = (r() >> 30) % 20;
        printf("%.*f %.*e ", p, x.d, p, x.d);
        printf("%.*g %.*a ", p, x.d, p, x.d);
        printf("%g\n", x.d);
    }
    double z = 0;
    printf("%f %F %5e|", 1 / z, -1 / z, 1 / z);
    printf("%-6G|%05f %+f\n", -1 / z, 1 / z, 1 / z);
    char b[8];
    printf("%d %s\n", snprintf(b, 8, "%f", 1234.5), b);
    printf("%d %f %s %lf\n", 1, 2.5f, "x", 3.5);
    printf("%Lf %c %f\n", 4.5L, 'c', 1.0);
    return 0;
}
