/*
 * shecc - Self-Hosting and Educational C Compiler.
 *
 * shecc is freely redistributable under the BSD 2 clause license. See the file
 * "LICENSE" for information on usage and redistribution of this file.
 */

/* inliner - inline libc source into C file.
 *
 * The inliner is used at build-time, and developers can use the "inline C"
 * feature to implement target-specific parts such as C runtime and essential
 * libraries.
 *
 * Note: Input files are preprocessed by norm-lf tool to ensure consistent LF
 * (Unix) line endings before processing.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 200
#define DEFAULT_SOURCE_SIZE 65536

#define write_char(c) strbuf_putc(SOURCE, c)
#define write_str(s) strbuf_puts(SOURCE, s)

typedef struct {
    int size;
    int capacity;
    char *elements;
} strbuf_t;

strbuf_t *SOURCE;

strbuf_t *strbuf_create(int init_capacity)
{
    strbuf_t *array = malloc(sizeof(strbuf_t));
    if (!array)
        return NULL;

    array->size = 0;
    array->capacity = init_capacity;
    array->elements = malloc(array->capacity * sizeof(char));
    if (!array->elements) {
        free(array);
        return NULL;
    }

    return array;
}

bool strbuf_extend(strbuf_t *src, int len)
{
    int new_size = src->size + len;

    if (new_size < src->capacity)
        return true;

    if (new_size > src->capacity << 1)
        src->capacity = new_size;
    else
        src->capacity <<= 1;

    char *new_arr = malloc(src->capacity * sizeof(char));

    if (!new_arr)
        return false;

    memcpy(new_arr, src->elements, src->size * sizeof(char));

    free(src->elements);
    src->elements = new_arr;

    return true;
}

bool strbuf_putc(strbuf_t *src, char value)
{
    if (!strbuf_extend(src, 1))
        return false;

    src->elements[src->size] = value;
    src->size++;

    return true;
}

bool strbuf_puts(strbuf_t *src, char *value)
{
    int len = strlen(value);

    if (!strbuf_extend(src, len))
        return false;

    memcpy(src->elements + src->size, value, len);
    src->size += len;

    return true;
}

void strbuf_free(strbuf_t *src)
{
    if (!src)
        return;

    free(src->elements);
    free(src);
}

void write_line(char *src)
{
    write_str("  __c(\"");
    for (int i = 0; src[i]; i++) {
        if (src[i] == '\\') {
            write_char('\\');
            write_char('\\');
        } else if (src[i] == '\"') {
            write_char('\\');
            write_char('\"');
        } else if (src[i] != '\n') {
            write_char(src[i]);
        }
    }

    write_char('\\');
    write_char('n');
    write_str("\");\n");
}

/* Emit @file as the function @name. Each line is a call, and one basic block
 * holding them all outgrew what shecc's dead code elimination tracks per block
 * once the library passed about a thousand lines, so the lines go into parts of
 * LINES_PER_PART, which @name calls in order.
 */
#define LINES_PER_PART 512

void load_from(char *file, char *name)
{
    char buffer[MAX_LINE_LEN];
    char header[MAX_LINE_LEN];
    int lines = 0, parts = 0;
    FILE *f = fopen(file, "rb");

    for (;;) {
        if (!fgets(buffer, MAX_LINE_LEN, f))
            break;

        if (!strncmp(buffer, "#pragma once", 12))
            continue;

        if (lines % LINES_PER_PART == 0) {
            if (lines)
                write_str("}\n");
            snprintf(header, sizeof(header), "void %s_%d(void) {\n", name,
                     parts++);
            write_str(header);
        }
        write_line(buffer);
        lines++;
    }
    fclose(f);
    if (lines)
        write_str("}\n");

    snprintf(header, sizeof(header), "void %s(void) {\n", name);
    write_str(header);
    for (int i = 0; i < parts; i++) {
        snprintf(header, sizeof(header), "  %s_%d();\n", name, i);
        write_str(header);
    }
    write_str("}\n");
}

/* The library itself is cut into its top-level items, so that a program is
 * compiled with those it uses only. A function is taken when something names
 * it. Everything else, such as types, objects, prototypes and directives, is
 * always there.
 */
