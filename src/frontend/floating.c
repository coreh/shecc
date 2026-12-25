/*
 * shecc - Self-Hosting and Educational C Compiler.
 *
 * shecc is freely redistributable under the BSD 2 clause license. See the file
 * "LICENSE" for information on usage and redistribution of this file.
 */

/* Floating constants, folded with integer arithmetic alone.
 *
 * shecc holds a floating value as its IEEE 754 bit pattern and never computes
 * with a floating type of its own, so the compiler needs none to build itself
 * and its output does not depend on the host. Every operation here works on
 * double: a float operand widens exactly, and rounding a double result of +, -,
 * * or / once more to float gives the correctly rounded float result, because a
 * double carries more than twice the significant bits of a float plus two.
 */
#include "../defs.h"

#define FP_BIAS 1023
#define FP_FRACTION_BITS 52
#define FP_SIGN (1ULL << 63)
#define FP_INFINITY (2047ULL << FP_FRACTION_BITS)
#define FP_QUIET_NAN (4095ULL << 51)
#define FP_FRACTION_MASK ((1ULL << FP_FRACTION_BITS) - 1)
#define FP_TOP_BIT (1ULL << 63)

/* A decimal literal scaled by a power of two and of ten: 256 digits at the
 * smallest exponent that can still round to a nonzero double.
 */
#define FP_BIG_WORDS 128

static bool fp_is_nan(unsigned long long bits)
{
    return (bits & ~FP_SIGN) > FP_INFINITY;
}

static bool fp_is_zero(unsigned long long bits)
{
    return !(bits & ~FP_SIGN);
}

/* Split finite @bits into an integer significand, returned, and the binary
 * exponent of its lowest bit.
 */
static unsigned long long fp_split(unsigned long long bits, int *exponent)
{
    int field = (int) (bits >> FP_FRACTION_BITS) & 2047;
    unsigned long long fraction = bits & FP_FRACTION_MASK;

    *exponent = (field ? field : 1) - FP_BIAS - FP_FRACTION_BITS;
    return field ? fraction | (1ULL << FP_FRACTION_BITS) : fraction;
}

/* Round @significand * 2^@exponent to the nearest value of a format with
 * @precision significant bits and exponent bias @bias, ties to even. @sticky
 * says that the exact value lies above the significand by less than one unit of
 * its lowest bit.
 */
static unsigned long long fp_round(unsigned long long significand,
                                   int exponent,
                                   bool sticky,
                                   int precision,
                                   int bias)
{
    unsigned long long infinity = (unsigned long long) (2 * bias + 1)
                                  << (precision - 1);
    unsigned long long kept = 0, rest, half;
    int drop, scale;

    if (!significand)
        return 0;
    while (!(significand & FP_TOP_BIT)) {
        significand <<= 1;
        exponent--;
    }
    scale = exponent + 63;
    if (scale > bias)
        return infinity;
    drop = 64 - precision;
    if (scale < 1 - bias)
        drop += 1 - bias - scale;
    if (drop > 64)
        return 0;
    rest = significand;
    half = 1ULL << (drop - 1);
    if (drop < 64) {
        kept = significand >> drop;
        rest = significand & ((1ULL << drop) - 1);
    }
    if (rest > half || (rest == half && (sticky || (kept & 1))))
        kept++;

    /* The hidden bit adds one to the exponent field, and a carry out of the
     * significand moves to the next exponent, up to infinity, by itself.
     */
    if (scale >= 1 - bias)
        kept += (unsigned long long) (scale + bias - 1) << (precision - 1);
    return kept;
}

static unsigned long long fp_round_double(unsigned long long significand,
                                          int exponent,
                                          bool sticky)
{
    return fp_round(significand, exponent, sticky, 53, FP_BIAS);
}

unsigned int fp_narrow(unsigned long long bits)
{
    unsigned int sign = (unsigned int) (bits >> 32) & 0x80000000U;
    unsigned long long significand;
    int exponent;

    if (fp_is_nan(bits))
        return sign | 0x7fc00000U | ((unsigned int) (bits >> 29) & 0x003fffffU);
    if ((bits & ~FP_SIGN) == FP_INFINITY)
        return sign | 0x7f800000U;
    significand = fp_split(bits, &exponent);
    return sign |
           (unsigned int) fp_round(significand, exponent, false, 24, 127);
}

