/*
 * shecc - Self-Hosting and Educational C Compiler.
 *
 * shecc is freely redistributable under the BSD 2 clause license. See the file
 * "LICENSE" for information on usage and redistribution of this file.
 */

/* minimal libc implementation */
#include "c.h"

/* Staging buffer for the printf family that writes straight to a descriptor.
 *
 * Keep the buffer bounded: every byte here occupies stack space in programs
 * compiled by shecc.
 */
#define FMT_BUF_LEN 576

#define __is_alpha(c) ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
#define __is_digit(c) ((c >= '0' && c <= '9'))
#define __is_hex(c) \
    (__is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))

int isdigit(int c)
{
    return __is_digit(c);
}

int isalpha(int c)
{
    return __is_alpha(c);
}

int isalnum(int c)
{
    return __is_alpha(c) || __is_digit(c);
}

int isxdigit(int c)
{
    return __is_hex(c);
}

int isblank(int c)
{
    return c == ' ' || c == '\t';
}

int iscntrl(int c)
{
    return (c >= 0 && c < 32) || c == 127;
}

int isgraph(int c)
{
    return c > 32 && c < 127;
}

int islower(int c)
{
    return c >= 'a' && c <= 'z';
}

int isprint(int c)
{
    return c >= 32 && c < 127;
}

int isupper(int c)
{
    return c >= 'A' && c <= 'Z';
}

int ispunct(int c)
{
    return isgraph(c) && !isalnum(c);
}

int isspace(int c)
{
    return c == ' ' || (c >= '\t' && c <= '\r');
}

int tolower(int c)
{
    return isupper(c) ? c + ('a' - 'A') : c;
}

int toupper(int c)
{
    return islower(c) ? c - ('a' - 'A') : c;
}

/* Pointer width of the target, held in a variable rather than tested with the
 * preprocessor: shecc must be able to compile this file for either target, and
 * a constant condition would leave statically dead code behind.
 */
int __ptr_width = __SIZEOF_POINTER__;

int strlen(const char *str)
{
    /* process the string by checking 4 characters (a 32-bit word) at a time */
    int i = 0;
    for (;; i += 4) {
        if (!str[i])
            return i;
        if (!str[i + 1])
            return i + 1;
        if (!str[i + 2])
            return i + 2;
        if (!str[i + 3])
            return i + 3;
    }
}

int strcmp(const char *s1, const char *s2)
{
    int i = 0;
    while (s1[i] && s2[i]) {
        if (s1[i] < s2[i])
            return -1;
        if (s1[i] > s2[i])
            return 1;
        i++;
    }
    return s1[i] - s2[i];
}

int strncmp(const char *s1, const char *s2, int len)
{
    int i = 0;
    while (i < len) {
        if (s1[i] < s2[i])
            return -1;
        if (s1[i] > s2[i])
            return 1;
        if (!s1[i])
            return 0;
        i++;
    }
    return 0;
}

char *strcpy(char *dest, const char *src)
{
    int i = 0;
    while (src[i]) {
        dest[i] = src[i];
        i++;
    }
    dest[i] = 0;
    return dest;
}

char *strcat(char *dest, const char *src)
{
    strcpy(&dest[strlen(dest)], src);
    return dest;
}

char *strncat(char *dest, const char *src, int len)
{
    int i = strlen(dest), j = 0;
    while (j < len && src[j]) {
        dest[i] = src[j];
        i++;
        j++;
    }
    dest[i] = 0;
    return dest;
}

char *strchr(char *str, int ch)
{
    int i = 0;

    /* Compare both sides as bytes.
     *
     * A byte above 0x7F is the whole difficulty: comparing str[i] against the
     * int the caller passed fails wherever char is signed, since one side is
     * negative and the other is not. Converting the search value to a char is
     * not enough either -- the arm backend widens a char loaded from memory and
     * a char held in a variable differently, so the two disagree even though
     * each promotes to -61 on its own. Masking both to 0..255 leaves nothing to
     * disagree about, on any target.
     *
     * The terminator counts as part of the string, and a masked zero still
     * finds it.
     */
    int want = ch & 0xFF;
    while (str[i]) {
        if ((str[i] & 0xFF) == want)
            return str + i;
        i++;
    }
    if (!want)
        return str + i;
    return NULL;
}

char *strncpy(char *dest, const char *src, int len)
{
    int i = 0;
    int beyond = 0;
    while (i < len) {
        if (beyond == 0) {
            dest[i] = src[i];
            if (src[i] == 0)
                beyond = 1;
        } else {
            dest[i] = 0;
        }
        i++;
    }
    return dest;
}

void *memcpy(void *dest, const void *src, int count)
{
    char *d = dest;
    const char *s = src;
    int i = 0;

    /* The compiler moves a lot of memory this way, so go a word at a time when
     * both addresses allow it. The copy still runs forward, which is also what
     * a caller relying on dest < src overlapping gets. The words are unsigned
     * so nothing here can overflow; this file is only ever compiled by shecc,
     * whose optimizer does no type-based alias analysis, so accessing a char
     * buffer through word pointers is safe.
     */
    if (!(((int) d | (int) s) & 3)) {
        if (__ptr_width == 8 && !(((int) d | (int) s) & 7)) {
            unsigned long long *dw = (unsigned long long *) d;
            const unsigned long long *sw = (const unsigned long long *) s;
            int words = count >> 3, j = 0;

            for (; j + 4 <= words; j += 4) {
                dw[j] = sw[j];
                dw[j + 1] = sw[j + 1];
                dw[j + 2] = sw[j + 2];
                dw[j + 3] = sw[j + 3];
            }
            for (; j < words; j++)
                dw[j] = sw[j];
            i = j << 3;
        } else {
            unsigned int *dw = (unsigned int *) d;
            const unsigned int *sw = (const unsigned int *) s;
            int words = count >> 2, j = 0;

            for (; j + 4 <= words; j += 4) {
                dw[j] = sw[j];
                dw[j + 1] = sw[j + 1];
                dw[j + 2] = sw[j + 2];
                dw[j + 3] = sw[j + 3];
            }
            for (; j < words; j++)
                dw[j] = sw[j];
            i = j << 2;
        }
    }

    /* Ensure all @count bytes are copied, whatever is left over after the
     * words, or if the addresses were not aligned.
     */
    for (; i < count; i++)
        d[i] = s[i];

    return dest;
}

int memcmp(const void *s1, const void *s2, int n)
{
    /* C99 7.21.4 compares the bytes as unsigned char. */
    const unsigned char *p1 = s1, *p2 = s2;

    for (int i = 0; i < n; i++) {
        if (p1[i] < p2[i])
            return -1;
        if (p1[i] > p2[i])
            return 1;
    }
    return 0;
}

void *memset(void *s, int c, int n)
{
    int i = 0;
    char *ptr = (char *) s;
    char byte_val = (char) c;

    if (!((int) ptr & 3)) {
        unsigned int pattern = (unsigned int) (c & 255) * 0x01010101u;

        if (__ptr_width == 8 && !((int) ptr & 7)) {
            unsigned long long *dw = (unsigned long long *) ptr;
            unsigned long long wide = pattern;
            int words = n >> 3, j = 0;

            wide = wide | (wide << 32);
            for (; j + 4 <= words; j += 4) {
                dw[j] = wide;
                dw[j + 1] = wide;
                dw[j + 2] = wide;
                dw[j + 3] = wide;
            }
            for (; j < words; j++)
                dw[j] = wide;
            i = j << 3;
        } else {
            unsigned int *dw = (unsigned int *) ptr;
            int words = n >> 2, j = 0;

            for (; j + 4 <= words; j += 4) {
                dw[j] = pattern;
                dw[j + 1] = pattern;
                dw[j + 2] = pattern;
                dw[j + 3] = pattern;
            }
            for (; j < words; j++)
                dw[j] = pattern;
            i = j << 2;
        }
    }

    for (; i < n; i++)
        ptr[i] = byte_val;

    return s;
}

/* The specification of snprintf() is defined in C99 7.19.6.5, and its behavior
 * and return value should comply with the following description:
 * - If n is zero, nothing is written.
 * - Writes at most n bytes, including the null character.
 * - On success, the return value should be the length of the entire converted
 *   string even if n is insufficient to store it.
 *
 * Thus, a structure fmtbuf_t is defined for formatted output conversion for the
 * functions in the printf() family.
 * @buf: the current position of the buffer.
 * @n : the remaining space of the buffer.
 * @len: the number of characters that would have been written (excluding the
 * null terminator) had n been sufficiently large.
 *
 * Once a write operation is performed, buf and n will be respectively
 * incremented and decremented by the actual written size if n is sufficient,
 * and len must be incremented to store the length of the entire converted
 * string.
 */
typedef struct {
    char *buf;
    int n;
    int len;
} fmtbuf_t;

void __fmtbuf_write_char(fmtbuf_t *fmtbuf, int val)
{
    fmtbuf->len += 1;

    /* Write the given character when n is greater than 1. This means preserving
     * one position for the null character.
     */
    if (fmtbuf->n <= 1)
        return;

    char ch = (char) (val & 0xFF);
    fmtbuf->buf[0] = ch;
    fmtbuf->buf += 1;
    fmtbuf->n -= 1;
}

void __fmtbuf_write_str(fmtbuf_t *fmtbuf, char *str, int l)
{
    fmtbuf->len += l;

    /* Write the given string when n is greater than 1. This means preserving
     * one position for the null character.
     */
    if (fmtbuf->n <= 1)
        return;

    /* If the remaining space is less than the length of the string, write only
     * n - 1 bytes.
     */
    int sz = fmtbuf->n - 1;
    l = l <= sz ? l : sz;
    strncpy(fmtbuf->buf, str, l);
    fmtbuf->buf += l;
    fmtbuf->n -= l;
}

void __fmtbuf_pad(fmtbuf_t *fmtbuf, int ch, int count)
{
    for (; count > 0; count--)
        __fmtbuf_write_char(fmtbuf, ch);
}

/* Conversion flags (C99 7.19.6.1p6) */
#define __FMT_LEFT 1
#define __FMT_PLUS 2
#define __FMT_SPACE 4
#define __FMT_ALT 8
#define __FMT_ZERO 16

/* Convert the 64-bit integer @hi:@lo for conversion @conv, one of d, i, u, o,
 * x, X and p, with @flags, @width and @precision, where a negative precision is
 * none. This avoids long long arithmetic, so that the library needs no 64-bit
 * lowering on a 32-bit target: a digit is the remainder of a bitwise long
 * division of the two words, over the low word alone once the high one is zero.
 */
void __format_int(fmtbuf_t *fmtbuf,
                  unsigned lo,
                  unsigned hi,
                  int conv,
                  int flags,
                  int width,
                  int precision)
{
    char digits[24], prefix[2];
    char *symbols = conv == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
    int di = 24, prefix_len = 0, zeros = 0, count, base = 10;

    if (conv == 'o')
        base = 8;
    else if (conv == 'x' || conv == 'X' || conv == 'p')
        base = 16;

    if (conv == 'd' || conv == 'i') {
        if (hi & 0x80000000) {
            prefix[prefix_len++] = '-';
            lo = ~lo + 1;
            hi = ~hi + (lo == 0);
        } else if (flags & __FMT_PLUS)
            prefix[prefix_len++] = '+';
        else if (flags & __FMT_SPACE)
            prefix[prefix_len++] = ' ';
    } else if ((lo || hi) && (conv == 'p' || ((flags & __FMT_ALT) &&
                                              (conv == 'x' || conv == 'X')))) {
        prefix[prefix_len++] = '0';
        prefix[prefix_len++] = conv == 'X' ? 'X' : 'x';
    }

    /* A zero precision converts a zero value to no characters. */
    if (precision || lo || hi) {
        do {
            unsigned rem = 0;

            for (int bit = hi ? 63 : 31; bit >= 0; bit--) {
                unsigned *word = bit >= 32 ? &hi : &lo;
                unsigned mask = 1U << (bit % 32);

                rem = (rem << 1) | ((*word & mask) != 0);
                *word &= ~mask;
                if (rem >= (unsigned) base) {
                    rem -= base;
                    *word |= mask;
                }
            }
            digits[--di] = symbols[rem];
        } while (lo || hi);
    }
    count = 24 - di;

    if (precision > count)
        zeros = precision - count;

    /* The alternate form of o makes the first digit a zero. */
    if ((flags & __FMT_ALT) && conv == 'o' && !zeros &&
        (!count || digits[di] != '0'))
        zeros = 1;

    /* The 0 flag pads with zeros after the sign or prefix, unless a precision
     * is given or the field is left-justified.
     */
    if ((flags & __FMT_ZERO) && !(flags & __FMT_LEFT) && precision < 0 &&
        width > prefix_len + zeros + count)
        zeros = width - prefix_len - count;

    width -= prefix_len + zeros + count;
    if (!(flags & __FMT_LEFT))
        __fmtbuf_pad(fmtbuf, ' ', width);
    __fmtbuf_write_str(fmtbuf, prefix, prefix_len);
    __fmtbuf_pad(fmtbuf, '0', zeros);
    __fmtbuf_write_str(fmtbuf, digits + di, count);
    if (flags & __FMT_LEFT)
        __fmtbuf_pad(fmtbuf, ' ', width);
}

/* Write @length characters of @str in a field of @width, as %s and %c do. */
void __format_str(fmtbuf_t *fmtbuf, char *str, int length, int flags, int width)
{
    width -= length;
    if (!(flags & __FMT_LEFT))
        __fmtbuf_pad(fmtbuf, ' ', width);
    __fmtbuf_write_str(fmtbuf, str, length);
    if (flags & __FMT_LEFT)
        __fmtbuf_pad(fmtbuf, ' ', width);
}

/* Floating conversions, for the target whose compiler has floating types. */
#if defined(__riscv)

/* The decimal digits of a double, exact, in groups of four: the integer part
 * takes 309 digits and the fraction 1074. __FP_POINT is the index of the first
 * digit after the point.
 */
