/* Floating types end to end: literals, initializers, conversions with every
 * integer type, arithmetic, comparison, and passing by value. The output, in
 * bit patterns, is checked against tests/floating.txt, which comes from a
 * hosted compiler on IEEE 754 hardware.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
void pd(char *n, double v)
{
    unsigned w[2];
    memcpy(w, &v, 8);
    if (v != v)
        printf("%s nan\n", n);
    else
        printf("%s %08x%08x\n", n, w[1], w[0]);
}
void pf(char *n, float v)
{
    unsigned w;
    memcpy(&w, &v, 4);
    if (v != v)
        printf("%s nan\n", n);
    else
        printf("%s %08x\n", n, w);
}
double gd = 1.5;
float gf = 0.1f;
double ge = 1.0 / 3 * 2 - 7;
float gi = 3;
int gn = (int) 3.99;
double neg = -2.5e-3;
long double gl = 1.25L;
double tab[4] = {1, 2.5, -3, 1e300};
float ft[] = {1.5, 2, .25f};
static const double pi = 3.14159265358979323846;
struct P {
    int a;
    float x;
    double y;
    char c;
    double z[2];
};
struct P gp = {1, 2.5, 3.5, 4, {5.5, 6.5}};
double gc = 1.5 > 1 ? 2.5 : 3;
int gb = 1.5 < 2.5;
int gt = !0.0;
double gm = 5000000000LL;
double gx = (float) 0.1;
float gu = (float) 1 / 3;
_Bool gz = 0.5;
typedef double real;
typedef real vec[3];
typedef double (*fn_t)(double, float);
real sq(real x)
{
    return x * x;
}
float half(float x)
{
    return x / 2;
}
double
mix(int a, float b, double c, long long d, float e, double f, int g, double h)
{
    return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8;
}
double sum(int n, ...)
{
    va_list ap;
    double s = 0;
    va_start(ap, n);
    for (int i = 0; i < n; i++)
        s += va_arg(ap, double);
    va_end(ap);
    return s;
}
struct P make(double y)
{
    struct P p = {0};
    p.y = y;
    p.x = y * 2;
    p.z[1] = -y;
    return p;
}
double rec(double x, int n)
{
    if (n == 0)
        return x;
    return rec(x / 1.5, n - 1) + x;
}
int cmp(double a, double b)
{
    return (a < b) | (a <= b) << 1 | (a > b) << 2 | (a >= b) << 3 |
           (a == b) << 4 | (a != b) << 5;
}
int cmpf(float a, float b)
{
    return (a < b) | (a <= b) << 1 | (a > b) << 2 | (a >= b) << 3 |
           (a == b) << 4 | (a != b) << 5;
}
double apply(fn_t f, double x)
{
    return f(x, 0.5f);
}
double add(double a, float b)
{
    return a + b;
}
int truth(double d)
{
    int r = 0;
    if (d)
        r |= 1;
    if (!d)
        r |= 2;
    if (d && 1)
        r |= 4;
    if (d || 0)
        r |= 8;
    r |= d ? 16 : 32;
    while (d) {
        r |= 64;
        d = 0;
    }
    return r;
}
int truthf(float d)
{
    int r = 0;
    if (d)
        r |= 1;
    if (!d)
        r |= 2;
    if (d && 1)
        r |= 4;
    if (0 || d)
        r |= 8;
    r |= d ? 16 : 32;
    _Bool b = d;
    r |= b << 7;
    do {
        r += 256;
    } while (d && r < 1000);
    return r;
}
double root(double x)
{
    double g = x;
    for (int i = 0; i < 40; i++)
        g = (g + x / g) / 2;
    return g;
}
int main(void)
{
    pd("gd", gd);
    pf("gf", gf);
    pd("ge", ge);
    pf("gi", gi);
    printf("gn %d gb %d gt %d gz %d\n", gn, gb, gt, gz);
    pd("neg", neg);
    pd("gl", gl);
    pd("gc", gc);
    pd("gm", gm);
    pd("gx", gx);
    pf("gu", gu);
    for (int i = 0; i < 4; i++)
        pd("tab", tab[i]);
    for (int i = 0; i < sizeof(ft) / sizeof(ft[0]); i++)
        pf("ft", ft[i]);
    pf("gp.x", gp.x);
    pd("gp.y", gp.y);
    pd("gp.z", gp.z[1]);
    pd("pi", pi);
    double a = 3.75, b = -0.1;
    float f = 1.1f, g = 7;
    int i = -7;
    unsigned u = 4000000000U;
    long long l = -123456789012345LL;
    unsigned long long ul = 18446744073709551615ULL;
    char c = -3;
    unsigned char uc = 200;
    short s = -300;
    pd("a+b", a + b);
    pd("a-b", a - b);
    pd("a*b", a * b);
    pd("a/b", a / b);
    pf("f+g", f + g);
    pf("f-g", f - g);
    pf("f*g", f * g);
    pf("f/g", f / g);
    pd("f+a", f + a);
    pd("a+i", a + i);
    pd("u+a", u + a);
    pd("i*f", i * f);
    pd("l", l);
    pd("ul", ul);
    pf("lf", l);
    pf("ulf", ul);
    pd("c", c);
    pd("uc", uc);
    pd("s", s);
    pf("cf", c);
    pf("uf", u);
    pd("c*a", c * a);
    pd("uc*f", uc * f);
    pd("l*a", l * a);
    pd("-a", -a);
    pf("-f", -f);
    pd("-0", -(a - a));
    pd("+b", +b);
    printf("%d %u %d %d %d %d\n", (int) a, (unsigned) 3000000000.5, (char) 65.9,
           (short) -5.5, (int) b, (int) -a);
    double big = 1e18, m = -9.1e17;
    float bf = 3e9f;
    printf("%lld %llu %lld %lld %lld %u\n", (long long) big,
           (unsigned long long) 1.7e19, (long long) m, (long long) bf,
           (long long) b, (unsigned) bf);
    double w = 1.7e19;
    ul = w;
    l = -4294967296.5;
    int ii = l;
    printf("%llu %lld %d\n", ul, l, ii);
    pd("mix", mix(1, 2.5f, 3.25, 4, 5, 6.5, 7, 8));
    pd("sum", sum(5, 1.0, 2.5, f, a, (double) 9));
    struct P p = make(1.25), q;
    q = p;
    pf("p.x", q.x);
    pd("p.y", q.y);
    pd("p.z", q.z[1]);
    pd("rec", rec(100, 12));
    pd("sq", sq(1.1));
    pf("half", half(3));
    pd("sqi", sq(3));
    pd("apply", apply(add, 2));
    fn_t fp = add;
    pd("fp", (*fp)(1, 1));
    pd("fp2", fp(1.5, 2));
    double zero = 0.0, inf = 1 / zero, nan = zero / zero;
    pd("inf", inf);
    pd("-inf", -inf);
    pd("nan", nan);
    double cs[] = {1, 2, -1, 0.0, -0.0, 1e308 * 10, nan};
    for (int x = 0; x < 7; x++)
        for (int y = 0; y < 7; y++)
            printf("%d %d,", cmp(cs[x], cs[y]), cmpf(cs[x], cs[y]));
    printf("\n");
    for (int x = 0; x < 7; x++)
        printf("%d %d,", truth(cs[x]), truthf(cs[x]));
    printf("%d %d\n", truth(1e-320), truthf(1e-40f));
    a += 1;
    pd("+=", a);
    a -= f;
    pd("-=", a);
    a *= 2;
    pd("*=", a);
    a /= i;
    pd("/=", a);
    i += 2.9;
    printf("i %d\n", i);
    i *= 1.5;
    printf("i %d\n", i);
    f += a;
    pf("f", f);
    l = 10;
    l *= 2.55;
    printf("l %lld\n", l);
    uc /= 1.5;
    printf("uc %d\n", uc);
    u = 10;
    u -= 3.5;
    printf("u %u\n", u);
    pd("a++", a++);
    pd("a", a);
    pd("++a", ++a);
    pd("a--", a--);
    pd("--a", --a);
    pf("f++", f++);
    pf("f", f);
    pf("--f", --f);
    p.x++;
    ++p.y;
    p.z[0]--;
    pf("p.x", p.x);
    pd("p.y", p.y);
    pd("z0", p.z[0]);
    double *dp = &tab[1];
    ++*dp;
    (*dp)++;
    pd("dp", *dp);
    pd("dp++", *dp++);
    pd("dp", *dp);
    dp[1] /= 1e290;
    pd("dp1", dp[1]);
    float *fq = ft;
    *fq += .5;
    fq[1] *= 3;
    pf("fq", *fq + fq[1]);
    struct P *pp = &p;
    pp->y *= 3;
    pp->x -= 1;
    pp->c = 66.6;
    pd("pp", pp->y + pp->x + pp->c);
    int t = 1;
    pd("t1", t ? 1 : 2.5);
    pd("t2", t ? 1.5f : 2);
    pf("t3", !t ? 1.5f : 2);
    pd("t4", t ? a : f);
    pd("cast", (double) (float) 0.1);
    pd("cast2", (float) a);
    pd("comma", (1, 2.5));
    real r = 0x1.8p3;
    vec v = {1, 2, 3};
    pd("r", r);
    pd("v", v[0] + v[1] * v[2]);
    pd("cl", (double) {1.5} + (double[]) {1, 2.5}[1]);
    static double st = 1.25;
    static float sf[2] = {1, 2.5f};
    st += sf[1];
    pd("st", st);
    pd("root", root(2));
    pd("sz", sizeof(1.0) + sizeof(1.0f) + sizeof(a * f) + sizeof(f * f) +
                 sizeof((float) 1) + sizeof(sq(1)));
    double x = 0;
    for (double k = 0; k < 1; k += 0.125)
        x += k;
    pd("loop", x);
    float acc = 0;
    for (i = 1; i <= 1000; i++)
        acc += 1.0f / i;
    pf("harm", acc);
    double mat[3][3];
    for (i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            mat[i][j] = i * 1.5 + j / 4.0;
    x = 0;
    for (i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            x += mat[i][j] * mat[j][i];
    pd("mat", x);
    const float cf = 2.5;
    volatile double vd = 1.5;
    vd = vd * cf;
    pd("vd", vd);
    _Bool bb = 0.25;
    bb = bb && 0.0 == -0.0;
    printf("bb %d\n", bb);
    union {
        double d;
        unsigned w[2];
        float f;
    } un;
    un.d = 1;
    printf("%x\n", un.w[1]);
    un.f = 1;
    printf("%x\n", un.w[0]);
    if (a > 0 && f < 1e9 || x)
        printf("ok\n");
    switch ((int) 2.5) {
    case 2:
        printf("two\n");
    }
    return (int) 41.9 + 1.2;
}