unsigned long long fp_widen(unsigned int bits)
{
    unsigned long long sign = (unsigned long long) (bits & 0x80000000U) << 32;
    unsigned int field = (bits >> 23) & 255;
    unsigned int fraction = bits & 0x007fffffU;

    if (field == 255)
        return sign | (fraction ? FP_QUIET_NAN : FP_INFINITY) |
               ((unsigned long long) fraction << 29);
    if (field)
        fraction |= 0x00800000U;
    return sign |
           fp_round_double(fraction, (field ? (int) field : 1) - 150, false);
}

/* The double nearest to a 64-bit integer. */
unsigned long long fp_from_integer(unsigned long long value, bool is_unsigned)
{
    if (!is_unsigned && (value & FP_SIGN))
        return FP_SIGN | fp_round_double(0ULL - value, 0, false);
    return fp_round_double(value, 0, false);
}

/* Truncate @bits toward zero. The result is false when the integer part does
 * not fit 64 bits of the wanted signedness, which C leaves undefined.
 */
bool fp_to_integer(unsigned long long bits,
                   bool is_unsigned,
                   unsigned long long *result)
{
    bool negative = (bits & FP_SIGN) != 0;
    unsigned long long value;
    int exponent;

    if ((bits & ~FP_SIGN) >= FP_INFINITY)
        return false;
    value = fp_split(bits, &exponent);
    if (exponent <= -64)
        value = 0;
    else if (exponent < 0)
        value >>= -exponent;
    else if (exponent > 11)
        return false;
    else
        value <<= exponent;
    if (negative ? value > (is_unsigned ? 0 : FP_SIGN)
                 : !is_unsigned && value >= FP_SIGN)
        return false;
    *result = negative ? 0ULL - value : value;
    return true;
}

static unsigned long long fp_add(unsigned long long left,
                                 unsigned long long right)
{
    unsigned long long a, b, sum;
    unsigned long long sign;
    int left_exponent, right_exponent, distance;
    bool sticky = false;

    if (fp_is_nan(left) || fp_is_nan(right))
        return FP_QUIET_NAN;
    if ((left & ~FP_SIGN) == FP_INFINITY)
        return (right & ~FP_SIGN) == FP_INFINITY && left != right ? FP_QUIET_NAN
                                                                  : left;
    if ((right & ~FP_SIGN) == FP_INFINITY)
        return right;

    /* The larger magnitude leads, so the difference is never negative. */
    if ((left & ~FP_SIGN) < (right & ~FP_SIGN)) {
        sum = left;
        left = right;
        right = sum;
    }
    if (fp_is_zero(left))
        return left & right;
    sign = left & FP_SIGN;
    a = fp_split(left, &left_exponent) << 10;
    b = fp_split(right, &right_exponent) << 10;
    distance = left_exponent - right_exponent;
    if (distance > 63) {
        sticky = b != 0;
        b = 0;
    } else if (distance) {
        sticky = (b & ((1ULL << distance) - 1)) != 0;
        b >>= distance;
    }
    if ((left ^ right) & FP_SIGN) {
        /* A discarded tail puts the exact difference below a - b. */
        sum = a - b - sticky;
        if (!sum)
            return 0;
    } else
        sum = a + b;
    return sign | fp_round_double(sum, left_exponent - 10, sticky);
}

