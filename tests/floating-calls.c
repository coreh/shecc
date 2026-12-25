/* The RISC-V calling convention for floating arguments and results, between
 * functions of every kind and with another compiler. The output is checked
 * against tests/floating-calls.txt.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
double
many(double a, float b, double c, float d, double e, float f, double g, float h)
{
    return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h;
}
double mix(int i, double a, long long j, float b, char k, double c, short l)
{
    return i + a * 2 + j * 3 + b * 4 + k * 5 + c * 6 + l * 7;
}
float vf(float first, int n, double second, ...)
{
    va_list ap;
    va_start(ap, second);
    double s = first - second;
    float *p = &first;
    *p += 1;
    double *q = &second;
    for (int i = 0; i < n; i++)
        if (i & 1)
            s += va_arg(ap, int);
        else
            s += va_arg(ap, double);
    va_end(ap);
    return s + first + *q;
}
struct P {
    double x, y;
    float z;
};
struct P sw(struct P p, double k)
{
    struct P r;
    r.x = p.y * k;
    r.y = p.x;
    r.z = p.z + 1;
    return r;
}
double fact(double n)
{
    return n < 2 ? 1 : n * fact(n - 1);
}
double app(double (*f)(double, float), double a, float b)
{
    return f(a, b) + f(b, a);
}
double dv(double a, float b)
{
    return a / b;
}
int cmp(double a, double b)
{
    return a < b ? -1 : a > b;
}
double loop(double x, int n)
{
    double s = 0;
    for (int i = 0; i < n; i++) {
        s += dv(x, i + 1) * many(i, 1, x, 2, i, 3, s / 100, 4);
    }
    return s;
}
void out(double *o, double v, float w)
{
    *o = v;
    o[1] = w;
}
float (*tab[2])(float);
float neg(float x)
{
    return -x;
}
float half(float x)
{
    return x / 2;
}
double unused(double a, float b, double c)
{
    return b;
}
double tailish(double a, double b)
{
    return dv(b, a);
}
void vt(int n, double a)
{
    if (n)
        vt(n - 1, a + 1);
    else
        printf("%g\n", a);
}
double k(a, b, c)
float a;
int b;
double c;
{
    return a * b + c;
}
float r(x)
float x;
{
    return x / 3;
}
double u();
double e(double);
double e(x)
float x;
{
    return x + 0.5;
}
void old_style(void)
{
    float f = 1.25f;
    double (*p)() = u;
    printf("%f %f %f %f\n", k(1.1, 2, 3.5), r(10.0f), u(f, 3), p(2.0, 4));
    printf("%f\n", e(1.1));
}
double u(double a, int b)
{
    return a * b;
}

/* Functions compiled for the ilp32d ABI by another compiler, clang 20 at -O2,
 * so that both sides of a call are checked against it. They need no relocation.
 * A string is read-only data, which is loaded executable with the code, and
 * the wide string ahead of this one aligns it.
 *
 * static inline double N(int n){__asm__(""  : "+r"(n)); return n;}
 * typedef double (*cb)(double, float, int, long long);
 * double d1(double a, float b, int c, double d, long long e, float f, double g,
 * float h) { return a + N(2)*b + N(3)*c + N(4)*d + N(5)*(double)(int)e + N(6)*f
 * + N(7)*g + N(8)*h; } float f1(float a) { return a * a; } double call(cb f,
 * double x, float y, int i, long long l) { return f(x, y, i, l) + f(y, x, i +
 * 1, l + 1); } double vsum(int n, double first, ...) { __builtin_va_list a;
 * __builtin_va_start(a, first); double s = first; while (n--) { s = s * N(2) +
 * __builtin_va_arg(a, double); s += __builtin_va_arg(a, int); } return s; }
 * typedef double (*vcb)(int, float, ...);
 * double callv(vcb f, double x) { return f(2, (float)N(1), x, 3, x * N(2), 4);
 * }
 */