#define __FP_GROUPS 350
#define __FP_POINT 320
#define __FP_DIGITS 1400

/* The weight of digit @index within its group. */
int __fp_weight(int index)
{
    int weight = 1;

    for (index &= 3; index < 3; index++)
        weight *= 10;
    return weight;
}

int __fp_digit(int *groups, int index)
{
    if (index < 0 || index >= __FP_DIGITS)
        return 0;
    return groups[index >> 2] / __fp_weight(index) % 10;
}

/* Expand the 53-bit significand @hi:@lo times 2^@exponent. */
void __fp_expand(int *groups, unsigned lo, unsigned hi, int exponent)
{
    int first = __FP_POINT / 4 - 4, last = __FP_POINT / 4;

    memset(groups, 0, __FP_GROUPS * sizeof(int));

    /* Take in the significand 16 bits at a time, then scale up the same way. */
    for (int step = 0; step < 4 || exponent > 0; step++) {
        int shift = 16, carry = 0;

        if (step < 2)
            carry = (step ? hi : hi >> 16) & 0xffff;
        else if (step < 4)
            carry = (step == 3 ? lo : lo >> 16) & 0xffff;
        else {
            if (exponent < 16)
                shift = exponent;
            exponent -= shift;
        }
        for (int i = last - 1; i >= first || carry; i--) {
            int value = (groups[i] << shift) + carry;

            groups[i] = value % 10000;
            carry = value / 10000;
            if (i < first)
                first = i;
        }
    }

    /* Each halving adds at most one digit to the fraction. */
    while (exponent < 0) {
        int shift = exponent < -16 ? 16 : -exponent, rest = 0;

        exponent += shift;
        for (int i = first; i < last || rest; i++) {
            int value = rest * 10000 + groups[i];

            groups[i] = value >> shift;
            rest = value & ((1 << shift) - 1);
            if (i >= last)
                last = i + 1;
        }
    }
}

/* Drop the digits from index @end on, rounding to nearest, ties to even. */
void __fp_round(int *groups, int end)
{
    int digit, group = end >> 2;
    bool above = false;

    if (end >= __FP_DIGITS)
        return;
    if (end < 0) {
        memset(groups, 0, __FP_GROUPS * sizeof(int));
        return;
    }
    digit = __fp_digit(groups, end);
    above = groups[group] % __fp_weight(end) != 0;
    for (int i = group + 1; i < __FP_GROUPS && !above; i++)
        above = groups[i] != 0;
    for (int i = group + 1; i < __FP_GROUPS; i++)
        groups[i] = 0;
    groups[group] -= groups[group] % (__fp_weight(end) * 10);
    if (digit < 5 ||
        (digit == 5 && !above && !(__fp_digit(groups, end - 1) & 1)))
        return;
    end--;
    group = end >> 2;
    groups[group] += __fp_weight(end);
    while (groups[group] >= 10000) {
        groups[group] -= 10000;
        groups[--group] += 1;
    }
}

/* The index of the first nonzero digit, or of the units digit for zero. */
int __fp_first(int *groups)
{
    int index = 0;

    while (index < __FP_DIGITS && !groups[index >> 2])
        index += 4;
    while (index < __FP_DIGITS && !__fp_digit(groups, index))
        index++;
    return index < __FP_DIGITS ? index : __FP_POINT - 1;
}

/* Write @exponent after @letter, with a sign and at least @least digits, to
 * @text and return the length.
 */
int __fp_exponent(char *text, int letter, int exponent, int least)
{
    int length = 2, weight = 1000;

    text[0] = letter;
    text[1] = exponent < 0 ? '-' : '+';
    if (exponent < 0)
        exponent = -exponent;
    for (int place = 4; place; place--) {
        if (place <= least || exponent >= weight)
            text[length++] = '0' + exponent / weight % 10;
        weight /= 10;
    }
    return length;
}

/* Convert the double with the bits @hi:@lo for conversion @conv, one of f, e,
 * g, a and their capitals. The digits come from exact integer arithmetic on the
 * bit pattern, so the library needs no floating type of its own.
 */
void __format_float(fmtbuf_t *fmtbuf,
                    unsigned lo,
                    unsigned hi,
                    int conv,
                    int flags,
                    int width,
                    int precision)
{
    int groups[__FP_GROUPS];
    char tail[8], prefix[4];
    char *symbols = "0123456789abcdef";
    int prefix_len = 0, tail_len = 0, letter = conv | 32;
    int exponent = (hi >> 20) & 2047, start, end, zeros = 0;
    int capital = conv & 32 ? 0 : 32;
    bool negative = (hi >> 31) != 0, point;

    if (negative)
        prefix[prefix_len++] = '-';
    else if (flags & __FMT_PLUS)
        prefix[prefix_len++] = '+';
    else if (flags & __FMT_SPACE)
        prefix[prefix_len++] = ' ';
    hi &= 0xfffff;

    if (exponent == 2047) {
        char *name = hi || lo ? "nan" : "inf";

        for (int i = 0; i < 3; i++)
            tail[i] = name[i] - capital;
        width -= prefix_len + 3;
        if (!(flags & __FMT_LEFT))
            __fmtbuf_pad(fmtbuf, ' ', width);
        __fmtbuf_write_str(fmtbuf, prefix, prefix_len);
        __fmtbuf_write_str(fmtbuf, tail, 3);
        if (flags & __FMT_LEFT)
            __fmtbuf_pad(fmtbuf, ' ', width);
        return;
    }
    if (exponent)
        hi |= 0x100000;
    else
        exponent = 1;

    if (letter == 'a') {
        /* One hexadecimal digit before the point and thirteen after it. */
        int kept = precision < 0 || precision > 13 ? 13 : precision;

        if (kept < 13) {
            /* Round on the bits below the last digit kept. */
            int drop = (13 - kept) * 4;
            unsigned below, half;

            if (drop < 32) {
                half = 1U << (drop - 1);
                below = lo & ((half << 1) - 1);
                lo -= below;
                if (below > half || (below == half && ((lo >> drop) & 1))) {
                    lo += half << 1;
                    hi += !lo;
                }
            } else if (drop == 32) {
                if (lo > 0x80000000 || (lo == 0x80000000 && (hi & 1)))
                    hi++;
                lo = 0;
            } else {
                half = 1U << (drop - 33);
                below = hi & ((half << 1) - 1);
                hi -= below;
                if (below > half ||
                    (below == half && (lo || ((hi >> (drop - 32)) & 1))))
                    hi += half << 1;
                lo = 0;
            }
        }
        for (int i = 0; i < 14; i++)
            groups[i] =
                i < 6 ? (hi >> (20 - i * 4)) & 15 : (lo >> (52 - i * 4)) & 15;
        start = 0;
        end = kept + 1;
        if (precision < 0)
            while (end > 1 && !groups[end - 1])
                end--;
        else
            zeros = precision - kept;
        prefix[prefix_len++] = '0';
        prefix[prefix_len++] = 'x' - capital;
        tail_len = __fp_exponent(tail, 'p' - capital,
                                 hi || lo ? exponent - 1023 : 0, 1);
        point = end > 1 || zeros || (flags & __FMT_ALT);
        width -= prefix_len + end + point + zeros + tail_len;
    } else {
        __fp_expand(groups, lo, hi, exponent - 1075);
        if (precision < 0)
            precision = 6;
        if (letter == 'g' && !precision)
            precision = 1;
        start = __fp_first(groups);
        if (letter == 'f')
            __fp_round(groups, __FP_POINT + precision);
        else
            __fp_round(groups, start + precision + (letter == 'e'));

        /* Rounding up can bring in one more digit in front. */
        start = __fp_first(groups);
        exponent = __FP_POINT - 1 - start;
        if (letter == 'g') {
            bool scientific = exponent < -4 || exponent >= precision;

            /* From here the precision counts the digits after the point. */
            precision -= scientific ? 1 : exponent + 1;
            if (!(flags & __FMT_ALT)) {
                end = (scientific ? start + 1 : __FP_POINT) + precision;
                while (precision > 0 && !__fp_digit(groups, end - 1)) {
                    end--;
                    precision--;
                }
            }
            letter = scientific ? 'e' : 'f';
        }
        if (letter == 'e') {
            tail_len = __fp_exponent(tail, 'e' - capital, exponent, 2);
            end = start + 1 + precision;
        } else {
            if (start >= __FP_POINT)
                start = __FP_POINT - 1;
            end = __FP_POINT + precision;
        }
        point = precision || (flags & __FMT_ALT);
        width -= prefix_len + end - start + point + tail_len;
    }

    if (!(flags & __FMT_LEFT) && !(flags & __FMT_ZERO))
        __fmtbuf_pad(fmtbuf, ' ', width);
    __fmtbuf_write_str(fmtbuf, prefix, prefix_len);
    if (!(flags & __FMT_LEFT) && (flags & __FMT_ZERO))
        __fmtbuf_pad(fmtbuf, '0', width);
    for (int i = start; i < end; i++) {
        int digit = letter == 'a' ? groups[i] : __fp_digit(groups, i);

        if (point && i == (letter == 'f' ? __FP_POINT : start + 1))
            __fmtbuf_write_char(fmtbuf, '.');
        __fmtbuf_write_char(fmtbuf, symbols[digit] - (digit > 9 ? capital : 0));
    }
    if (point && end == (letter == 'f' ? __FP_POINT : start + 1))
        __fmtbuf_write_char(fmtbuf, '.');
    __fmtbuf_pad(fmtbuf, '0', zeros);
    __fmtbuf_write_str(fmtbuf, tail, tail_len);
    if (flags & __FMT_LEFT)
        __fmtbuf_pad(fmtbuf, ' ', width);
}
#endif

/* @var_args follows @named named arguments. Each variadic argument takes
 * VA_INT_STEP int-sized slots, and a 64-bit one takes two. On a 32-bit target
 * the pair starts at an even slot counted from the first named argument, so one
 * after an odd count of slots is preceded by an unused one.
 *
 * long has the width of int in shecc, so l changes no argument's width; ll and
 * j read 64 bits everywhere, and z and t read a pointer's width.
 */
void __format_to_buf(fmtbuf_t *fmtbuf,
                     const char *format,
                     int *var_args,
                     int named)
{
    int si = 0, slot = 0;

    /* A pointer-width view of the same argument area, for %s, %p and %n.
     * Reading a pointer argument through an int would truncate it on LP64.
     */
    char **var_args_p = (char **) var_args;

    while (format[si]) {
        if (format[si] != '%') {
            __fmtbuf_write_char(fmtbuf, format[si]);
            si++;
            continue;
        }

        int flags = 0, width = 0, precision = -1, size = 0, conv;
        unsigned lo, hi;

        si++;
        for (;; si++) {
            if (format[si] == '-')
                flags |= __FMT_LEFT;
            else if (format[si] == '+')
                flags |= __FMT_PLUS;
            else if (format[si] == ' ')
                flags |= __FMT_SPACE;
            else if (format[si] == '#')
                flags |= __FMT_ALT;
            else if (format[si] == '0')
                flags |= __FMT_ZERO;
            else
                break;
        }

        /* A negative width from '*' is a '-' flag and a positive width. */
        if (format[si] == '*') {
            width = var_args[slot];
            slot += VA_INT_STEP;
            si++;
            if (width < 0) {
                flags |= __FMT_LEFT;
                width = -width;
            }
        } else {
            while (format[si] >= '0' && format[si] <= '9')
                width = width * 10 + format[si++] - '0';
        }

        /* A negative precision from '*' is taken as none. */
        if (format[si] == '.') {
            si++;
            precision = 0;
            if (format[si] == '*') {
                precision = var_args[slot];
                slot += VA_INT_STEP;
                si++;
                if (precision < 0)
                    precision = -1;
            } else {
                while (format[si] >= '0' && format[si] <= '9')
                    precision = precision * 10 + format[si++] - '0';
            }
        }

        /* @size: -2 hh, -1 h, 0 int or long, 8 a 64-bit argument. */
        if (format[si] == 'h') {
            size = -1;
            if (format[++si] == 'h') {
                size = -2;
                si++;
            }
        } else if (format[si] == 'l') {
            if (format[++si] == 'l') {
                size = 8;
                si++;
            }
        } else if (format[si] == 'j') {
            size = 8;
            si++;
        } else if (format[si] == 'L') {
            /* long double has the representation of double on the targets with
             * floating point.
             */
            si++;
        } else if (format[si] == 'z' || format[si] == 't') {
            if (__ptr_width == 8)
                size = 8;
            si++;
        }

        conv = format[si];
        if (!conv)
            break;
        si++;

        switch (conv) {
        case 'd':
        case 'i':
        case 'u':
        case 'o':
        case 'x':
        case 'X':
            if (size == 8) {
                if (__ptr_width == 4 && ((named + slot) & 1))
                    slot++;
                lo = var_args[slot];
                hi = var_args[slot + 1];
                slot += 2;
            } else {
                int v = var_args[slot];

                slot += VA_INT_STEP;
                if (size == -2)
                    v = conv == 'd' || conv == 'i' ? (signed char) v : v & 0xff;
                else if (size == -1)
                    v = conv == 'd' || conv == 'i' ? (short) v : v & 0xffff;
                lo = v;
                hi = (conv == 'd' || conv == 'i') && v < 0 ? 0xffffffff : 0;
            }
            __format_int(fmtbuf, lo, hi, conv, flags, width, precision);
            break;
#if defined(__riscv) && defined(__SHECC_FLOATING__) /* a program uses them */
        case 'f':
        case 'F':
        case 'e':
        case 'E':
        case 'g':
        case 'G':
        case 'a':
        case 'A':
            if (__ptr_width == 4 && ((named + slot) & 1))
                slot++;
            lo = var_args[slot];
            hi = var_args[slot + 1];
            slot += 2;
            __format_float(fmtbuf, lo, hi, conv, flags, width, precision);
            break;
#endif
        case 'p':
            /* A pointer occupies VA_INT_STEP int-sized slots, so on an LP64
             * target the second one carries the high word. A null pointer is
             * spelled "(nil)", as glibc does.
             */
            lo = var_args[slot];
            hi = VA_INT_STEP > 1 ? var_args[slot + 1] : 0;
            slot += VA_INT_STEP;
            if (lo || hi)
                __format_int(fmtbuf, lo, hi, 'p', flags & __FMT_LEFT, width,
                             -1);
            else
                __format_str(fmtbuf, "(nil)", 5, flags, width);
            break;
        case 'c': {
            char ch = (char) var_args[slot];

            slot += VA_INT_STEP;
            __format_str(fmtbuf, &ch, 1, flags, width);
            break;
        }
        case 's': {
            /* A precision bounds the characters read, so the array need not be
             * null-terminated (C99 7.19.6.1p8).
             */
            char *str = var_args_p[slot / VA_INT_STEP];
            int length = 0;

            slot += VA_INT_STEP;
            if (!str)
                str = "(null)";
            while ((precision < 0 || length < precision) && str[length])
                length++;
            __format_str(fmtbuf, str, length, flags, width);
            break;
        }
        case 'n': {
            /* Store the count of characters written so far. */
            int *count = (int *) var_args_p[slot / VA_INT_STEP];

            slot += VA_INT_STEP;
            if (size == -2)
                *(char *) count = fmtbuf->len;
            else if (size == -1)
                *(short *) count = fmtbuf->len;
            else {
                count[0] = fmtbuf->len;
                if (size == 8)
                    count[1] = 0;
            }
            break;
        }
        case '%':
            __fmtbuf_write_char(fmtbuf, '%');
            break;
        default:
            /* An unknown conversion is written as it stands. */
            __fmtbuf_write_char(fmtbuf, '%');
            __fmtbuf_write_char(fmtbuf, conv);
            break;
        }
    }

    /* If n is still greater than 0, set the null character. */
    if (fmtbuf->n)
        fmtbuf->buf[0] = 0;
}

