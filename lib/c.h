/*
 * shecc - Self-Hosting and Educational C Compiler.
 *
 * shecc is freely redistributable under the BSD 2 clause license. See the file
 * "LICENSE" for information on usage and redistribution of this file.
 */

#pragma once
/* Declarations of C standard library functions */

#define NULL 0

#define bool _Bool
#define true 1
#define false 0

#define INT_MAX 0x7fffffff
#define INT_MIN 0x80000000

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

/* Pointer width and syscall table are independent axes: RV32 and AArch64 share
 * the asm-generic table but not the width, while Arm32 and x86-64 each carry a
 * legacy table of their own. Selecting on each separately keeps one copy of the
 * numbers.
 */
#if defined(__arm__) || defined(__riscv)
#define __SIZEOF_POINTER__ 4
#elif defined(__aarch64__) || defined(__x86_64__)
#define __SIZEOF_POINTER__ 8
#else
#error "Unsupported architecture"
#endif

#if defined(__arm__)
#define __syscall_exit 1
#define __syscall_read 3
#define __syscall_write 4
#define __syscall_close 6
#define __syscall_open 5
#define __syscall_lseek 19
#define __syscall_chmod 15
#define __syscall_mmap2 192
#define __syscall_munmap 91

/* RV32 and AArch64 both use the asm-generic table. */
#elif defined(__riscv) || defined(__aarch64__)
#define __syscall_exit 93
#define __syscall_read 63
#define __syscall_write 64
#define __syscall_close 57
#define __syscall_open 1024
#define __syscall_openat 56
#define __syscall_lseek 62

/* That table has no chmod at all -- 90 is capget there -- so path-based mode
 * changes go through fchmodat(2).
 */
#define __syscall_fchmodat 53
#define __syscall_mmap2 222
#define __syscall_munmap 215

#elif defined(__x86_64__)
#define __syscall_exit 60
#define __syscall_read 0
#define __syscall_write 1
#define __syscall_close 3
#define __syscall_open 2
#define __syscall_openat 257
#define __syscall_lseek 8
#define __syscall_chmod 90
#define __syscall_mmap 9
#define __syscall_munmap 11

/* x86-64 provides no mmap2. Every call site passes offset 0, so mmap2's
 * page-granular offset is indistinguishable from mmap's byte offset here.
 */
#define __syscall_mmap2 9

#else
#error "Unsupported architecture"
#endif

/* Non-portable: Assume page size is 4KiB */
#define PAGESIZE 4096

/* Minimum alignment for all memory allocations. */
#define MIN_ALIGNMENT 8
#define ALIGN_UP(val, align) (((val) + (align) - 1) & ~((align) - 1))

/* va_list support for variadic functions */
typedef int *va_list;

/* Every variadic argument occupies one pointer-sized stack slot, so an
 * int-based va_list must advance this many elements per argument: one on the
 * 32-bit targets, two on LP64.
 */
#define VA_INT_STEP (__SIZEOF_POINTER__ / 4)

/* Character predicate functions */
int isdigit(int c);
int isalpha(int c);
int isalnum(int c);
int isxdigit(int c);
int isblank(int c);

/* File I/O */
typedef int FILE;

#ifdef __SHECC_DYNLINK__
/* The host libc's own stream objects. Its stdio functions dereference the
 * stream pointer they are given, so a descriptor number would fault there. The
 * output cannot import a data symbol, only functions through the PLT, so each
 * use asks the dynamic linker for the address of the host's variable. A null
 * handle is RTLD_DEFAULT. Before glibc 2.34 dlsym() lived in libdl.so.2, so a
 * program that calls it names that library as well.
 */
void *dlsym(void *handle, const char *name);
#define stdin (*(FILE **) dlsym((void *) 0, "stdin"))
#define stdout (*(FILE **) dlsym((void *) 0, "stdout"))
#define stderr (*(FILE **) dlsym((void *) 0, "stderr"))
#else
/* Standard streams, as raw file descriptors */
#define stdin ((FILE *) 0)
#define stdout ((FILE *) 1)
#define stderr ((FILE *) 2)
#endif

