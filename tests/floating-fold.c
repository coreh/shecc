/* The compiler's folding of floating constants, which uses integers only, must
 * agree bit for bit with the host's IEEE 754 hardware and its strtod().
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../config"
#include "frontend/floating.c"

typedef unsigned long long bits_t;

static bits_t state = 88172645463325252ULL;
static int failures = 0;

static bits_t next(void)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

static double as_double(bits_t bits)
{
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static bits_t double_bits(double value)
{
    bits_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static float as_float(unsigned int bits)
{
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static unsigned int float_bits(float value)
{
    unsigned int bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

/* Special values, subnormals, and numbers close enough in size to interact. */
static bits_t pick(void)
{
    static const bits_t special[] = {
        0, 1ULL << 63,    0x7ffULL << 52,  0xfffULL << 52, 0x7ff8ULL << 48,
        1, 1023ULL << 52, (1ULL << 52) - 1};
    bits_t bits = next();
    int kind = next() % 8;

    if (kind == 0)
        return bits & ~(0x7ffULL << 52);
    if (kind == 1)
        return special[next() % 8];
    if (kind < 5)
        return (bits & ~(0x7ffULL << 52)) | ((993 + next() % 60) << 52);
    return bits;
}

static void expect(const char *what, bits_t input, bits_t got, bits_t want)
{
    if (got == want || (as_double(got) != as_double(got) &&
                        as_double(want) != as_double(want)))
        return;
    if (failures++ < 20)
        printf("%s %016llx: %016llx, expected %016llx\n", what, input, got,
               want);
}

static void check_literal(const char *text)
{
    expect(text, 0, fp_from_literal(text, false),
           double_bits(strtod(text, NULL)));
    expect(text, 1, fp_from_literal(text, true),
           float_bits(strtof(text, NULL)));
}

int main(void)
{
    static const opcode_t ops[] = {OP_add, OP_sub, OP_mul, OP_div, OP_eq,
                                   OP_neq, OP_lt,  OP_leq, OP_gt,  OP_geq};
    static const char *const literals[] = {
        "9007199254740993",
        "9007199254740993.0000000000000000000000000000001",
        "9007199254740992.9999",
        "2.2250738585072011e-308",
        "4.9e-324",
        "2.47e-324",
        "2.4703282292062328e-324",
        "1.7976931348623157e308",
        "1.7976931348623159e308",
        "1e400",
        "1e-400",
        "0e999",
        "000.5",
        "16777217",
        "16777217.0000001",
        "0x.8p2",
        "0x1.00000100000000001p0",
        "0x1fffffffffffffffffp-10",
        "1e23",
        "7e-46"};
    char text[320];

    for (int i = 0; i < 1000000; i++) {
        bits_t left = pick(), right = pick(), result = 0;
        double a = as_double(left), b = as_double(right);
        bits_t want[] = {double_bits(a + b),
                         double_bits(a - b),
                         double_bits(a * b),
                         double_bits(a / b),
                         a == b,
                         a != b,
                         a<b, a <= b, a> b,
                         a >= b};
        unsigned int single = (unsigned int) next();
        bits_t integer = next() >> (next() % 64);

        fp_binary(ops[i % 10], left, right, &result);
        expect("binary", left, result, want[i % 10]);
        expect("widen", single, fp_widen(single),
               double_bits(as_float(single)));
        if (a == a)
            expect("narrow", left, fp_narrow(left), float_bits((float) a));
        expect("unsigned", integer, fp_from_integer(integer, true),
               double_bits((double) integer));
        expect("signed", integer, fp_from_integer(integer, false),
               double_bits((double) (long long) integer));
        if (a > -9e18 && a < 9e18) {
            fp_to_integer(left, false, &result);
            expect("truncate", left, result, (bits_t) (long long) a);
        }
    }
    for (int i = 0; i < 20000; i++) {
        double value = as_double((next() & ~(1ULL << 63)) % (0x7ffULL << 52));

        if (i % 4 == 0)
            snprintf(text, sizeof(text), "%a", value);
        else if (i % 4 == 1)
            snprintf(text, sizeof(text), "%llu.%llue%d",
                     next() >> (next() % 60), next(),
                     (int) (next() % 700) - 360);
        else
            snprintf(text, sizeof(text), "%.*e", (int) (next() % 230), value);
        check_literal(text);
    }
    for (int i = 0; i < 20; i++)
        check_literal(literals[i]);
    if (failures)
        printf("%d failures\n", failures);
    return failures != 0;
}