int __write_fmt(int fd, const char *str, int *var_args, int named)
{
    char buffer[FMT_BUF_LEN];
    fmtbuf_t fmtbuf;

    fmtbuf.buf = buffer;
    fmtbuf.n = FMT_BUF_LEN;
    fmtbuf.len = 0;
    __format_to_buf(&fmtbuf, str, var_args, named);

    /* len counts what the conversion would have produced, not what fit. */
    int len = fmtbuf.len;
    if (len < FMT_BUF_LEN)
        return __syscall(__syscall_write, fd, buffer, len);

    /* Longer than the staging buffer. Format it again into one that holds it,
     * rather than writing a silently truncated line. Re-reading var_args is
     * safe: __format_to_buf() only reads it.
     */
    char *wide = malloc(len + 1);

    if (!wide)
        return __syscall(__syscall_write, fd, buffer, FMT_BUF_LEN - 1);

    fmtbuf.buf = wide;
    fmtbuf.n = len + 1;
    fmtbuf.len = 0;
    __format_to_buf(&fmtbuf, str, var_args, named);

    int written = __syscall(__syscall_write, fd, wide, fmtbuf.len);

    free(wide);
    return written;
}

int printf(const char *str, ...)
{
    return __write_fmt(1, str, &str + 1, 1);
}

int sprintf(char *buffer, const char *str, ...)
{
    fmtbuf_t fmtbuf;

    fmtbuf.buf = buffer;
    fmtbuf.n = INT_MAX;
    fmtbuf.len = 0;
    __format_to_buf(&fmtbuf, str, &str + 1, 2);
    return fmtbuf.len;
}

int snprintf(char *buffer, int n, const char *str, ...)
{
    fmtbuf_t fmtbuf;

    fmtbuf.buf = buffer;
    fmtbuf.n = n;
    fmtbuf.len = 0;
    __format_to_buf(&fmtbuf, str, &str + 1, 3);
    return fmtbuf.len;
}

int __free_all(void);

int fprintf(FILE *stream, const char *str, ...)
{
    return __write_fmt(stream, str, &str + 1, 2);
}

int fflush(FILE *stream)
{
    /* shecc's libc performs no user-space buffering. */
    return 0;
}

void exit(int exit_code)
{
    __free_all();
    __syscall(__syscall_exit, exit_code);
}

void abort(void)
{
    printf("Abnormal program termination\n");
    exit(-1);
}

/* C99 7.2.1.1 has the message name the expression, the source file, the line
 * and the enclosing function.
 */
void __assert_fail(const char *expr,
                   const char *file,
                   unsigned int line,
                   const char *function)
{
    fprintf(stderr, "Assertion failed: %s, function %s, file %s, line %d\n",
            expr, function, file, line);
    abort();
}

FILE *fopen(const char *filename, const char *mode)
{
    int fd;

    if (!strcmp(mode, "w") || !strcmp(mode, "wb")) {
        /* Flags below are O_WRONLY | O_CREAT | O_TRUNC. Without O_TRUNC,
         * writing a shorter file over a longer one leaves the old tail in place
         * -- which turns a rebuilt executable into the new image followed by a
         * fragment of the previous one.
         *
         * "wb" writes an executable and opens 0775; "w" writes text, which has
         * no business being executable, and opens 0666 before the umask.
         */
        int perm = 0x1b6;

        if (!strcmp(mode, "wb"))
            perm = 0x1fd;
#if defined(__riscv) || defined(__aarch64__)
        /* FIXME: mode not work currently in RISC-V */
        fd = __syscall(__syscall_openat, -100, filename, 577, perm);
#else
        fd = __syscall(__syscall_open, filename, 577, perm);
#endif
    } else if (!strcmp(mode, "r") || !strcmp(mode, "rb")) {
#if defined(__riscv) || defined(__aarch64__)
        fd = __syscall(__syscall_openat, -100, filename, 0, 0);
#else
        fd = __syscall(__syscall_open, filename, 0, 0);
#endif
    } else
        return NULL;

    /* open(2) reports failure as a negative errno rather than as NULL, so a
     * caller's "if (!fp)" would sail straight past it. Fold it into NULL here
     * and every call site gets the standard test for free.
     */
    if (fd < 0)
        return NULL;
    return (FILE *) fd;
}

int fclose(FILE *stream)
{
    if (__syscall(__syscall_close, stream) < 0)
        return -1;
    return 0;
}

int chmod(const char *filename, int mode)
{
#if defined(__riscv) || defined(__aarch64__)
    /* sys_fchmodat takes (dirfd, filename, mode); AT_FDCWD is -100. */
    return __syscall(__syscall_fchmodat, -100, filename, mode);
#else
    return __syscall(__syscall_chmod, filename, mode);
#endif
}

/* Read a byte from file descriptor. So the return value is either in the range
 * of 0 to 127 for the character, or -1 on the end of file.
 */
int fgetc(FILE *stream)
{
    int buf = 0, r = __syscall(__syscall_read, stream, &buf, 1);
    if (r < 1)
        return -1;
    return buf;
}

char *fgets(char *str, int n, FILE *stream)
{
    int i;
    for (i = 0; i < n - 1; i++) {
        int c = fgetc(stream);
        if (c == -1) {
            if (i == 0)
                /* EOF on first char */
                return NULL;
            /* EOF in the middle */
            str[i] = 0;
            return str;
        }
        /* Use explicit cast for clarity */
        str[i] = (char) c;

        if (c == '\n') {
            str[i + 1] = 0;
            return str;
        }
    }
    str[i] = 0;
    return str;
}

int fputc(int c, FILE *stream)
{
    if (__syscall(__syscall_write, stream, &c, 1) < 0)
        return -1;
    return c;
}

int fseek(FILE *stream, int offset, int whence)
{
    /* RV32 has only _llseek, which splits the offset and returns the result
     * through a pointer. Every other target takes (fd, offset, whence)
     * directly. lib/c.h rejects an architecture that is neither.
     */
#if defined(__riscv)
    long long position;
    return __syscall(__syscall_lseek, stream, offset < 0 ? -1 : 0, offset,
                     &position, whence) < 0;
#else
    return __syscall(__syscall_lseek, stream, offset, whence) < 0;
#endif
}

int ftell(FILE *stream)
{
    /* See fseek(): only RV32 needs the split-offset _llseek form. */
#if defined(__riscv)
    long long result;
    if (__syscall(__syscall_lseek, stream, 0, 0, &result, SEEK_CUR) < 0)
        return -1;
    return (int) result;
#else
    return __syscall(__syscall_lseek, stream, 0, SEEK_CUR);
#endif
}

#define CHUNK_SIZE_FREED_MASK 1
#define CHUNK_SIZE_SZ_MASK 0xFFFFFFFE
#define CHUNK_GET_SIZE(size) (size & CHUNK_SIZE_SZ_MASK)
#define IS_CHUNK_GET_FREED(size) (size & CHUNK_SIZE_FREED_MASK)

typedef struct __chunk {
    struct __chunk *next, *prev;
    int size;
} chunk_t;

void chunk_set_freed(chunk_t *chunk)
{
    chunk->size |= CHUNK_SIZE_FREED_MASK;
}

void chunk_clear_freed(chunk_t *chunk)
{
    chunk->size &= CHUNK_SIZE_SZ_MASK;
}

int __align_up(int size)
{
    return ALIGN_UP(size, PAGESIZE);
}

/* The raw mmap2 system call reports failure as -errno, -4095 to -1, not the -1
 * of libc's wrapper. Success is always page aligned and those values never are,
 * so the low bits alone tell them apart on every word size.
 */
#define __mmap_failed(addr) (((int) (addr) & (PAGESIZE - 1)) != 0)

chunk_t *__alloc_head;
chunk_t *__alloc_tail;

/* Freed chunks, binned by size and linked through next. Every chunk is a whole
 * number of pages, so the chunks in one bin are all the same size and the first
 * non-empty bin at or above a request holds its best fit. A single list kept
 * every freed chunk, so a program that frees as it goes scanned all of them on
 * every allocation. Chunks are never split, so a request takes nothing twice
 * its size or more, and chunks too large for a bin go back to the kernel.
 */
#define __FREE_BIN_PAGES 128
chunk_t *__free_bins[__FREE_BIN_PAGES];

int __free_bin(int size)
{
    return size / PAGESIZE;
}

void *malloc(int size)
{
    /* Rounding up to MIN_ALIGNMENT and then to whole pages must not wrap. */
    if (size <= 0 ||
        size > INT_MAX - PAGESIZE - MIN_ALIGNMENT - (int) sizeof(chunk_t))
        return NULL;

    int flags = 34; /* MAP_PRIVATE (0x02) | MAP_ANONYMOUS (0x20) */
    int prot = 3;   /* PROT_READ (0x01) | PROT_WRITE (0x02) */

    /* Align size to MIN_ALIGNMENT */
    size = ALIGN_UP(size, MIN_ALIGNMENT);

    if (!__alloc_head) {
        chunk_t *tmp = (chunk_t *) __syscall(__syscall_mmap2, NULL,
                                             __align_up(sizeof(chunk_t)), prot,
                                             flags, -1, 0);
        if (__mmap_failed(tmp))
            return NULL;
        __alloc_head = tmp;
        __alloc_tail = tmp;
        __alloc_head->next = NULL;
        __alloc_head->prev = NULL;
        __alloc_head->size = 0;
    }

    int needed = __align_up(sizeof(chunk_t) + size);
    int bin = __free_bin(needed);
    int last = bin * 2 < __FREE_BIN_PAGES ? bin * 2 : __FREE_BIN_PAGES;
    chunk_t *allocated = NULL;

    for (; bin < last; bin++) {
        if (__free_bins[bin]) {
            allocated = __free_bins[bin];
            __free_bins[bin] = allocated->next;
            break;
        }
    }

    if (!allocated) {
        allocated = (chunk_t *) __syscall(__syscall_mmap2, NULL, needed, prot,
                                          flags, -1, 0);
        if (__mmap_failed(allocated))
            return NULL;
        allocated->size = needed;
    }

    /* Add to allocation list */
    __alloc_tail->next = allocated;
    allocated->prev = __alloc_tail;
    __alloc_tail = allocated;
    __alloc_tail->next = NULL;
    __alloc_tail->size = allocated->size;
    chunk_clear_freed(__alloc_tail);

    void *ptr = (void *) (__alloc_tail + 1);
    return ptr;
}

void *calloc(int n, int size)
{
    /* Check for overflow before multiplication */
    if (!n || !size)
        return NULL;
    if (n > INT_MAX / size)
        return NULL; /* Overflow protection */

    int total = n * size;
    char *p = malloc(total);

    if (!p)
        return NULL;

    return memset(p, 0, total);
}

void __rfree(void *ptr, int size)
{
    if (!ptr)
        return;
    __syscall(__syscall_munmap, ptr, size);
}

int __free_all(void)
{
    chunk_t *cur;
    chunk_t *rel;
    int size;

    /* release the freed chunks */
    for (int bin = 0; bin < __FREE_BIN_PAGES; bin++) {
        cur = __free_bins[bin];
        while (cur) {
            rel = cur;
            cur = cur->next;
            size = CHUNK_GET_SIZE(rel->size);
            __rfree(rel, size);
        }
        __free_bins[bin] = NULL;
    }

    if (__alloc_head && __alloc_head->next) {
        cur = __alloc_head->next;
        /* release chunks which not be free */
        while (cur) {
            rel = cur;
            cur = cur->next;
            rel->next = NULL;
            rel->prev = NULL;
            size = CHUNK_GET_SIZE(rel->size);
            __rfree(rel, size);
        }
    }
    return 0;
}

void free(void *ptr)
{
    if (!ptr)
        return;

    char *__ptr = (char *) ptr;
    chunk_t *cur = (chunk_t *) (__ptr - sizeof(chunk_t));
    if (IS_CHUNK_GET_FREED(cur->size)) {
        printf("free(): double free detected\n");
        abort();
    }

    chunk_t *prev = NULL;
    if (cur->prev) {
        prev = cur->prev;
        prev->next = cur->next;
    } else {
        __alloc_head = cur->next;
    }

    if (cur->next) {
        chunk_t *next = cur->next;
        next->prev = cur->prev;
    } else {
        if (prev)
            prev->next = NULL;
        __alloc_tail = prev;
    }

    int size = CHUNK_GET_SIZE(cur->size);
    int bin = __free_bin(size);
    if (bin >= __FREE_BIN_PAGES) {
        __rfree(cur, size);
        return;
    }

    /* Most recently freed first, so equal-sized chunks are reused in that order
     * as before.
     */
    cur->next = __free_bins[bin];
    chunk_set_freed(cur);
    __free_bins[bin] = cur;
}