FILE *fopen(const char *filename, const char *mode);
int fclose(FILE *stream);
int chmod(const char *filename, int mode);
int fgetc(FILE *stream);
char *fgets(char *str, int n, FILE *stream);
int fputc(int c, FILE *stream);

/* Only under dynamic linking, where the host libc supplies them and buffers
 * behind them. A statically linked program has neither, and moves whole blocks
 * through '__syscall' instead.
 */
int fread(char *ptr, int size, int nmemb, FILE *stream);
int fwrite(const void *ptr, int size, int nmemb, FILE *stream);
int fseek(FILE *stream, int offset, int whence);
int ftell(FILE *stream);

/* string-related functions */
int strlen(const char *str);
int strcmp(const char *s1, const char *s2);
int strncmp(const char *s1, const char *s2, int len);
char *strcpy(char *dest, const char *src);
char *strncpy(char *dest, const char *src, int len);
char *strcat(char *dest, const char *src);
char *strncat(char *dest, const char *src, int len);
char *strchr(char *str, int ch);
void *memcpy(void *dest, const void *src, int count);
int memcmp(const void *s1, const void *s2, int n);
void *memset(void *s, int c, int n);

/* formatted output string */
int printf(const char *str, ...);
int sprintf(char *buffer, const char *str, ...);
int snprintf(char *buffer, int n, const char *str, ...);
int fprintf(FILE *stream, const char *str, ...);
int fflush(FILE *stream);

/* Terminating program */
void exit(int exit_code);
void abort(void);

/* glibc's signature, so a dynamically linked program reaches the host's handler
 * with every argument it reads.
 */
void __assert_fail(const char *expr,
                   const char *file,
                   unsigned int line,
                   const char *function);

/* VLA storage and the host allocator use a target-sized extent. The embedded
 * allocator retains its historical int parameter.
 */
#if defined(__aarch64__) || defined(__x86_64__)
typedef unsigned long long __vla_size_t;
#else
typedef unsigned int __vla_size_t;
#endif

/* Dynamic memory allocation/deallocation functions */
#ifdef __SHECC_DYNLINK__
void *malloc(__vla_size_t size);
#else
void *malloc(int size);
#endif
void *calloc(int n, int size);
void free(void *ptr);

void *__shecc_vla_alloc(__vla_size_t size);
void __shecc_vla_free(void *ptr);

/* The remaining <ctype.h> classification and mapping functions. */
int iscntrl(int c);
int isgraph(int c);
int islower(int c);
int isprint(int c);
int ispunct(int c);
int isspace(int c);
int isupper(int c);
int tolower(int c);
int toupper(int c);

/* <time.h>, in UTC with no timezone database and no floating point, so difftime
 * and strftime are absent. The two trailing members keep the layout the host
 * library uses under --dynlink.
 */
#if defined(__aarch64__) || defined(__x86_64__)
typedef long long time_t;
typedef long long clock_t;
#elif defined(__riscv) && defined(__SHECC_DYNLINK__)
typedef long long time_t; /* glibc's riscv32 time_t is always 64 bits */
typedef int clock_t;
#else
typedef int time_t;
typedef int clock_t;
#endif
#ifndef __SHECC_TM_DEFINED
#define __SHECC_TM_DEFINED
struct tm {
    int tm_sec;
    int tm_min;
    int tm_hour;
    int tm_mday;
    int tm_mon;
    int tm_year;
    int tm_wday;
    int tm_yday;
    int tm_isdst;
#if defined(__aarch64__) || defined(__x86_64__)
    int __tm_pad; /* shecc packs members; the host aligns gmtoff to 8 */
    long long __tm_gmtoff;
#else
    long __tm_gmtoff;
#endif
    const char *__tm_zone;
};
#endif
time_t time(time_t *t);
clock_t clock(void);
struct tm *gmtime(const time_t *t);
struct tm *localtime(const time_t *t);
time_t mktime(struct tm *tm);

/* <setjmp.h>. A jmp_buf is large enough for every target's own layout, which
 * matters for --dynlink where the host library fills it; a static program has
 * the compiler's setjmp and longjmp, which use the first few words.
 */
typedef long long jmp_buf[64];
#ifdef __SHECC_DYNLINK__
int setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val);
#endif