#define MAX_ITEMS 1024
#define MAX_ITEM_NAMES 2
#define ITEMS_PER_PART 8

typedef enum { ITEM_ALWAYS, ITEM_MACRO, ITEM_FUNCTION } item_kind_t;

typedef struct {
    item_kind_t kind;
    int start, end; /* in the text without comments */
    char names[MAX_ITEM_NAMES][MAX_LINE_LEN];
} item_t;

item_t ITEMS[MAX_ITEMS];
int items_idx;

void fail(const char *message, const char *subject)
{
    fprintf(stderr, "inliner: %s: %s\n", message, subject);
    exit(1);
}

bool is_name_char(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

/* The text of @file without comments and empty lines. */
strbuf_t *read_without_comments(char *file)
{
    FILE *f = fopen(file, "rb");
    strbuf_t *text = strbuf_create(DEFAULT_SOURCE_SIZE);
    int quote = 0, previous = 0, line = 0, c;
    bool in_comment = false;

    if (!f || !text)
        fail("cannot read", file);
    while ((c = fgetc(f)) != EOF) {
        if (in_comment) {
            if (previous == '*' && c == '/') {
                in_comment = false;
                c = 0;
            }
            previous = c;
            continue;
        }
        if (quote) {
            if (c == quote && previous != '\\')
                quote = 0;
            previous = previous == '\\' ? 0 : c;
        } else if (previous == '/' && c == '*') {
            in_comment = true;
            text->size--;
            previous = 0;
            continue;
        } else {
            if (c == '"' || c == '\'')
                quote = c;
            previous = c;
        }
        if (c == '\n') {
            while (text->size > line && text->elements[text->size - 1] == ' ')
                text->size--;
            if (text->size == line)
                continue;
            line = text->size + 1;
        }
        strbuf_putc(text, c);
    }
    fclose(f);
    return text;
}

/* The next identifier at or after @at, outside of literals, into @name. Return
 * where it ends, or @end when there is none.
 */
int next_name(const char *text, int at, int end, char *name)
{
    int quote = 0;

    for (; at < end; at++) {
        if (quote) {
            if (text[at] == '\\')
                at++;
            else if (text[at] == quote)
                quote = 0;
        } else if (text[at] == '"' || text[at] == '\'') {
            quote = text[at];
        } else if (is_name_char(text[at])) {
            int len = 0;
            bool is_number = text[at] >= '0' && text[at] <= '9';

            while (at < end && is_name_char(text[at]) && len < MAX_LINE_LEN - 1)
                name[len++] = text[at++];
            name[len] = 0;
            if (!is_number)
                return at;
            at--;
        }
    }
    name[0] = 0;
    return end;
}

/* Find out what the item from @start to @end is and which names it defines. */
void add_item(const char *text, int start, int end)
{
    item_t *item = &ITEMS[items_idx];
    int at = start, next;
    char name[MAX_LINE_LEN];

    /* The compiler reads the declarations on their own. */
    if (!strncmp(text + start, "#include \"c.h\"", 14))
        return;
    if (++items_idx == MAX_ITEMS)
        fail("too many items", "raise MAX_ITEMS");
    item->kind = ITEM_ALWAYS;
    item->start = start;
    item->end = end;
    if (text[start] == '#') {
        at = next_name(text, at, end, name);
        if (strcmp(name, "define"))
            return;
        item->kind = ITEM_MACRO;
        next_name(text, at, end, item->names[0]);
        return;
    }

    /* A macro alone on its line defines the versions for float and long double
     * of the function that it names, which have the suffixes f and l.
     */
    if (text[end - 2] == ')') {
        item->kind = ITEM_FUNCTION;
        at = next_name(text, at, end, name);
        next_name(text, at, end, name);
        for (int i = 0; i < MAX_ITEM_NAMES; i++)
            snprintf(item->names[i], MAX_LINE_LEN, "%.190s%c", name,
                     i ? 'l' : 'f');
        return;
    }

    /* A function ends in a bare brace. Its name stands before the first
     * parenthesis.
     */
    if (text[end - 2] != '}')
        return;
    item->kind = ITEM_FUNCTION;
    do {
        next = next_name(text, at, end, name);
        at = next;
    } while (at < end && text[at] != '(');
    snprintf(item->names[0], MAX_LINE_LEN, "%.199s", name);
}

void find_items(const strbuf_t *source)
{
    const char *text = source->elements;
    int start = 0, braces = 0, parens = 0;
    bool in_directive = false;

    for (int at = 0; at < source->size;) {
        int line = at, quote = 0;

        if (text[at] == '#')
            in_directive = true;
        for (; text[at] != '\n'; at++) {
            if (quote) {
                if (text[at] == '\\')
                    at++;
                else if (text[at] == quote)
                    quote = 0;
            } else if (text[at] == '"' || text[at] == '\'') {
                quote = text[at];
            } else if (!in_directive) {
                braces += (text[at] == '{') - (text[at] == '}');
                parens += (text[at] == '(') - (text[at] == ')');
            }
        }
        at++;
        if (in_directive) {
            if (text[at - 2] == '\\')
                continue;
            in_directive = false;

            /* One inside of a function belongs to it. */
            if (braces || (start < line && text[start] != '#'))
                continue;
        } else if (braces || parens ||
                   (text[at - 2] != ';' && text[at - 2] != '}' &&
                    strncmp(text + line, "__M_", 4))) {
            continue;
        }
        add_item(text, start, at);
        start = at;
    }
    if (start != source->size)
        fail("unfinished item", "at the end of the library");
}

/* Whether a program that names the function of @item has floating values. */
bool is_floating_item(const char *text, const item_t *item)
{
    char name[MAX_LINE_LEN];

    if (text[item->end - 2] == ')')
        return true;
    for (int at = item->start; at < item->end && text[at] != '{';) {
        at = next_name(text, at, item->end, name);
        if (!strcmp(name, "float") || !strcmp(name, "double"))
            return true;
    }
    return false;
}

/* A port to another system appends its own library to lib/c.c. Of two functions
 * with one name the later one stays.
 */
void drop_replaced_items(const char *text)
{
    for (int i = 0; i < items_idx; i++)
        for (int j = i + 1; j < items_idx; j++)
            if (ITEMS[i].kind == ITEM_FUNCTION &&
                ITEMS[j].kind == ITEM_FUNCTION &&
                text[ITEMS[i].end - 2] == '}' &&
                text[ITEMS[j].end - 2] == '}' &&
                !strcmp(ITEMS[i].names[0], ITEMS[j].names[0])) {
                ITEMS[i].kind = ITEM_ALWAYS;
                ITEMS[i].end = ITEMS[i].start;
                ITEMS[i].names[0][0] = 0;
                break;
            }
}

/* Emit the library as three functions: libc_names() tells __n() the name of
 * every function and the number of its item, and __a() the items that are
 * always there. libc_item() either tells __u() the items one of them uses or
 * adds its text.
 */
void load_items(char *file)
{
    strbuf_t *source = read_without_comments(file);
    char line[MAX_LINE_LEN], name[MAX_LINE_LEN];
    int part = 0;

    find_items(source);
    drop_replaced_items(source->elements);
    snprintf(line, sizeof(line), "#define LIBC_ITEMS %d\n", items_idx);
    write_str(line);
    for (int i = 0; i < items_idx; i++) {
        bool used[MAX_ITEMS], used_floating[MAX_ITEMS], floating = false;

        if (i % ITEMS_PER_PART == 0) {
            snprintf(line, sizeof(line),
                     "void libc_part_%d(int item, bool text) {\n", part++);
            write_str(line);
        }
        snprintf(line, sizeof(line), " if (item == %d) {\n  if (!text) {\n", i);
        write_str(line);
        memset(used, 0, sizeof(used));
        memset(used_floating, 0, sizeof(used_floating));
        for (int at = ITEMS[i].start; at < ITEMS[i].end;) {
            at = next_name(source->elements, at, ITEMS[i].end, name);

            /* What stands between these is for programs with floating values.
             */
            if (!strcmp(name, "__SHECC_FLOATING__"))
                floating = true;
            else if (!strcmp(name, "endif"))
                floating = false;
            for (int j = 0; j < items_idx && ITEMS[i].kind; j++)
                for (int k = 0; k < MAX_ITEM_NAMES; k++)
                    if (name[0] && !strcmp(name, ITEMS[j].names[k]) && i != j) {
                        if (floating)
                            used_floating[j] = true;
                        else
                            used[j] = true;
                    }
        }
        for (int j = 0; j < items_idx; j++) {
            /* Two macros may share the versions of one function. */
            if (i != j && ITEMS[i].kind == ITEM_FUNCTION &&
                !strcmp(ITEMS[i].names[0], ITEMS[j].names[0]))
                used[j] = true;
            if (!used[j] && !used_floating[j])
                continue;
            snprintf(line, sizeof(line), "   %s__u(%d);\n",
                     used[j] ? "" : "if (libc_floating) ", j);
            write_str(line);
        }
        write_str("   return;\n  }\n");
        for (int at = ITEMS[i].start; at < ITEMS[i].end; at++) {
            int len = 0;

            while (source->elements[at] != '\n' && len < MAX_LINE_LEN - 1)
                line[len++] = source->elements[at++];
            line[len] = 0;
            write_line(line);
        }
        write_str(" }\n");
        if (i % ITEMS_PER_PART == ITEMS_PER_PART - 1 || i == items_idx - 1)
            write_str("}\n");
    }

    write_str("void libc_item(int item, bool text) {\n");
    for (int i = 0; i < part; i++) {
        snprintf(line, sizeof(line),
                 " if (item < %d) { libc_part_%d(item, text); return; }\n",
                 (i + 1) * ITEMS_PER_PART, i);
        write_str(line);
    }
    write_str("}\nvoid libc_names(void) {\n");
    for (int i = 0; i < items_idx; i++) {
        /* Types and objects are there without being asked for. */
        if (ITEMS[i].kind != ITEM_FUNCTION) {
            snprintf(line, sizeof(line), "  __a(%d);\n", i);
            write_str(line);
            continue;
        }
        for (int k = 0; k < MAX_ITEM_NAMES && ITEMS[i].names[k][0]; k++) {
            write_str("  __n(\"");
            write_str(ITEMS[i].names[k]);
            snprintf(line, sizeof(line), "\", %d, %s);\n", i,
                     is_floating_item(source->elements, &ITEMS[i]) ? "true"
                                                                   : "false");
            write_str(line);
        }
    }
    write_str("}\n");
    strbuf_free(source);
}

void save_to(char *file)
{
    FILE *f = fopen(file, "wb");
    for (int i = 0; i < SOURCE->size; i++)
        fputc(SOURCE->elements[i], f);
    fclose(f);
}

int main(int argc, char *argv[])
{
    if (argc <= 3) {
        printf("Usage: inliner <input.c> <input.h> <output.inc>\n");
        return -1;
    }

    SOURCE = strbuf_create(DEFAULT_SOURCE_SIZE);

    write_str("/* Created by tools/inliner - DO NOT EDIT. */\n");

    /* The __c construct is inspired by the __asm keyword, which is used to
     * invoke the inline assembler. In a similar vein, __c aims to "inline C
     * code," allowing for the emission of specified C code as needed. e.g.,
     *   __c("int strlen(char *str) {\n");
     *   __c("    int i = 0;\n");
     *   __c("    while (str[i])\n");
     *   __c("        i++;\n");
     *   __c("    return i;\n");
     *   __c("}\n");
     */
    write_str("void __c(char *src) {\n");
    write_str("    strbuf_puts(LIBC_SRC, src);\n");
    write_str("}\n");
    write_str("bool libc_floating; /* the program has a floating value */\n");
    write_str("void __n(char *name, int item, bool is_floating);\n");
    write_str("void __a(int item);\n");
    write_str("void __u(int item);\n");
    load_items(argv[1]);
    load_from(argv[2], "libc_decl");

    save_to(argv[3]);
    strbuf_free(SOURCE);

    return 0;
}