/* Prefix each VLA allocation with its extent so large mmap allocations and
 * ordinary heap allocations can be released through the same generated call.
 */
void *__shecc_vla_alloc(__vla_size_t size)
{
    __vla_size_t header = MIN_ALIGNMENT;
    __vla_size_t total = size + header;
    __vla_size_t *base;

    if (total < size)
        return NULL;
    if (total <= INT_MAX)
        base = malloc((int) total);
    else {
        base = (__vla_size_t *) __syscall(__syscall_mmap2, NULL, total, 3, 34,
                                          -1, 0);
        if (__mmap_failed(base))
            return NULL;
    }
    if (!base)
        return NULL;
    *base = total;
    return (char *) base + MIN_ALIGNMENT;
}

void __shecc_vla_free(void *ptr)
{
    __vla_size_t *base;
    __vla_size_t total;

    if (!ptr)
        return;
    base = (__vla_size_t *) ((char *) ptr - MIN_ALIGNMENT);
    total = *base;
    if (total <= INT_MAX)
        free(base);
    else
        __syscall(__syscall_munmap, base, total);
}

/* clock_gettime's number differs per target, and so does the width of its
 * timespec: 32-bit ARM keeps the two 32-bit words, every other target (RV32
 * through its 64-bit-time call) fills two 64-bit ones.
 */
#if defined(__arm__)
#define __syscall_clock_gettime 263
#elif defined(__riscv)
#define __syscall_clock_gettime 403
#elif defined(__aarch64__)
#define __syscall_clock_gettime 113
#else
#define __syscall_clock_gettime 228
#endif

/* Read clock @id into @sec and @nsec; return 0 when the kernel refuses. */
static int __read_clock(int id, long long *sec, long long *nsec)
{
#if defined(__arm__)
    int ts[2];
#else
    long long ts[2];
#endif

    if (__syscall(__syscall_clock_gettime, id, ts) != 0)
        return 0;
    *sec = ts[0];
    *nsec = ts[1];
    return 1;
}

time_t time(time_t *t)
{
    long long sec, nsec;
    time_t now = -1;

    if (__read_clock(0, &sec, &nsec) && (long long) (time_t) sec == sec)
        now = (time_t) sec;
    if (t)
        *t = now;
    return now;
}

/* CPU time of the process, in microseconds: CLOCKS_PER_SEC is 1000000. */
clock_t clock(void)
{
    long long sec, nsec;

    if (!__read_clock(2, &sec, &nsec))
        return -1;
    return (clock_t) (sec * 1000000 + nsec / 1000);
}

/* Days from 1970-01-01 to the civil date, valid for any proleptic Gregorian
 * year (Hinnant's algorithm), with the month 1..12 and the year unshifted.
 */