#if defined(__riscv)
/* The floating functions of <stdlib.h>. */
double strtod(const char *text, char **end);
float strtof(const char *text, char **end);
long double strtold(const char *text, char **end);
double atof(const char *text);

/* <math.h>. The header maps the ordinary names to these, so that a program
 * without it is free to use log or round for something else.
 */

int __fpclassify(double x);
int __fpclassifyf(float x);
int __isnan(double x);
int __isinf(double x);
int __finite(double x);
int __signbit(double x);

/* The three versions of each function, for double, float and long double. */
#define __MATH_UNARY(name)  \
    double name(double x);  \
    float name##f(float x); \
    long double name##l(long double x);
#define __MATH_BINARY(name)          \
    double name(double x, double y); \
    float name##f(float x, float y); \
    long double name##l(long double x, long double y);
#define __MATH_WITH(name, other)     \
    double name(double x, other y);  \
    float name##f(float x, other y); \
    long double name##l(long double x, other y);
#define __MATH_TO(name, result) \
    result name(double x);      \
    result name##f(float x);    \
    result name##l(long double x);

__MATH_UNARY(__math_acos)
__MATH_UNARY(__math_asin)
__MATH_UNARY(__math_atan)
__MATH_UNARY(__math_cos)
__MATH_UNARY(__math_sin)
__MATH_UNARY(__math_tan)
__MATH_UNARY(__math_acosh)
__MATH_UNARY(__math_asinh)
__MATH_UNARY(__math_atanh)
__MATH_UNARY(__math_cosh)
__MATH_UNARY(__math_sinh)
__MATH_UNARY(__math_tanh)
__MATH_UNARY(__math_exp)
__MATH_UNARY(__math_exp2)
__MATH_UNARY(__math_expm1)
__MATH_UNARY(__math_log)
__MATH_UNARY(__math_log10)
__MATH_UNARY(__math_log1p)
__MATH_UNARY(__math_log2)
__MATH_UNARY(__math_logb)
__MATH_UNARY(__math_cbrt)
__MATH_UNARY(__math_fabs)
__MATH_UNARY(__math_sqrt)
__MATH_UNARY(__math_erf)
__MATH_UNARY(__math_erfc)
__MATH_UNARY(__math_lgamma)
__MATH_UNARY(__math_tgamma)
__MATH_UNARY(__math_ceil)
__MATH_UNARY(__math_floor)
__MATH_UNARY(__math_nearbyint)
__MATH_UNARY(__math_rint)
__MATH_UNARY(__math_round)
__MATH_UNARY(__math_trunc)
__MATH_BINARY(__math_atan2)
__MATH_BINARY(__math_hypot)
__MATH_BINARY(__math_pow)
__MATH_BINARY(__math_fmod)
__MATH_BINARY(__math_remainder)
__MATH_BINARY(__math_copysign)
__MATH_BINARY(__math_nextafter)
__MATH_BINARY(__math_fdim)
__MATH_BINARY(__math_fmax)
__MATH_BINARY(__math_fmin)
__MATH_WITH(__math_frexp, int *)
__MATH_WITH(__math_ldexp, int)
__MATH_WITH(__math_scalbn, int)
__MATH_WITH(__math_scalbln, long)
__MATH_WITH(__math_nexttoward, long double)
__MATH_TO(__math_ilogb, int)
__MATH_TO(__math_lrint, long)
__MATH_TO(__math_llrint, long long)
__MATH_TO(__math_lround, long)
__MATH_TO(__math_llround, long long)
#undef __MATH_UNARY
#undef __MATH_BINARY
#undef __MATH_WITH
#undef __MATH_TO

double __math_modf(double x, double *whole);
float __math_modff(float x, float *whole);
long double __math_modfl(long double x, long double *whole);
double __math_remquo(double x, double y, int *quotient);
float __math_remquof(float x, float y, int *quotient);
long double __math_remquol(long double x, long double y, int *quotient);
double __math_fma(double x, double y, double z);
float __math_fmaf(float x, float y, float z);
long double __math_fmal(long double x, long double y, long double z);
double __math_nan(const char *tag);
float __math_nanf(const char *tag);
long double __math_nanl(const char *tag);
#endif