const wchar_t *aligned = L"";
const char *machine_code =
    "\x13\x06\x20\x00\xd3\x85\x05\x42\x53\x00\x06\xd2\x13\x06\x30\x00"
    "\xc3\x75\xb0\x52\x53\x05\x05\xd2\x13\x05\x40\x00\x53\x00\x06\xd2"
    "\x13\x06\x50\x00\xc3\x75\xa0\x5a\x53\x85\x05\xd2\x93\x05\x60\x00"
    "\xd3\x86\x06\x42\x53\x00\x05\xd2\x13\x05\x70\x00\x43\x76\xc0\x5a"
    "\xd3\x05\x06\xd2\x13\x06\x80\x00\x53\x80\x05\xd2\x43\xf6\xa5\x62"
    "\xd3\x05\x05\xd2\x53\x05\x06\xd2\xc3\x76\xd0\x62\x43\xf7\xe5\x6a"
    "\xd3\x87\x07\x42\x43\x75\xf5\x72\x67\x80\x00\x00\x53\x75\xa5\x10"
    "\x67\x80\x00\x00\x13\x01\x01\xfd\x23\x26\x11\x02\x23\x24\x81\x02"
    "\x23\x22\x91\x02\x23\x20\x21\x03\x23\x2e\x31\x01\x27\x38\x81\x00"
    "\x27\x34\x91\x00\x27\x30\x21\x01\x13\x84\x06\x00\x93\x04\x06\x00"
    "\x13\x89\x05\x00\x53\x84\xb5\x20\xd3\x04\xa5\x22\x93\x09\x05\x00"
    "\x13\x85\x05\x00\x93\x05\x06\x00\x13\x86\x06\x00\xe7\x80\x09\x00"
    "\x53\x09\xa5\x22\x53\x05\x04\x42\xd3\xf5\x14\x40\x13\x05\x19\x00"
    "\x93\x85\x14\x00\x13\xb6\x15\x00\x33\x06\xc4\x00\xe7\x80\x09\x00"
    "\x53\x75\xa9\x02\x83\x20\xc1\x02\x03\x24\x81\x02\x83\x24\x41\x02"
    "\x03\x29\x01\x02\x83\x29\xc1\x01\x07\x34\x01\x01\x87\x34\x81\x00"
    "\x07\x39\x01\x00\x13\x01\x01\x03\x67\x80\x00\x00\x13\x01\x01\xfd"
    "\x23\x22\xf1\x02\x23\x24\x01\x03\x23\x26\x11\x03\x23\x2a\xb1\x00"
    "\x23\x2c\xc1\x00\x23\x2e\xd1\x00\x23\x20\xe1\x02\x93\x05\x41\x01"
    "\x23\x26\xb1\x00\x63\x0c\x05\x02\x83\x25\xc1\x00\x13\x06\x20\x00"
    "\xd3\x07\x06\xd2\x93\x85\x75\x00\x93\xf5\x85\xff\x07\xb7\x05\x00"
    "\x03\xa6\x85\x00\x13\x05\xf5\xff\x93\x85\xc5\x00\x43\x77\xf5\x72"
    "\xd3\x06\x06\xd2\x53\x75\xd7\x02\xe3\x1e\x05\xfc\x13\x01\x01\x03"
    "\x67\x80\x00\x00\x13\x01\x01\xfe\x23\x2e\x11\x00\x93\x05\x05\x00"
    "\x13\x05\x10\x00\xd3\x77\x05\xd0\x13\x05\x20\x00\x53\x07\x05\xd2"
    "\x53\x77\xe5\x12\x13\x05\x40\x00\x23\x20\xa1\x00\x27\x38\xe1\x00"
    "\x03\x28\x01\x01\x83\x28\x41\x01\x27\x38\xa1\x00\x03\x26\x01\x01"
    "\x83\x26\x41\x01\x13\x05\x20\x00\x13\x07\x30\x00\x53\x85\xf7\x20"
    "\xe7\x80\x05\x00\x83\x20\xc1\x01\x13\x01\x01\x02\x67\x80\x00\x00";
void bind(void *pointer, int offset)
{
    unsigned at = (unsigned) machine_code + offset;
    memcpy(pointer, &at, 4);
}
double back(double x, float y, int i, long long l)
{
    return x * 10 + y * 100 + i * 1000 + l;
}
double vback(int n, float k, ...)
{
    va_list a;
    double s = k;
    va_start(a, k);
    while (n--) {
        s = s * 3 + va_arg(a, double);
        s += va_arg(a, int);
    }
    va_end(a);
    return s;
}
void foreign(void)
{
    double (*mixed)(double, float, int, double, long long, float, double,
                    float);
    float (*square)(float);
    double (*call)(double (*)(double, float, int, long long), double, float,
                   int, long long);
    double (*sum)(int, double, ...);
    double (*call_variadic)(double (*)(int, float, ...), double);
    bind(&mixed, 0);
    bind(&square, 108);
    bind(&call, 116);
    bind(&sum, 268);
    bind(&call_variadic, 372);
    printf("%.17g\n", mixed(1.1, 2.5f, 3, 4.25, 5, 6.5f, 7.125, 8.75f));
    printf("%g\n", square(1.1f));
    printf("%.17g\n", call(back, 1.5, 2.25f, 3, 4));
    printf("%.17g\n", sum(2, 1.5, 2.5, 3, 4.5, 5));
    printf("%.17g\n", call_variadic(vback, 1.75));
}
int main(void)
{
    old_style();
    foreign();
    printf("%g %g\n", many(1, 2, 3, 4, 5, 6, 7, 8),
           mix(1, 2.5, 3000000000LL, 4.25, 5, 6.125, 7));
    printf("%g\n", vf(1.5, 4, 2.25, 3.5, 4, 5.5, 6));
    struct P p = {1, 2, 3};
    p = sw(p, 1.5);
    printf("%g %g %g\n", p.x, p.y, p.z);
    printf("%.17g %g %d %d\n", fact(20), app(dv, 3, 4), cmp(1, 2), cmp(2, 1));
    printf("%.17g\n", loop(1.1, 9));
    double o[2];
    out(o, 1.25, 2.5);
    printf("%g %g\n", o[0], o[1]);
    tab[0] = neg;
    tab[1] = half;
    printf("%g %g\n", tab[0](3), (*tab[1])(3));
    printf("%g %g\n", unused(1, 2, 3), tailish(4, 2));
    vt(3, 0.5);
    return 0;
}