static long long __days_from_civil(long long y, int m, int d)
{
    long long era, yoe, doy, doe;

    if (m <= 2)
        y--;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static struct tm __tm_buf;

struct tm *gmtime(const time_t *t)
{
    long long secs = *t, days, rem, era, doe, yoe, doy, mp, y;
    int m, d;

    days = secs / 86400;
    rem = secs % 86400;
    if (rem < 0) {
        rem += 86400;
        days--;
    }
    __tm_buf.tm_hour = (int) (rem / 3600);
    __tm_buf.tm_min = (int) (rem % 3600 / 60);
    __tm_buf.tm_sec = (int) (rem % 60);
    __tm_buf.tm_wday = (int) ((days + 4) % 7);
    if (__tm_buf.tm_wday < 0)
        __tm_buf.tm_wday += 7;

    days += 719468;
    era = (days >= 0 ? days : days - 146096) / 146097;
    doe = days - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    d = (int) (doy - (153 * mp + 2) / 5 + 1);
    m = (int) (mp < 10 ? mp + 3 : mp - 9);
    if (m <= 2)
        y++;
    __tm_buf.tm_year = (int) (y - 1900);
    __tm_buf.tm_mon = m - 1;
    __tm_buf.tm_mday = d;
    __tm_buf.tm_yday =
        (int) (__days_from_civil(y, m, d) - __days_from_civil(y, 1, 1));
    __tm_buf.tm_isdst = 0;
    __tm_buf.__tm_gmtoff = 0;
    __tm_buf.__tm_zone = "UTC";
    return &__tm_buf;
}

/* There is no timezone database: local time is UTC. */
struct tm *localtime(const time_t *t)
{
    return gmtime(t);
}

/* Normalise the broken-down time in place and return it as seconds, UTC. */
time_t mktime(struct tm *tm)
{
    long long mon = tm->tm_mon, year = tm->tm_year + 1900LL, secs;
    time_t result;

    year += mon / 12;
    mon %= 12;
    if (mon < 0) {
        mon += 12;
        year--;
    }
    secs = (__days_from_civil(year, (int) mon + 1, 1) + tm->tm_mday - 1) *
               86400LL +
           tm->tm_hour * 3600LL + tm->tm_min * 60LL + tm->tm_sec;
    result = (time_t) secs;
    if ((long long) result != secs)
        return (time_t) -1; /* not representable in a 32-bit time_t */
    *tm = *gmtime(&result);
    return result;
}

#if defined(__riscv)
/* The functions of <math.h> and the floating ones of <stdlib.h>, for the target
 * whose compiler has floating types.
 *
 * Where one double is not enough to round well, a value is an unevaluated sum
 * of two: the head is returned, and the tail, below half a unit in the last
 * place of the head, goes through a pointer. Most results are then within one
 * unit in the last place. The coefficients are those of the Taylor series, or
 * for __m_erfcx_series() of a polynomial fit, computed with exact arithmetic.
 * They stand in the code and not in tables, because a program carries every
 * table of its library, but only the functions it uses.
 *
 * Exceptional arguments give the IEEE 754 result. There is no errno.
 */
typedef union {
    double value;
    unsigned long long bits;
} __m_double_t;

typedef union {
    float value;
    unsigned int bits;
} __m_float_t;

#define __M_SIGN 0x8000000000000000ULL
#define __M_INFINITY 0x7ff0000000000000ULL
#define __M_FRACTION 0xfffffffffffffULL
#define __M_TWO_52 4503599627370496.0

unsigned long long __m_bits(double x)
{
    __m_double_t u;

    u.value = x;
    return u.bits;
}

double __m_from_bits(unsigned long long bits)
{
    __m_double_t u;

    u.bits = bits;
    return u.value;
}

/* The biased exponent. */
int __m_exponent(double x)
{
    return (int) (__m_bits(x) >> 52) & 2047;
}

/* 2^n for -1022 <= n <= 1023. */
double __m_power_of_two(int n)
{
    return __m_from_bits((unsigned long long) (n + 1023) << 52);
}

double __math_fabs(double x)
{
    return __m_from_bits(__m_bits(x) & ~__M_SIGN);
}

double __math_copysign(double x, double y)
{
    return __m_from_bits((__m_bits(x) & ~__M_SIGN) | (__m_bits(y) & __M_SIGN));
}

double __math_nan(const char *tag)
{
    return tag ? __m_from_bits(0x7ff8000000000000ULL) : 0;
}

int __isnan(double x)
{
    return x != x;
}

int __isinf(double x)
{
    return (__m_bits(x) & ~__M_SIGN) == __M_INFINITY;
}

int __finite(double x)
{
    return __m_exponent(x) != 2047;
}

int __signbit(double x)
{
    return (int) (__m_bits(x) >> 63);
}

int __fpclassify(double x)
{
    if (__m_exponent(x) == 2047)
        return __isnan(x) ? 0 : 1;
    if (x == 0)
        return 2;
    return __m_exponent(x) ? 4 : 3;
}

int __fpclassifyf(float x)
{
    /* A subnormal float is a normal double. */
    return x != 0 && __m_exponent(x) < 1023 - 126 ? 3 : __fpclassify(x);
}

/* Pairs of doubles. The two basic operations are exact. */
double __m_two_sum(double a, double b, double *tail)
{
    double sum = a + b, part = sum - a;

    *tail = (a - (sum - part)) + (b - part);
    return sum;
}

double __m_two_product(double a, double b, double *tail)
{
    double product = a * b, scaled = a * 134217729.0;
    double a_high = scaled - (scaled - a), a_low = a - a_high;

    scaled = b * 134217729.0;
    double b_high = scaled - (scaled - b), b_low = b - b_high;

    *tail = ((a_high * b_high - product) + a_high * b_low + a_low * b_high) +
            a_low * b_low;
    return product;
}

/* The same as __m_two_sum() when @a is not the smaller. */
double __m_renormalize(double a, double b, double *tail)
{
    double sum = a + b;

    *tail = b - (sum - a);
    return sum;
}

double __m_add(double a, double a_tail, double b, double b_tail, double *tail)
{
    double error, error2;
    double sum = __m_two_sum(a, b, &error);
    double low = __m_two_sum(a_tail, b_tail, &error2);

    sum = __m_renormalize(sum, error + low, &error);
    return __m_renormalize(sum, error + error2, tail);
}

double __m_multiply(double a,
                    double a_tail,
                    double b,
                    double b_tail,
                    double *tail)
{
    double error, product = __m_two_product(a, b, &error);

    return __m_renormalize(product, error + (a * b_tail + a_tail * b), tail);
}

double __m_divide(double a,
                  double a_tail,
                  double b,
                  double b_tail,
                  double *tail)
{
    double error, quotient = a / b;
    double product = __m_two_product(quotient, b, &error);
    double rest = ((a - product) - error + a_tail - quotient * b_tail) / b;

    return __m_renormalize(quotient, rest, tail);
}

double __m_square_root(double a, double a_tail, double *tail)
{
    double error, root = __builtin_sqrt(a), product;

    if (root == 0) {
        *tail = 0;
        return 0;
    }
    product = __m_two_product(root, root, &error);
    return __m_renormalize(
        root, ((a - product) - error + a_tail) / (root + root), tail);
}

double __math_sqrt(double x)
{
    return __builtin_sqrt(x);
}

/* Rounding to an integer. */
double __math_trunc(double x)
{
    unsigned long long bits = __m_bits(x);
    int exponent = __m_exponent(x) - 1023;

    if (exponent >= 52)
        return __m_exponent(x) == 2047 ? x + x : x;
    if (exponent < 0)
        return __m_from_bits(bits & __M_SIGN);
    return __m_from_bits(bits & ~(__M_FRACTION >> exponent));
}

double __math_floor(double x)
{
    double whole = __math_trunc(x);

    return whole > x ? whole - 1 : whole;
}

double __math_ceil(double x)
{
    double whole = __math_trunc(x);

    return whole < x ? __math_copysign(whole + 1, x) : whole;
}

double __math_round(double x)
{
    double whole = __math_trunc(x);

    if (__math_fabs(x - whole) >= 0.5)
        whole += __math_copysign(1, x);
    return whole;
}

/* To nearest, ties to even, as the arithmetic itself rounds. */
double __math_rint(double x)
{
    double limit = __math_copysign(__M_TWO_52, x);

    if (!(__math_fabs(x) < __M_TWO_52))
        return x + 0;
    return __math_copysign((x + limit) - limit, x);
}

double __math_nearbyint(double x)
{
    return __math_rint(x);
}

long __math_lrint(double x)
{
    return (long) __math_rint(x);
}

long long __math_llrint(double x)
{
    return (long long) __math_rint(x);
}

long __math_lround(double x)
{
    return (long) __math_round(x);
}

long long __math_llround(double x)
{
    return (long long) __math_round(x);
}

/* Taking numbers apart and putting them together. */
double __math_frexp(double x, int *exponent)
{
    int biased = __m_exponent(x);

    *exponent = 0;
    if (biased == 2047 || x == 0)
        return x + x;
    if (!biased) {
        x *= 18014398509481984.0; /* 2^54 */
        *exponent = -54;
        biased = __m_exponent(x);
    }
    *exponent += biased - 1022;
    return __m_from_bits((__m_bits(x) & (__M_SIGN | __M_FRACTION)) |
                         (1022ULL << 52));
}

/* Scaling down in two steps would round twice, so the first stops 53 places
 * above the subnormal numbers.
 */
double __math_scalbn(double x, int n)
{
    for (int i = 0; i < 2 && n > 1023; i++) {
        x *= __m_power_of_two(1023);
        n -= 1023;
    }
    for (int i = 0; i < 2 && n < -1022; i++) {
        x *= __m_power_of_two(-969);
        n += 969;
    }
    if (n > 1023)
        n = 1023;
    if (n < -1022)
        n = -1022;
    return x * __m_power_of_two(n);
}

double __math_scalbln(double x, long n)
{
    return __math_scalbn(x, (int) n);
}

double __math_ldexp(double x, int n)
{
    return __math_scalbn(x, n);
}

int __math_ilogb(double x)
{
    int exponent;

    if (x == 0)
        return -2147483647;
    if (!__finite(x))
        return 2147483647;
    __math_frexp(x, &exponent);
    return exponent - 1;
}

double __math_logb(double x)
{
    if (x == 0)
        return -1 / __math_fabs(x);
    if (!__finite(x))
        return x * x;
    return __math_ilogb(x);
}

double __math_modf(double x, double *whole)
{
    *whole = __math_trunc(x);
    return __math_copysign(__isinf(x) ? 0 : x - *whole, x);
}

double __math_nextafter(double x, double y)
{
    unsigned long long bits = __m_bits(x);

    if (x != x || y != y)
        return x + y;
    if (x == y)
        return y;
    if (x == 0)
        return __math_copysign(__m_from_bits(1), y);
    return __m_from_bits((x < y) == (x > 0) ? bits + 1 : bits - 1);
}

double __math_fdim(double x, double y)
{
    if (x != x || y != y)
        return x + y;
    return x > y ? x - y : 0;
}

double __math_fmax(double x, double y)
{
    if (x != x)
        return y;
    if (y != y)
        return x;
    if (x == y)
        return __signbit(x) ? y : x;
    return x > y ? x : y;
}

double __math_fmin(double x, double y)
{
    if (x != x)
        return y;
    if (y != y)
        return x;
    if (x == y)
        return __signbit(x) ? x : y;
    return x < y ? x : y;
}

/* Reduce |x| modulo |y| by long division on the significands, which is exact.
 * The low bits of the quotient go to @quotient.
 */
double __m_modulo(double x, double y, unsigned int *quotient)
{
    unsigned long long a, b;
    int a_exponent, b_exponent;

    a = (unsigned long long) __math_scalbn(__math_frexp(x, &a_exponent), 53);
    b = (unsigned long long) __math_scalbn(__math_frexp(y, &b_exponent), 53);
    *quotient = 0;
    if (a_exponent < b_exponent)
        return x;
    for (;; a_exponent--) {
        *quotient <<= 1;
        if (a >= b) {
            a -= b;
            *quotient |= 1;
        }
        if (a_exponent == b_exponent)
            break;
        a <<= 1;
    }
    return __math_scalbn((double) a, b_exponent - 53);
}

double __math_fmod(double x, double y)
{
    unsigned int quotient;

    if (!__finite(x) || y != y || y == 0)
        return (x * y) / (x * y);
    if (__isinf(y) || x == 0)
        return x;
    return __math_copysign(
        __m_modulo(__math_fabs(x), __math_fabs(y), &quotient), x);
}

double __math_remquo(double x, double y, int *quotient)
{
    unsigned int count;
    double rest, size = __math_fabs(y);

    *quotient = 0;
    if (!__finite(x) || y != y || y == 0)
        return (x * y) / (x * y);
    if (__isinf(y) || x == 0)
        return x;
    rest = __m_modulo(__math_fabs(x), size, &count);

    /* Compare with half of @y without rounding: size - rest is exact when it
     * matters, and so is twice a rest that is not large.
     */
    double other = size - rest;
    if (rest > other || (rest == other && (count & 1))) {
        rest = -other;
        count++;
    }
    count &= 0x7fffffff;
    *quotient = __signbit(x) != __signbit(y) ? -(int) count : (int) count;
    if (rest == 0)
        return __math_copysign(0, x);
    return __signbit(x) ? -rest : rest;
}

double __math_remainder(double x, double y)
{
    int quotient;

    return __math_remquo(x, y, &quotient);
}

/* x * y + z with one rounding. The product of two significands and the aligned
 * addend are 128-bit integers; bits shifted out leave a mark in the last one,
 * and the sum is rounded only where the result has its last place.
 */
double __math_fma(double x, double y, double z)
{
    unsigned long long a, b, high, low, middle, z_high, z_low, sign, z_sign;
    int exponent, z_exponent, shift;

    if (!__finite(x) || !__finite(y) || x == 0 || y == 0)
        return x * y + z;
    if (!__finite(z))
        return z + z;
    if (z == 0) {
        /* The product alone, still to be rounded once, decides. */
        z = __math_copysign(0, z);
    }
    sign = (__m_bits(x) ^ __m_bits(y)) & __M_SIGN;
    z_sign = __m_bits(z) & __M_SIGN;
    a = (unsigned long long) __math_scalbn(
        __math_fabs(__math_frexp(x, &exponent)), 53);
    b = (unsigned long long) __math_scalbn(__math_fabs(__math_frexp(y, &shift)),
                                           53);
    exponent += shift - 106;

    low = (a & 0xffffffff) * (b & 0xffffffff);
    middle = (a >> 32) * (b & 0xffffffff) + (low >> 32);
    high = (a >> 32) * (b >> 32) + (middle >> 32);
    middle = (middle & 0xffffffff) + (a & 0xffffffff) * (b >> 32);
    high += middle >> 32;
    low = (middle << 32) | (low & 0xffffffff);

    /* The product has at most 106 bits: leave two above it for the sum. */
    high = (high << 20) | (low >> 44);
    low <<= 20;
    exponent -= 20;

    z_low = 0;
    z_high = (unsigned long long) __math_scalbn(
        __math_fabs(__math_frexp(z, &z_exponent)), 53);
    z_exponent -= 53 + 64;
    z_high <<= 9;
    z_exponent -= 9;
    if (z != 0) {
        /* Shift the number of the smaller exponent right. */
        shift = z_exponent - exponent;
        if (shift < 0) {
            shift = -shift;
            if (shift >= 128) {
                z_low = 1;
                z_high = 0;
            } else if (shift >= 64) {
                shift -= 64;
                z_low = (z_high >> shift) |
                        (shift && (z_high << (64 - shift)) != 0);
                z_high = 0;
            } else {
                z_low = z_high << (64 - shift);
                z_high >>= shift;
            }
        } else if (shift > 0) {
            exponent = z_exponent;
            if (shift >= 128) {
                low = 1;
                high = 0;
            } else if (shift >= 64) {
                middle = low;
                shift -= 64;
                low = (high >> shift) |
                      (middle != 0 || (shift && (high << (64 - shift)) != 0));
                high = 0;
            } else {
                middle = low << (64 - shift);
                low = (low >> shift) | (high << (64 - shift)) | (middle != 0);
                high >>= shift;
            }
        }
        if (sign == z_sign) {
            low += z_low;
            high += z_high + (low < z_low);
        } else {
            if (high < z_high || (high == z_high && low < z_low)) {
                middle = high;
                high = z_high;
                z_high = middle;
                middle = low;
                low = z_low;
                z_low = middle;
                sign = z_sign;
            }
            high -= z_high + (low < z_low);
            low -= z_low;
            if (!high && !low)
                return 0;
        }
    }

    /* Bring the leading bit to the top, then keep 55 bits and a mark. */
    if (!high) {
        high = low;
        low = 0;
        exponent -= 64;
    }
    for (shift = 0; !(high >> 63); shift++)
        high <<= 1;
    if (shift) {
        high |= low >> (64 - shift);
        low <<= shift;
        exponent -= shift;
    }
    exponent += 64;

    /* The number is high * 2^exponent. A subnormal result has fewer bits. */
    shift = 11;
    if (exponent + 11 < -1074)
        shift = -1074 - exponent;
    if (shift > 64)
        return __math_copysign(0, sign ? -1.0 : 1.0) +
               (sign ? -__m_from_bits(1) : __m_from_bits(1)) * 0.25;
    middle = shift == 64 ? 0 : high >> shift;
    a = high << (64 - shift);
    if (a > __M_SIGN || (a == __M_SIGN && (low || (middle & 1))))
        middle++;
    a = __m_bits(__math_scalbn((double) middle, exponent + shift));
    return __m_from_bits(a | sign);
}

/* Exponentials. Return q and set @n so that e^(x + x_tail) = 2^n * (1 + q),
 * with |q| < 0.42.
 */
double __m_exp_series(double x)
{
    double sum = 1.1470745597729725e-11;

    sum = sum * x + 1.6059043836821613e-10;
    sum = sum * x + 2.08767569878681e-09;
    sum = sum * x + 2.505210838544172e-08;
    sum = sum * x + 2.755731922398589e-07;
    sum = sum * x + 2.7557319223985893e-06;
    sum = sum * x + 2.48015873015873e-05;
    sum = sum * x + 0.0001984126984126984;
    sum = sum * x + 0.001388888888888889;
    sum = sum * x + 0.008333333333333333;
    sum = sum * x + 0.041666666666666664;
    sum = sum * x + 0.16666666666666666;
    return sum;
}

double __m_exp_part(double x, double x_tail, double *tail, int *n)
{
    double k, r, r_tail, error, square, square_tail;

    /* The first part of log(2) has 32 bits, so its multiples are exact. */
    k = __math_rint(x * 1.4426950408889634);
    r = __m_two_sum(x, -k * 0.6931471803691238, &r_tail);
    square = __m_two_product(-k, 1.9082149292705877e-10, &error);
    r = __m_add(r, r_tail, square, error, &r_tail);
    r = __m_renormalize(r, r_tail + (x_tail - k * 1.1612227229362532e-26),
                        &r_tail);
    *n = (int) k;

    square = __m_two_product(r, r, &square_tail);
    square_tail =
        square_tail * 0.5 + r * r_tail + square * r * __m_exp_series(r);
    return __m_add(r, r_tail, square * 0.5, square_tail, tail);
}

/* e^(x + x_tail) * 2^scale */
double __m_exp_pair(double x, double x_tail, int scale)
{
    double q, tail, error;
    int n;

    if (x > 1000)
        return __m_power_of_two(1023) * 2;
    if (x < -1000)
        return 0;
    q = __m_exp_part(x, x_tail, &tail, &n);
    q = __m_two_sum(1, q, &error);
    return __math_scalbn(q + (error + tail), n + scale);
}

double __math_exp(double x)
{
    return x != x ? x : __m_exp_pair(x, 0, 0);
}

double __math_exp2(double x)
{
    double q, tail, error, whole;
    int n;

    if (x != x)
        return x;
    if (x > 1100)
        return __m_power_of_two(1023) * 2;
    if (x < -1100)
        return 0;
    whole = __math_rint(x);
    q = __m_two_product(x - whole, 0.6931471805599453, &tail);
    tail += (x - whole) * 2.3190468138462996e-17;
    q = __m_exp_part(q, tail, &tail, &n);
    q = __m_two_sum(1, q, &error);
    return __math_scalbn(q + (error + tail), n + (int) whole);
}

/* e^x - 1, for |x| < 60. */
double __m_expm1_pair(double x, double *tail)
{
    double q, q_tail, scale;
    int n;

    q = __m_exp_part(x, 0, &q_tail, &n);
    scale = __m_power_of_two(n);
    return __m_add(scale - 1, 0, q * scale, q_tail * scale, tail);
}

double __math_expm1(double x)
{
    double tail;

    if (x != x || __math_fabs(x) < 5e-17)
        return x;
    if (x > 50)
        return __math_exp(x);
    if (x < -50)
        return -1;
    return __m_expm1_pair(x, &tail);
}

/* Logarithms: log(x + x_tail) of a positive finite sum. */
double __m_log_series(double x)
{
    double sum = 0.037037037037037035;

    sum = sum * x + 0.04;
    sum = sum * x + 0.043478260869565216;
    sum = sum * x + 0.047619047619047616;
    sum = sum * x + 0.05263157894736842;
    sum = sum * x + 0.058823529411764705;
    sum = sum * x + 0.06666666666666667;
    sum = sum * x + 0.07692307692307693;
    sum = sum * x + 0.09090909090909091;
    sum = sum * x + 0.1111111111111111;
    sum = sum * x + 0.14285714285714285;
    return sum;
}

double __m_log_pair(double x, double x_tail, double *tail)
{
    double f, f_tail, g, g_tail, square, square_tail, sum, sum_tail;
    int n;

    /* Take out a power of two that leaves x between sqrt(1/2) and sqrt(2). */
    x = __math_frexp(x, &n);
    if (x < 0.70710678118654757) {
        x *= 2;
        n--;
    }
    x_tail = __math_scalbn(x_tail, -n);

    /* log(x) = 2 atanh(f), with f = (x - 1) / (x + 1). */
    f = __m_two_sum(x - 1, x_tail, &f_tail);
    g = __m_two_sum(x, 1, &g_tail);
    f = __m_divide(f, f_tail, g, g_tail + x_tail, &f_tail);
    square = __m_multiply(f, f_tail, f, f_tail, &square_tail);
    sum = __m_add(0.2, (-1.1102230246251566e-17),
                  square * __m_log_series(square), 0, &sum_tail);
    sum = __m_multiply(sum, sum_tail, square, square_tail, &sum_tail);
    sum = __m_add(0.3333333333333333, 1.850371707708594e-17, sum, sum_tail,
                  &sum_tail);
    sum = __m_multiply(sum, sum_tail, square, square_tail, &sum_tail);
    sum = __m_multiply(sum, sum_tail, f, f_tail, &sum_tail);
    f = __m_add(f, f_tail, sum, sum_tail, &f_tail);
    if (!n) {
        *tail = f_tail * 2;
        return f * 2;
    }
    g = __m_two_product(n, 1.9082149292705877e-10, &g_tail);
    g_tail += n * 1.1612227229362532e-26;
    g = __m_add(n * 0.6931471803691238, 0, g, g_tail, &g_tail);
    return __m_add(g, g_tail, f * 2, f_tail * 2, tail);
}

/* Whether the logarithm of @x is not an ordinary number, and then @result. */
int __m_log_special(double x, double *result)
{
    if (x > 0 && __finite(x))
        return 0;
    if (x == 0)
        *result = -1 / __math_fabs(x);
    else
        *result = x < 0 ? (x - x) / 0.0 : x;
    return 1;
}

double __math_log(double x)
{
    double result;

    return __m_log_special(x, &result) ? result : __m_log_pair(x, 0, &result);
}

double __math_log2(double x)
{
    double result, tail;

    if (__m_log_special(x, &result))
        return result;
    result = __m_log_pair(x, 0, &tail);
    return __m_multiply(result, tail, 1.4426950408889634,
                        2.0355273740931033e-17, &tail);
}

double __math_log10(double x)
{
    double result, tail;

    if (__m_log_special(x, &result))
        return result;
    result = __m_log_pair(x, 0, &tail);
    return __m_multiply(result, tail, 0.4342944819032518, 1.098319650216765e-17,
                        &tail);
}

double __math_log1p(double x)
{
    double result, tail;

    if (__math_fabs(x) < 5e-17)
        return x;
    if (x <= -1 || !(x < __m_power_of_two(1000)))
        return __math_log(x + 1);
    result = __m_two_sum(1, x, &tail);
    return __m_log_pair(result, tail, &tail);
}

double __math_pow(double x, double y)
{
    double size = __math_fabs(x), result, tail, error;
    double whole = __math_trunc(y);
    int odd = 0;

    if (y == 0 || x == 1)
        return 1;
    if (x != x || y != y)
        return x + y;
    if (whole == y && __math_fabs(y) < 9007199254740992.0)
        odd = __math_trunc(y * 0.5) * 2 != y;
    if (__isinf(y)) {
        if (size == 1)
            return 1;
        return (size > 1) == (y > 0) ? __math_fabs(y) : 0;
    }
    if (size == 0 || __isinf(x)) {
        result = (size == 0) == (y > 0) ? 0 : 1 / 0.0;
        return odd ? __math_copysign(result, x) : result;
    }
    if (x < 0 && whole != y)
        return (x - x) / 0.0;
    if (size == 1)
        return odd ? x : 1;
    if (__math_fabs(y) > 1e25)
        result = (size > 1) == (y > 0) ? 1 / 0.0 : 0;
    else {
        result = __m_log_pair(size, 0, &tail);
        if (__math_fabs(result * y) > 1000)
            result = result * y > 0 ? 1 / 0.0 : 0;
        else {
            tail *= y;
            result = __m_two_product(result, y, &error);
            result = __m_renormalize(result, error + tail, &tail);
            result = __m_exp_pair(result, tail, 0);
        }
    }
    return odd && x < 0 ? -result : result;
}

/* Hyperbolic functions, from e^x = 2^n * (1 + q) and its inverse. */
double __math_sinh(double x)
{
    double size = __math_fabs(x), e, tail, inverse, inverse_tail;

    if (!__finite(x) || size < 1e-9)
        return x;
    if (size > 40)
        return __math_copysign(__m_exp_pair(size, 0, -1), x);
    e = __m_expm1_pair(size, &tail);
    inverse = __m_add(e, tail, 1, 0, &inverse_tail);
    inverse = __m_divide(e, tail, inverse, inverse_tail, &inverse_tail);
    e = __m_add(e, tail, inverse, inverse_tail, &tail);
    return __math_copysign(e * 0.5, x);
}

double __math_cosh(double x)
{
    double size = __math_fabs(x), e, tail, inverse, inverse_tail;

    if (!__finite(x))
        return x * x;
    if (size > 40)
        return __math_fabs(__math_sinh(size));
    e = __m_expm1_pair(size, &tail);
    e = __m_add(e, tail, 1, 0, &tail);
    inverse = __m_divide(1, 0, e, tail, &inverse_tail);
    return __m_add(e, tail, inverse, inverse_tail, &tail) * 0.5;
}

double __math_tanh(double x)
{
    double e, tail, below, below_tail;

    if (x != x || __math_fabs(x) < 1e-9)
        return x;
    if (__math_fabs(x) > 22)
        return __math_copysign(1, x);
    e = __m_expm1_pair(__math_fabs(x) * 2, &tail);
    below = __m_add(e, tail, 2, 0, &below_tail);
    return __math_copysign(__m_divide(e, tail, below, below_tail, &tail), x);
}

/* log(|x| + sqrt(x * x + @one)), with @one 1 or -1. */
double __m_inverse_hyperbolic(double x, double one)
{
    double square, tail;

    if (x > 1e9) {
        x = __m_log_pair(x, 0, &tail);
        return __m_add(x, tail, 0.6931471805599453, 2.3190468138462996e-17,
                       &tail);
    }
    square = __m_two_product(x, x, &tail);
    square = __m_add(square, tail, one, 0, &tail);
    square = __m_square_root(square, tail, &tail);
    square = __m_add(square, tail, x, 0, &tail);
    return __m_log_pair(square, tail, &tail);
}

double __math_asinh(double x)
{
    if (!__finite(x) || __math_fabs(x) < 1e-9)
        return x;
    return __math_copysign(__m_inverse_hyperbolic(__math_fabs(x), 1), x);
}

double __math_acosh(double x)
{
    if (!(x >= 1))
        return (x - x) / 0.0;
    return __isinf(x) ? x : __m_inverse_hyperbolic(x, -1);
}

double __math_atanh(double x)
{
    double size = __math_fabs(x), above, above_tail, below, below_tail;

    if (size < 1e-9)
        return x;
    if (!(size < 1))
        return size == 1 ? x / 0.0 : (x - x) / 0.0;
    above = __m_two_sum(1, size, &above_tail);
    below = __m_two_sum(1, -size, &below_tail);
    above = __m_divide(above, above_tail, below, below_tail, &above_tail);
    return __math_copysign(__m_log_pair(above, above_tail, &above_tail) * 0.5,
                           x);
}

/* The 32 bits of 2 / pi after the first @skip, which may be negative, from
 * @bits, those after the point.
 */
unsigned int __m_two_over_pi_word(const unsigned int *bits, int skip)
{
    int word = (skip + 64) / 32 - 2, shift = (skip + 64) % 32;
    unsigned int high = word < 0 ? 0 : bits[word];
    unsigned int low = word < -1 ? 0 : bits[word + 1];

    return shift ? (high << shift) | (low >> (32 - shift)) : high;
}

/* Reduce a finite x to within pi/4 of a multiple of pi/2, and return which
 * multiple modulo 4.
 */
int __m_reduce(double x, double *result, double *tail)
{
    double r, r_tail, k;

    if (__math_fabs(x) <= 0.7853981633974483) {
        *result = x;
        *tail = 0;
        return 0;
    }
    if (__math_fabs(x) < 1048576) {
        /* Each of the first parts of pi/2 has 33 bits, so that its product with
         * a multiple of up to 20 bits is exact.
         */
        k = __math_rint(x * 0.6366197723675814);
        r = __m_two_sum(x, -k * 1.5707963267341256, &r_tail);
        r = __m_add(r, r_tail, -k * 6.077100506303966e-11, 0, &r_tail);
        r = __m_add(r, r_tail, -k * 2.0222662487111665e-21, 0, &r_tail);
        r = __m_add(r, r_tail, -k * 8.4784276603689e-32, 0, &r_tail);
        *result = r;
        *tail = r_tail;
        return (int) k & 3;
    }

    /* x = m * 2^e. The bits of 2/pi that give multiples of 4 do not matter, and
     * 192 bits after them leave more than a double's worth even next to a
     * multiple of pi/2. The product keeps its low six words, of which the top
     * two bits are the integer part.
     */
    const unsigned int bits[] = {
        0xa2f9836e, 0x4e441529, 0xfc2757d1, 0xf534ddc0, 0xdb629599, 0x3c439041,
        0xfe5163ab, 0xdebbc561, 0xb7246e3a, 0x424dd2e0, 0x06492eea, 0x09d1921c,
        0xfe1deb1c, 0xb129a73e, 0xe88235f5, 0x2ebb4484, 0xe99c7026, 0xb45f7e41,
        0x3991d639, 0x835339f4, 0x9c845f8b, 0xbdf9283b, 0x1ff897ff, 0xde05980f,
        0xef2f118b, 0x5a0a6d1f, 0x6d367ecf, 0x27cb09b7, 0x4f463f66, 0x9e5fea2d,
        0x7527bac7, 0xebe5f17b, 0x3d0739f7, 0x8a5292ea, 0x6bfb5fb1, 0x1f8d5d08,
        0x56033046, 0xfc7b6bab, 0xf0cfbc20, 0x9af4361d};
    int e = __m_exponent(x) - 1075, quadrant;
    unsigned long long m = (__m_bits(x) & __M_FRACTION) | (__M_FRACTION + 1);
    unsigned int product[6];
    unsigned long long carry = 0, column;

    for (int i = 0; i < 6; i++) {
        unsigned int word = __m_two_over_pi_word(bits, e - 2 + 32 * (5 - i));

        column = (m & 0xffffffff) * word + (carry & 0xffffffff);
        product[i] = (unsigned int) column;
        carry = (carry >> 32) + (column >> 32) + (m >> 32) * word;
    }
    quadrant = product[5] >> 30;
    product[5] &= 0x3fffffff;
    int negative = product[5] >> 29;
    if (negative) {
        /* The distance to the next multiple. */
        unsigned int borrow = 0;

        quadrant++;
        for (int i = 0; i < 6; i++) {
            unsigned int word = product[i];

            product[i] = 0 - word - borrow;
            borrow = word || borrow;
        }
        product[5] &= 0x3fffffff;
    }
    r = r_tail = 0;
    k = 1 / 1073741824.0;
    for (int i = 5; i >= 0; i--) {
        r = __m_add(r, r_tail, product[i] * k, 0, &r_tail);
        k *= 1 / 4294967296.0;
    }
    r = __m_multiply(r, r_tail, 1.5707963267948966, 6.123233995736766e-17,
                     &r_tail);
    if (negative != __signbit(x)) {
        r = -r;
        r_tail = -r_tail;
    }
    *result = r;
    *tail = r_tail;
    return (__signbit(x) ? -quadrant : quadrant) & 3;
}

double __m_sin_series(double x)
{
    double sum = -8.22063524662433e-18;

    sum = sum * x + 2.8114572543455206e-15;
    sum = sum * x - 7.647163731819816e-13;
    sum = sum * x + 1.6059043836821613e-10;
    sum = sum * x - 2.505210838544172e-08;
    sum = sum * x + 2.7557319223985893e-06;
    sum = sum * x - 0.0001984126984126984;
    sum = sum * x + 0.008333333333333333;
    sum = sum * x - 0.16666666666666666;
    return sum;
}
double __m_cos_series(double x)
{
    double sum = 4.110317623312165e-19;

    sum = sum * x - 1.5619206968586225e-16;
    sum = sum * x + 4.779477332387385e-14;
    sum = sum * x - 1.1470745597729725e-11;
    sum = sum * x + 2.08767569878681e-09;
    sum = sum * x - 2.755731922398589e-07;
    sum = sum * x + 2.48015873015873e-05;
    sum = sum * x - 0.001388888888888889;
    sum = sum * x + 0.041666666666666664;
    return sum;
}

/* Sine and cosine of |x| <= pi/4. */
double __m_sin_part(double x, double x_tail, double *tail)
{
    double square = x * x;
    double rest = x * square * __m_sin_series(square);

    return __m_renormalize(x, rest + x_tail * (1 - square * 0.5), tail);
}

double __m_cos_part(double x, double x_tail, double *tail)
{
    double error, sum, sum_tail, square = __m_two_product(x, x, &error);
    double rest = square * square * __m_cos_series(square);

    sum = __m_renormalize(1, square * -0.5, &sum_tail);
    return __m_renormalize(sum, sum_tail + (rest - error * 0.5 - x * x_tail),
                           tail);
}

/* sin(x + quadrant * pi/2) for a finite x. */
double __m_sin_shifted(double x, int quadrant)
{
    double r, tail;

    quadrant += __m_reduce(x, &r, &tail);
    r = quadrant & 1 ? __m_cos_part(r, tail, &tail)
                     : __m_sin_part(r, tail, &tail);
    return quadrant & 2 ? -r : r;
}

double __math_sin(double x)
{
    if (!__finite(x))
        return x - x;
    return __math_fabs(x) < 1e-9 ? x : __m_sin_shifted(x, 0);
}

double __math_cos(double x)
{
    return __finite(x) ? __m_sin_shifted(x, 1) : x - x;
}

double __math_tan(double x)
{
    double r, r_tail, s, s_tail, c, c_tail;
    int quadrant;

    if (!__finite(x))
        return x - x;
    if (__math_fabs(x) < 1e-9)
        return x;
    quadrant = __m_reduce(x, &r, &r_tail);
    s = __m_sin_part(r, r_tail, &s_tail);
    c = __m_cos_part(r, r_tail, &c_tail);
    if (quadrant & 1)
        return -__m_divide(c, c_tail, s, s_tail, &r_tail);
    return __m_divide(s, s_tail, c, c_tail, &r_tail);
}

double __m_atan_series(double x)
{
    double sum = -0.043478260869565216;

    sum = sum * x + 0.047619047619047616;
    sum = sum * x - 0.05263157894736842;
    sum = sum * x + 0.058823529411764705;
    sum = sum * x - 0.06666666666666667;
    sum = sum * x + 0.07692307692307693;
    sum = sum * x - 0.09090909090909091;
    sum = sum * x + 0.1111111111111111;
    sum = sum * x - 0.14285714285714285;
    sum = sum * x + 0.2;
    sum = sum * x - 0.3333333333333333;
    return sum;
}

/* The angle of the point (x, y), both positive or zero, in the first quadrant.
 */
double __m_angle(double y, double y_tail, double x, double x_tail, double *tail)
{
    double t, t_tail, a, a_tail, b, b_tail, square, step;
    int index;

    if (y > x) {
        t = __m_angle(x, x_tail, y, y_tail, &t_tail);
        return __m_add(1.5707963267948966, 6.123233995736766e-17, -t, -t_tail,
                       tail);
    }

    /* The arctangents of 0, 1/4, 1/2, 3/4 and 1. */
    const double steps[] = {0.0,
                            0.0,
                            0.24497866312686414,
                            1.0698755618734451e-17,
                            0.4636476090008061,
                            2.2698777452961687e-17,
                            0.6435011087932844,
                            1.5834785051444286e-17,
                            0.7853981633974483,
                            3.061616997868383e-17};

    /* Turn by the nearest step, which leaves a tangent below 1/8. */
    index = (int) (y / x * 4 + 0.5);
    step = index * 0.25;
    a = __m_two_product(x, step, &a_tail);
    a = __m_add(y, y_tail, -a, -(a_tail + x_tail * step), &a_tail);
    b = __m_two_product(y, step, &b_tail);
    b = __m_add(x, x_tail, b, b_tail + y_tail * step, &b_tail);
    t = __m_divide(a, a_tail, b, b_tail, &t_tail);
    square = t * t;
    t_tail += t * square * __m_atan_series(square);
    return __m_add(steps[index * 2], steps[index * 2 + 1], t, t_tail, tail);
}

double __math_atan(double x)
{
    double tail, size = __math_fabs(x);

    if (x != x || size < 1e-9)
        return x;
    if (size > 1e18)
        return __math_copysign(1.5707963267948966, x);
    return __math_copysign(__m_angle(size, 0, 1, 0, &tail), x);
}

double __math_atan2(double y, double x)
{
    double a = __math_fabs(y), b = __math_fabs(x), angle, tail;
    int scale, scale_x;

    if (x != x || y != y)
        return x + y;
    if (__isinf(x) && __isinf(y))
        a = b = 1;
    if (a == 0 || b > __m_from_bits(__M_INFINITY - 1))
        return __math_copysign(__signbit(x) ? 3.141592653589793 : 0, y);
    if (b == 0 || a > __m_from_bits(__M_INFINITY - 1))
        return __math_copysign(1.5707963267948966, y);
    __math_frexp(a, &scale);
    __math_frexp(b, &scale_x);
    if (scale - scale_x > 60)
        return __math_copysign(1.5707963267948966, y);
    if (scale_x - scale > 60)
        return x > 0 ? y / x : __math_copysign(3.141592653589793, y);
    angle = __m_angle(__math_scalbn(a, -scale), 0, __math_scalbn(b, -scale), 0,
                      &tail);
    if (x < 0)
        angle = __m_add(3.141592653589793, 1.2246467991473532e-16, -angle,
                        -tail, &tail);
    return __math_copysign(angle, y);
}

/* The other side of the right triangle with side x and hypotenuse 1. */
double __m_other_side(double x, double *tail)
{
    double square, error;

    square = __m_two_product(x, x, &error);
    square = __m_add(1, 0, -square, -error, tail);
    return __m_square_root(square, *tail, tail);
}

double __math_asin(double x)
{
    double side, tail, size = __math_fabs(x);

    if (!(size <= 1))
        return (x - x) / 0.0;
    if (size < 1e-9)
        return x;
    side = __m_other_side(size, &tail);
    return __math_copysign(__m_angle(size, 0, side, tail, &tail), x);
}

double __math_acos(double x)
{
    double side, tail;

    if (!(__math_fabs(x) <= 1))
        return (x - x) / 0.0;
    side = __m_other_side(x, &tail);
    side = __m_angle(side, tail, __math_fabs(x), 0, &tail);
    if (x < 0)
        side = __m_add(3.141592653589793, 1.2246467991473532e-16, -side, -tail,
                       &tail);
    return side;
}

double __math_hypot(double x, double y)
{
    double a = __math_fabs(x), b = __math_fabs(y), a_tail, b_tail;
    int scale;

    if (__isinf(x) || __isinf(y))
        return 1 / 0.0;
    if (x != x || y != y)
        return x + y;
    if (a < b) {
        a = b;
        b = __math_fabs(x);
    }
    if (b == 0 || __m_exponent(a) - __m_exponent(b) > 60)
        return a + b;
    __math_frexp(a, &scale);
    a = __math_scalbn(a, -scale);
    b = __math_scalbn(b, -scale);
    a = __m_two_product(a, a, &a_tail);
    b = __m_two_product(b, b, &b_tail);
    a = __m_add(a, a_tail, b, b_tail, &a_tail);
    return __math_scalbn(__m_square_root(a, a_tail, &a_tail), scale);
}

double __math_cbrt(double x)
{
    double size, root, square, tail, cube, error;
    int n;

    if (!__finite(x) || x == 0)
        return x + x;
    size = __math_frexp(__math_fabs(x), &n);
    for (; n % 3; n++)
        size *= 0.5;
    root = __math_exp(__math_log(size) * 0.3333333333333333);

    /* One step of Newton's method from the exact cube. */
    square = __m_two_product(root, root, &tail);
    cube = __m_two_product(square, root, &error);
    root -= ((cube - size) + (error + tail * root)) / (3 * square);
    return __math_copysign(__math_scalbn(root, n / 3), x);
}

/* The error function near zero is x + x * P(x * x). */
double __m_erf_series(double x)
{
    double sum = -9.063970842808673e-17;

    sum = sum * x + 1.6342614095367152e-15;
    sum = sum * x - 2.7835162072109215e-14;
    sum = sum * x + 4.4632242632864775e-13;
    sum = sum * x - 6.7113668551641105e-12;
    sum = sum * x + 9.422759064650411e-11;
    sum = sum * x - 1.2290555301717928e-09;
    sum = sum * x + 1.4807192815879218e-08;
    sum = sum * x - 1.6365844691234924e-07;
    sum = sum * x + 1.6462114365889248e-06;
    sum = sum * x - 1.492565035840625e-05;
    sum = sum * x + 0.00012055332981789664;
    sum = sum * x - 0.0008548327023450853;
    sum = sum * x + 0.005223977625442188;
    sum = sum * x - 0.026866170645131252;
    sum = sum * x + 0.11283791670955126;
    sum = sum * x - 0.37612638903183754;
    sum = sum * x + 0.1283791670955126;
    return sum;
}

/* erfc(x) * e^(x * x) * (1 + 2 * x) for 1/2 <= x <= 28, in (x - 3) / (x + 3).
 * It varies little, so the polynomial loses nothing to cancellation.
 */
double __m_erfcx_series(double x)
{
    double sum = 2.493890904865431e-09;

    sum = sum * x - 6.764352649633155e-09;
    sum = sum * x - 1.782288348531928e-08;
    sum = sum * x + 4.1278548549061424e-08;
    sum = sum * x + 1.0774281144747327e-07;
    sum = sum * x - 1.4312761131616937e-07;
    sum = sum * x - 6.210636878327689e-07;
    sum = sum * x + 3.5892151049357977e-07;
    sum = sum * x + 3.4745311516567364e-06;
    sum = sum * x - 7.327950967811946e-07;
    sum = sum * x - 2.0101246660789717e-05;
    sum = sum * x + 4.9499468148758715e-06;
    sum = sum * x + 0.00012509950056711902;
    sum = sum * x - 0.00010515990113779018;
    sum = sum * x - 0.0007798322940000677;
    sum = sum * x + 0.001888690372404403;
    sum = sum * x + 0.0025293918181683753;
    sum = sum * x - 0.023770514919595625;
    sum = sum * x + 0.068308027343859;
    sum = sum * x - 0.11927366341527587;
    sum = sum * x + 0.1296451587027639;
    sum = sum * x - 0.04756229435345117;
    sum = sum * x - 0.1356211061245812;
    sum = sum * x + 1.2530080582697296;
    return sum;
}

/* erfc(x) for x >= 1/2. */
double __m_erfc_part(double x)
{
    double q, tail, square, error;
    int n;

    if (x > 28)
        return 0;
    square = __m_two_product(x, x, &error);
    q = __m_exp_part(-square, -error, &tail, &n);
    q = __m_two_sum(1, q, &error);
    square = __m_erfcx_series((x - 3) / (x + 3)) / (1 + 2 * x);
    return __math_scalbn(q * square + (error + tail) * square, n);
}

double __math_erf(double x)
{
    double size = __math_fabs(x);

    if (x != x)
        return x;
    if (size < 0.75)
        return x + x * __m_erf_series(x * x);
    return __math_copysign(1 - __m_erfc_part(size), x);
}

double __math_erfc(double x)
{
    if (x != x)
        return x;
    if (x > 0.5)
        return __m_erfc_part(x);
    return x < -0.75 ? 2 - __m_erfc_part(-x) : (0.5 - __math_erf(x)) + 0.5;
}

/* The gamma function. The coefficients of Stirling's series, and those of
 * lgamma(2 + x) from its second term on.
 */
double __m_stirling_series(double x)
{
    double sum = 2193.1033333333335;

    sum = sum * x - 156.84828462600203;
    sum = sum * x + 13.402864044168393;
    sum = sum * x - 1.3924322169059011;
    sum = sum * x + 0.17964437236883057;
    sum = sum * x - 0.029550653594771242;
    sum = sum * x + 0.00641025641025641;
    sum = sum * x - 0.0019175269175269176;
    sum = sum * x + 0.0008417508417508417;
    sum = sum * x - 0.0005952380952380953;
    sum = sum * x + 0.0007936507936507937;
    sum = sum * x - 0.002777777777777778;
    sum = sum * x + 0.08333333333333333;
    return sum;
}
double __m_lgamma_series(double x)
{
    double sum = -3.527742476575915e-12;

    sum = sum * x + 7.275974480239079e-12;
    sum = sum * x - 1.5021384080754142e-11;
    sum = sum * x + 3.1044247747322276e-11;
    sum = sum * x - 6.4229645638381e-11;
    sum = sum * x + 1.330476437424449e-10;
    sum = sum * x - 2.7595228851242334e-10;
    sum = sum * x + 5.731367241678862e-10;
    sum = sum * x - 1.1921401405860912e-09;
    sum = sum * x + 2.4836745438024785e-09;
    sum = sum * x - 5.183475041970047e-09;
    sum = sum * x + 1.0838659214896955e-08;
    sum = sum * x - 2.2711094608943164e-08;
    sum = sum * x + 4.7698101693639804e-08;
    sum = sum * x - 1.0043224823968099e-07;
    sum = sum * x + 2.1207184805554665e-07;
    sum = sum * x - 4.492469198764566e-07;
    sum = sum * x + 9.55141213040742e-07;
    sum = sum * x - 2.039215753801366e-06;
    sum = sum * x + 4.374866789907488e-06;
    sum = sum * x - 9.439488275268397e-06;
    sum = sum * x + 2.050721277567069e-05;
    sum = sum * x - 4.492623673813314e-05;
    sum = sum * x + 9.945751278180853e-05;
    sum = sum * x - 0.00022315475845357939;
    sum = sum * x + 0.0005096695247430425;
    sum = sum * x - 0.001192753911703261;
    sum = sum * x + 0.0028905103307415234;
    sum = sum * x - 0.007385551028673986;
    sum = sum * x + 0.020580808427784546;
    sum = sum * x - 0.0673523010531981;
    sum = sum * x + 0.3224670334241132;
    return sum;
}

/* log(gamma(x + x_tail) * shift) for x > 0, where the shift is the product that
 * takes x to 10 or more.
 */
double __m_stirling(double x,
                    double x_tail,
                    double *tail,
                    double *shift,
                    double *shift_tail)
{
    double result, result_tail, inverse;

    *shift = 1;
    *shift_tail = 0;
    while (x < 10) {
        *shift = __m_multiply(*shift, *shift_tail, x, x_tail, shift_tail);
        x = __m_add(x, x_tail, 1, 0, &x_tail);
    }
    inverse = 1 / x;
    result = __m_log_pair(x, x_tail, &result_tail);
    result = __m_add(result, result_tail, -1, 0, &result_tail);

    /* (x - 1/2) * (log(x) - 1) - 1/2 + log(2 pi) / 2 + the series. */
    inverse *= __m_stirling_series(inverse * inverse);
    x = __m_add(x, x_tail, -0.5, 0, &x_tail);
    result = __m_multiply(result, result_tail, x, x_tail, &result_tail);
    x = __m_add(0.9189385332046728 - 0.5, (-3.8782941580672414e-17), inverse, 0,
                &x_tail);
    return __m_add(result, result_tail, x, x_tail, tail);
}

/* sin(pi * x), for x that is not an integer. */
double __m_sin_pi(double x, double *tail)
{
    double whole = __math_rint(x), r, r_tail;
    int odd = __math_trunc(whole * 0.5) * 2 != whole;

    x = x - whole;
    if (__math_fabs(x) <= 0.25) {
        r = __m_multiply(x, 0, 3.141592653589793, 1.2246467991473532e-16,
                         &r_tail);
        r = __m_sin_part(r, r_tail, tail);
    } else {
        r = __m_multiply(0.5 - __math_fabs(x), 0, 3.141592653589793,
                         1.2246467991473532e-16, &r_tail);
        r = __m_cos_part(r, r_tail, tail);
        if (x < 0) {
            r = -r;
            *tail = -*tail;
        }
    }
    if (odd) {
        r = -r;
        *tail = -*tail;
    }
    return r;
}

double __math_tgamma(double x)
{
    double result, tail, shift, shift_tail, q, error;
    int n;

    if (x != x || x == 0 || __math_fabs(x) < 1e-17)
        return x != x ? x : 1 / x;
    if (x > 172)
        return __m_power_of_two(1023) * x;
    if (x < 0 && (__isinf(x) || __math_trunc(x) == x))
        return (x - x) / 0.0;
    if (x < -190)
        return __math_trunc(__math_trunc(x) * 0.5) * 2 == __math_trunc(x) ? -0.0
                                                                          : 0;
    if (x > 0) {
        result = __m_stirling(x, 0, &tail, &shift, &shift_tail);
        q = __m_exp_part(result, tail, &tail, &n);
        q = __m_two_sum(1, q, &error);
        q = __m_divide(q, error + tail, shift, shift_tail, &tail);
        return __math_scalbn(q, n);
    }

    /* gamma(x) * gamma(1 - x) = pi / sin(pi * x). */
    result = __m_two_sum(1, -x, &tail);
    result = __m_stirling(result, tail, &tail, &shift, &shift_tail);
    q = __m_exp_part(-result, -tail, &tail, &n);
    q = __m_two_sum(1, q, &error);
    q = __m_multiply(q, error + tail, shift, shift_tail, &tail);
    q = __m_multiply(q, tail, 3.141592653589793, 1.2246467991473532e-16, &tail);
    result = __m_sin_pi(x, &error);
    return __math_scalbn(__m_divide(q, tail, result, error, &tail), n);
}

double __math_lgamma(double x)
{
    double result, tail, shift, shift_tail;

    if (!__finite(x))
        return x * x;
    if (x <= 0 && __math_trunc(x) == x)
        return 1 / 0.0;
    if (x < 0) {
        /* log(pi / |sin(pi * x)|) - log(gamma(1 - x)) */
        if (x > -1e-17)
            return -__math_log(-x);
        shift = __m_sin_pi(x, &shift_tail);
        if (shift < 0) {
            shift = -shift;
            shift_tail = -shift_tail;
        }
        shift = __m_divide(3.141592653589793, 1.2246467991473532e-16, shift,
                           shift_tail, &shift_tail);
        shift = __m_log_pair(shift, shift_tail, &shift_tail);
        if (x > -1e17) {
            double factor, factor_tail;

            result = __m_two_sum(1, -x, &tail);
            result = __m_stirling(result, tail, &tail, &factor, &factor_tail);
            factor = __m_log_pair(factor, factor_tail, &factor_tail);
            result = __m_add(result, tail, -factor, -factor_tail, &tail);
        } else {
            result = -x * (__math_log(-x) - 1);
            tail = 0;
        }
        return __m_add(shift, shift_tail, -result, -tail, &tail);
    }
    if (x > 1e17)
        return x * (__math_log(x) - 1);
    if (x > 0.5 && x < 2.5) {
        /* The zeros at 1 and 2 need a series around each. */
        shift = x < 1.5 ? x - 1 : x - 2;
        result = __m_two_product(shift, 0.42278433509846713, &tail);
        tail += shift * 4.942915152430645e-18 +
                shift * shift * __m_lgamma_series(shift);
        result = __m_two_sum(result, tail, &tail);
        if (x < 1.5) {
            shift = __m_two_sum(1, shift, &shift_tail);
            shift = __m_log_pair(shift, shift_tail, &shift_tail);
            result = __m_add(result, tail, -shift, -shift_tail, &tail);
        }
        return result;
    }
    result = __m_stirling(x, 0, &tail, &shift, &shift_tail);
    if (shift != 1) {
        shift = __m_log_pair(shift, shift_tail, &shift_tail);
        result = __m_add(result, tail, -shift, -shift_tail, &tail);
    }
    return result;
}

/* Reading a floating number, correctly rounded whatever its length. */

/* Beyond 768 significant digits only whether anything follows matters, so a
 * number needs that many digits, and as many again for its power of ten.
 */
#define __FP_KEPT_DIGITS 780
#define __FP_WORDS 230

/* Round significand * 2^exponent, a bit more with @sticky, to @precision bits,
 * or fewer where the last place would fall below 2^lowest.
 */
double __fp_round_binary(unsigned long long significand,
                         int exponent,
                         bool sticky,
                         int precision,
                         int lowest)
{
    unsigned long long rest, half;
    int drop;

    if (!significand)
        return 0;
    while (!(significand >> 63)) {
        significand <<= 1;
        exponent--;
    }
    drop = 64 - precision;
    if (exponent + drop < lowest)
        drop = lowest - exponent;
    if (drop > 64)
        return 0;
    half = 1ULL << (drop - 1);
    rest = drop == 64 ? significand : significand & ((half << 1) - 1);
    significand = drop == 64 ? 0 : significand >> drop;
    if (rest > half || (rest == half && (sticky || (significand & 1))))
        significand++;
    return __math_scalbn((double) significand, exponent + drop);
}

/* The number in @words, times 10^power. A negative power divides, after enough
 * words of zeros to keep more than 64 bits; a remainder makes it sticky.
 */
double __fp_from_decimal(unsigned int *words,
                         int count,
                         int power,
                         bool sticky,
                         int precision,
                         int lowest)
{
    unsigned long long value, significand;
    int exponent = 0;

    for (; power > 0; power--) {
        value = 0;
        for (int i = 0; i < count; i++) {
            value += (unsigned long long) words[i] * 10;
            words[i] = (unsigned int) value;
            value >>= 32;
        }
        if (value)
            words[count++] = (unsigned int) value;
    }
    if (power < 0) {
        int shift = 3 - power / 9;

        for (int i = count - 1; i >= 0; i--)
            words[i + shift] = words[i];
        for (int i = 0; i < shift; i++)
            words[i] = 0;
        count += shift;
        exponent = -32 * shift;
    }
    while (power < 0) {
        unsigned int divisor = 1, rest = 0;

        for (int i = 0; i < 4 && power < 0; i++, power++)
            divisor *= 10;
        for (int i = count - 1; i >= 0; i--) {
            /* Two short divisions stay within 32 bits. */
            unsigned int upper = (rest << 16) | (words[i] >> 16);
            unsigned int lower =
                ((upper % divisor) << 16) | (words[i] & 0xffff);

            words[i] = ((upper / divisor) << 16) | (lower / divisor);
            rest = lower % divisor;
        }
        sticky |= rest != 0;
    }
    while (count > 2 && !words[count - 1])
        count--;
    for (int i = 0; i < count - 3; i++)
        sticky |= words[i] != 0;

    /* The top three words hold at least 65 bits when there is anything below.
     */
    significand =
        ((unsigned long long) words[count - 1] << 32) | words[count - 2];
    exponent += 32 * (count - 2);
    if (count > 2) {
        int shift = 0;

        while (!((significand << shift) >> 63))
            shift++;
        value = words[count - 3];
        if (shift) {
            significand = (significand << shift) | (value >> (32 - shift));
            value = (value << shift) & 0xffffffff;
        }
        exponent -= shift;
        sticky |= value != 0;
    }
    return __fp_round_binary(significand, exponent, sticky, precision, lowest);
}

int __fp_digit_value(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    c |= 32;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
}

/* Whether @text begins with @word, in either case. */
bool __fp_has_word(const char *text, const char *word)
{
    for (; *word; word++)
        if ((*text++ | 32) != *word)
            return false;
    return true;
}

double __fp_parse(const char *text, char **end, int precision, int lowest)
{
    unsigned int words[__FP_WORDS];
    unsigned long long significand = 0, value;
    const char *start = text;
    int base = 10, power = 0, digits = 0, count = 0, digit;
    bool negative, point = false, any = false, sticky = false;
    double result = 0;

    while (isspace(*text))
        text++;
    negative = *text == '-';
    if (*text == '-' || *text == '+')
        text++;
    if (__fp_has_word(text, "inf")) {
        text += __fp_has_word(text, "infinity") ? 8 : 3;
        result = __m_from_bits(__M_INFINITY);
    } else if (__fp_has_word(text, "nan")) {
        text += 3;
        if (*text == '(') {
            int length = 1;

            while (isalnum(text[length]) || text[length] == '_')
                length++;
            if (text[length] == ')')
                text += length + 1;
        }
        result = __math_nan("");
    } else {
        if (*text == '0' && (text[1] | 32) == 'x' &&
            (__fp_digit_value(text[2]) < 16 ||
             (text[2] == '.' && __fp_digit_value(text[3]) < 16))) {
            base = 16;
            text += 2;
        }
        for (;; text++) {
            if (*text == '.' && !point) {
                point = true;
                continue;
            }
            digit = __fp_digit_value(*text);
            if (digit >= base)
                break;
            any = true;
            if (point && power > -100000)
                power--;
            if (!digit && !digits)
                continue;
            digits++;
            if (digits > (base == 16 ? 15 : __FP_KEPT_DIGITS)) {
                sticky |= digit != 0;
                digits--;
                if (power < 100000)
                    power++;
                continue;
            }
            if (base == 16) {
                significand = (significand << 4) | digit;
                continue;
            }
            value = digit;
            for (int i = 0; i < count; i++) {
                value += (unsigned long long) words[i] * 10;
                words[i] = (unsigned int) value;
                value >>= 32;
            }
            if (value)
                words[count++] = (unsigned int) value;
        }
        if (!any) {
            if (end)
                memcpy(end, &start, sizeof(start));
            return 0;
        }
        /* A lone point after the digits belongs to the number. */
        if (base == 16)
            power *= 4;
        if ((*text | 32) == (base == 16 ? 'p' : 'e')) {
            int length = text[1] == '-' || text[1] == '+' ? 2 : 1;

            if (isdigit(text[length])) {
                bool below = text[1] == '-';
                int exponent = 0;

                for (; isdigit(text[length]); length++)
                    if (exponent < 1000000)
                        exponent = exponent * 10 + (text[length] - '0');
                power += below ? -exponent : exponent;
                text += length;
            }
        }
        if (base == 16)
            result = __fp_round_binary(significand, power, sticky, precision,
                                       lowest);
        else if (!digits || digits + power < -330)
            result = 0;
        else if (digits + power > 330)
            result = __m_from_bits(__M_INFINITY);
        else {
            for (; count < 2; count++)
                words[count] = 0;
            result = __fp_from_decimal(words, count, power, sticky, precision,
                                       lowest);
        }
    }
    if (end)
        memcpy(end, &text, sizeof(text));
    return negative ? -result : result;
}

double strtod(const char *text, char **end)
{
    return __fp_parse(text, end, 53, -1074);
}

float strtof(const char *text, char **end)
{
    return __fp_parse(text, end, 24, -149);
}

long double strtold(const char *text, char **end)
{
    return strtod(text, end);
}

double atof(const char *text)
{
    return strtod(text, NULL);
}

/* The functions on float compute in double, where the second rounding is
 * harmless: for the exact ones provably, for the rest within the last place.
 * long double is double.
 */
#define __M_UNARY(name)                \
    float name##f(float x)             \
    {                                  \
        return name(x);                \
    }                                  \
    long double name##l(long double x) \
    {                                  \
        return name(x);                \
    }
#define __M_BINARY(name)                              \
    float name##f(float x, float y)                   \
    {                                                 \
        return name(x, y);                            \
    }                                                 \
    long double name##l(long double x, long double y) \
    {                                                 \
        return name(x, y);                            \
    }
#define __M_WITH(name, result, other) \
    result name##f(float x, other y)  \
    {                                 \
        return name(x, y);            \
    }
#define __M_WITH_LONG(name, other)              \
    long double name##l(long double x, other y) \
    {                                           \
        return name(x, y);                      \
    }
#define __M_TO_INTEGER(name, type) \
    type name##f(float x)          \
    {                              \
        return name(x);            \
    }                              \
    type name##l(long double x)    \
    {                              \
        return name(x);            \
    }

__M_UNARY(__math_fabs)
__M_UNARY(__math_sqrt)
__M_UNARY(__math_trunc)
__M_UNARY(__math_floor)
__M_UNARY(__math_ceil)
__M_UNARY(__math_round)
__M_UNARY(__math_rint)
__M_UNARY(__math_nearbyint)
__M_UNARY(__math_logb)
__M_UNARY(__math_exp)
__M_UNARY(__math_exp2)
__M_UNARY(__math_expm1)
__M_UNARY(__math_log)
__M_UNARY(__math_log2)
__M_UNARY(__math_log10)
__M_UNARY(__math_log1p)
__M_UNARY(__math_sinh)
__M_UNARY(__math_cosh)
__M_UNARY(__math_tanh)
__M_UNARY(__math_asinh)
__M_UNARY(__math_acosh)
__M_UNARY(__math_atanh)
__M_UNARY(__math_sin)
__M_UNARY(__math_cos)
__M_UNARY(__math_tan)
__M_UNARY(__math_asin)
__M_UNARY(__math_acos)
__M_UNARY(__math_atan)
__M_UNARY(__math_cbrt)
__M_UNARY(__math_erf)
__M_UNARY(__math_erfc)
__M_UNARY(__math_tgamma)
__M_UNARY(__math_lgamma)
__M_BINARY(__math_copysign)
__M_BINARY(__math_fdim)
__M_BINARY(__math_fmax)
__M_BINARY(__math_fmin)
__M_BINARY(__math_fmod)
__M_BINARY(__math_remainder)
__M_BINARY(__math_pow)
__M_BINARY(__math_atan2)
__M_BINARY(__math_hypot)
__M_WITH(__math_frexp, float, int *)
__M_WITH_LONG(__math_frexp, int *)
__M_WITH(__math_ldexp, float, int)
__M_WITH_LONG(__math_ldexp, int)
__M_WITH(__math_scalbn, float, int)
__M_WITH_LONG(__math_scalbn, int)
__M_WITH(__math_scalbln, float, long)
__M_WITH_LONG(__math_scalbln, long)
__M_WITH_LONG(__math_modf, long double *)
__M_WITH_LONG(__math_nextafter, long double)
__M_TO_INTEGER(__math_ilogb, int)
__M_TO_INTEGER(__math_lrint, long)
__M_TO_INTEGER(__math_llrint, long long)
__M_TO_INTEGER(__math_lround, long)
__M_TO_INTEGER(__math_llround, long long)

float __math_nanf(const char *tag)
{
    return __math_nan(tag);
}

long double __math_nanl(const char *tag)
{
    return __math_nan(tag);
}

float __math_modff(float x, float *whole)
{
    double part, rest = __math_modf(x, &part);

    *whole = part;
    return rest;
}

float __math_remquof(float x, float y, int *quotient)
{
    return __math_remquo(x, y, quotient);
}

long double __math_remquol(long double x, long double y, int *quotient)
{
    return __math_remquo(x, y, quotient);
}

double __math_nexttoward(double x, long double y)
{
    return __math_nextafter(x, y);
}

long double __math_nexttowardl(long double x, long double y)
{
    return __math_nextafter(x, y);
}

/* The next float towards a double. */
float __math_nexttowardf(float x, long double y)
{
    __m_float_t u;

    if (x != x || y != y)
        return x + y;
    if (x == y)
        return y;
    u.value = x;
    if (x == 0)
        u.bits = __signbit(y) ? 0x80000001U : 1;
    else if ((x < y) == (x > 0))
        u.bits++;
    else
        u.bits--;
    return u.value;
}

float __math_nextafterf(float x, float y)
{
    return __math_nexttowardf(x, y);
}

/* The product of two floats is an exact double. Making the sum odd when it is
 * not exact lets the float round it as if from the exact value.
 */
float __math_fmaf(float x, float y, float z)
{
    double tail, sum = __m_two_sum((double) x * y, z, &tail);
    unsigned long long bits = __m_bits(sum);

    if (__finite(sum) && tail != 0 && !(bits & 1))
        sum = __m_from_bits((tail > 0) == (sum > 0) ? bits + 1 : bits - 1);
    return sum;
}

long double __math_fmal(long double x, long double y, long double z)
{
    return __math_fma(x, y, z);
}
#endif