static unsigned long long fp_multiply(unsigned long long left,
                                      unsigned long long right)
{
    unsigned long long sign = (left ^ right) & FP_SIGN;
    unsigned long long a, b, low, middle, cross, high;
    int left_exponent, right_exponent;
    bool left_infinite = (left & ~FP_SIGN) == FP_INFINITY;
    bool right_infinite = (right & ~FP_SIGN) == FP_INFINITY;

    if (fp_is_nan(left) || fp_is_nan(right) ||
        (left_infinite && fp_is_zero(right)) ||
        (right_infinite && fp_is_zero(left)))
        return FP_QUIET_NAN;
    if (left_infinite || right_infinite)
        return sign | FP_INFINITY;
    a = fp_split(left, &left_exponent) << 11;
    b = fp_split(right, &right_exponent) << 11;

    /* The 128-bit product from four of 32-bit halves. */
    low = (a & 0xffffffffULL) * (b & 0xffffffffULL);
    middle = (a >> 32) * (b & 0xffffffffULL) + (low >> 32);
    cross = (a & 0xffffffffULL) * (b >> 32) + (middle & 0xffffffffULL);
    high = (a >> 32) * (b >> 32) + (middle >> 32) + (cross >> 32);
    low = (cross << 32) | (low & 0xffffffffULL);

    /* Subnormal operands leave the high word short of significant bits. */
    int exponent = left_exponent + right_exponent + 42;
    if (!high && !low)
        return sign;
    while (!(high & FP_TOP_BIT)) {
        high = (high << 1) | (low >> 63);
        low <<= 1;
        exponent--;
    }
    return sign | fp_round_double(high, exponent, low != 0);
}

static unsigned long long fp_divide(unsigned long long left,
                                    unsigned long long right)
{
    unsigned long long sign = (left ^ right) & FP_SIGN;
    unsigned long long a, b, quotient = 0;
    int left_exponent, right_exponent;
    bool left_infinite = (left & ~FP_SIGN) == FP_INFINITY;
    bool right_infinite = (right & ~FP_SIGN) == FP_INFINITY;

    if (fp_is_nan(left) || fp_is_nan(right) ||
        (left_infinite && right_infinite) ||
        (fp_is_zero(left) && fp_is_zero(right)))
        return FP_QUIET_NAN;
    if (left_infinite || fp_is_zero(right))
        return sign | FP_INFINITY;
    if (right_infinite || fp_is_zero(left))
        return sign;
    a = fp_split(left, &left_exponent);
    b = fp_split(right, &right_exponent);
    while (!(a >> FP_FRACTION_BITS)) {
        a <<= 1;
        left_exponent--;
    }
    while (!(b >> FP_FRACTION_BITS)) {
        b <<= 1;
        right_exponent--;
    }
    for (int bit = 0; bit < 60; bit++) {
        quotient <<= 1;
        if (a >= b) {
            a -= b;
            quotient |= 1;
        }
        a <<= 1;
    }
    return sign | fp_round_double(quotient, left_exponent - right_exponent - 59,
                                  a != 0);
}

/* Evaluate a binary operator on doubles. A comparison gives 0 or 1. The result
 * is false for an operator without a floating form.
 */
bool fp_binary(opcode_t op,
               unsigned long long left,
               unsigned long long right,
               unsigned long long *result)
{
    bool unordered = fp_is_nan(left) || fp_is_nan(right);
    bool equal = !unordered &&
                 (left == right || (fp_is_zero(left) && fp_is_zero(right)));
    bool less;

    /* Magnitudes order like integers, and reversed below zero. */
    if ((left ^ right) & FP_SIGN)
        less = (left & FP_SIGN) != 0;
    else
        less = left & FP_SIGN ? left > right : left < right;
    less = less && !equal && !unordered;

    switch (op) {
    case OP_add:
        *result = fp_add(left, right);
        return true;
    case OP_sub:
        *result = fp_add(left, right ^ FP_SIGN);
        return true;
    case OP_mul:
        *result = fp_multiply(left, right);
        return true;
    case OP_div:
        *result = fp_divide(left, right);
        return true;
    case OP_eq:
        *result = equal;
        return true;
    case OP_neq:
        *result = !equal;
        return true;
    case OP_lt:
        *result = less;
        return true;
    case OP_leq:
        *result = less || equal;
        return true;
    case OP_gt:
        *result = !less && !equal && !unordered;
        return true;
    case OP_geq:
        *result = !less && !unordered;
        return true;
    default:
        return false;
    }
}

static int fp_digit(char ch)
{
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    ch |= 32;
    return ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : -1;
}

/* Read the exponent after the letter at @text, bounded so that adding a digit
 * count to it cannot overflow.
 */
static int fp_literal_exponent(const char *text)
{
    bool negative = *text == '-';
    int value = 0;

    if (*text == '-' || *text == '+')
        text++;
    for (; *text >= '0' && *text <= '9'; text++)
        if (value < 100000)
            value = value * 10 + (*text - '0');
    return negative ? -value : value;
}

/* Multiply the number in @words by @factor and add @carry. */
static void fp_big_scale(unsigned int *words,
                         unsigned int factor,
                         unsigned int carry)
{
    unsigned long long value;

    for (int i = 0; i < FP_BIG_WORDS; i++) {
        value = (unsigned long long) words[i] * factor + carry;
        words[i] = (unsigned int) value;
        carry = (unsigned int) (value >> 32);
    }
}

/* Convert @significand digits already in @words, times 10^@power. The number is
 * exact until the single rounding at the end: a negative power divides after
 * scaling by enough powers of two, and any remainder becomes the sticky bit.
 */
static unsigned long long fp_from_decimal(unsigned int *words,
                                          int power,
                                          bool single)
{
    unsigned long long significand = 0;
    bool sticky = false;
    int exponent = 0, bits = 0;

    for (; power > 0; power--)
        fp_big_scale(words, 10, 0);
    if (power < 0) {
        int shift = 3 - power / 9;

        /* 2^32 for each factor of 10^9, and three words so that at least 64
         * bits remain after the division.
         */
        for (int i = FP_BIG_WORDS - 1; i >= 0; i--)
            words[i] = i >= shift ? words[i - shift] : 0;
        exponent = -32 * shift;
        while (power < 0) {
            unsigned int divisor = 1;
            unsigned int remainder = 0;

            for (int i = 0; i < 4 && power < 0; i++, power++)
                divisor *= 10;
            for (int i = FP_BIG_WORDS - 1; i >= 0; i--) {
                /* Two short divisions stay within 32 bits. */
                unsigned int upper = (remainder << 16) | (words[i] >> 16);
                unsigned int lower =
                    ((upper % divisor) << 16) | (words[i] & 0xffffU);

                words[i] = ((upper / divisor) << 16) | (lower / divisor);
                remainder = lower % divisor;
            }
            sticky |= remainder != 0;
        }
    }
    for (int bit = FP_BIG_WORDS * 32 - 1; bit >= 0; bit--) {
        unsigned int set = (words[bit / 32] >> (bit % 32)) & 1;

        if (bits == 64)
            sticky |= set != 0;
        else if (bits || set) {
            significand = (significand << 1) | set;
            if (++bits == 64)
                exponent += bit;
        }
    }
    return single ? fp_round(significand, exponent, sticky, 24, 127)
                  : fp_round_double(significand, exponent, sticky);
}

/* The bit pattern of the floating literal @text: of a float with @single, else
 * of a double. The lexer has checked its form.
 */
unsigned long long fp_from_literal(const char *text, bool single)
{
    unsigned long long significand = 0;
    int power = 0, digits = 0;
    bool after_point = false, sticky = false;

    if (text[0] == '0' && (text[1] | 32) == 'x') {
        for (text += 2; *text == '.' || fp_digit(*text) >= 0; text++) {
            if (*text == '.') {
                after_point = true;
                continue;
            }
            if (significand >> 60) {
                sticky |= *text != '0';
                power += after_point ? 0 : 4;
                continue;
            }
            significand = (significand << 4) | (unsigned int) fp_digit(*text);
            power -= after_point ? 4 : 0;
        }
        power += fp_literal_exponent(text + 1);
        return single ? fp_round(significand, power, sticky, 24, 127)
                      : fp_round_double(significand, power, sticky);
    }

    unsigned int words[FP_BIG_WORDS];
    memset(words, 0, sizeof(words));
    for (; *text == '.' || (*text >= '0' && *text <= '9'); text++) {
        if (*text == '.') {
            after_point = true;
            continue;
        }
        fp_big_scale(words, 10, *text - '0');
        if (digits || *text != '0')
            digits++;
        power -= after_point;
    }
    if ((*text | 32) == 'e')
        power += fp_literal_exponent(text + 1);

    /* Far outside the range of double, only zero or infinity remains. */
    if (!digits || digits + power < -330)
        return 0;
    if (digits + power > 330)
        return single ? 0x7f800000ULL : FP_INFINITY;
    return fp_from_decimal(words, power, single);
}
