/*
 * shecc - Self-Hosting and Educational C Compiler.
 *
 * shecc is freely redistributable under the BSD 2 clause license. See the file
 * "LICENSE" for information on usage and redistribution of this file.
 */

/* The embedded library, of which a program gets the functions that it uses, as
 * a linker takes members from an archive. tools/inliner cuts lib/c.c into items
 * and works out which of them use which.
 */

#include "../../out/libc.inc"


static hashmap_t *libc_functions; /* name to its place in libc_state */
static char libc_state[LIBC_ITEMS];
static int libc_waiting[LIBC_ITEMS];
static int libc_waiting_idx;

#define LIBC_WANTED 1 /* a function that the program needs */
#define LIBC_ALWAYS 2 /* a type, an object, a prototype or a directive */
#define LIBC_FOLLOWED 4
#define LIBC_FLOATING 8 /* a function with floating arguments or result */

/* Item @item always belongs to the library. */
void __a(int item)
{
    libc_state[item] = LIBC_ALWAYS;
}

/* Item @item defines the function @name. */
void __n(char *name, int item, bool is_floating)
{
    if (is_floating)
        libc_state[item] |= LIBC_FLOATING;
    if (!hashmap_contains(libc_functions, name))
        hashmap_put_borrowed(libc_functions, name, &libc_state[item]);
}

/* Something in the program uses item @item. */
void __u(int item)
{
    if (libc_state[item] & LIBC_FOLLOWED)
        return;
    libc_state[item] |= LIBC_WANTED | LIBC_FOLLOWED;
    libc_waiting[libc_waiting_idx++] = item;
}

static void use_libc_function(char *name)
{
    char *state = hashmap_get(libc_functions, name);

    if (!state)
        return;
    if (*state & LIBC_FLOATING)
        libc_floating = true;
    __u(state - libc_state);
}

/* The token after @tk that is not layout. */
static token_t *next_solid(token_t *tk)
{
    do
        tk = tk->next;
    while (tk && (tk->kind == T_newline || tk->kind == T_whitespace ||
                  tk->kind == T_tab));
    return tk;
}

/* Whether @tk begins a declaration rather than an expression: a keyword, two
 * names in a row, perhaps with stars in between, or `int (a)[n]`.
 */
static bool starts_declaration(token_t *tk)
{
    if (tk->kind == T_struct || tk->kind == T_union || tk->kind == T_enum ||
        tk->kind == T_typedef || tk->kind == T_static || tk->kind == T_const ||
        tk->kind == T_volatile || tk->kind == T_register ||
        tk->kind == T_auto || tk->kind == T_unsigned || tk->kind == T_signed ||
        tk->kind == T_long || tk->kind == T_float || tk->kind == T_double)
        return true;
    if (tk->kind != T_identifier)
        return false;
    tk = next_solid(tk);
    if (tk && tk->kind == T_open_bracket) {
        tk = next_solid(tk);
        if (!tk || tk->kind != T_identifier)
            return false;
        tk = next_solid(tk);
        if (!tk || tk->kind != T_close_bracket)
            return false;
        tk = next_solid(tk);
        return tk && tk->kind == T_open_square;
    }
    while (tk && (tk->kind == T_asterisk || tk->kind == T_const ||
                  tk->kind == T_volatile || tk->kind == T_restrict))
        tk = next_solid(tk);
    return tk && tk->kind == T_identifier;
}

/* Take what the program at @tk uses. A variable length array needs functions
 * that it does not name, so look for the bounds of arrays that are declared
 * inside of a function and name something. One too many costs little.
 */
static void find_libc_uses(token_t *tk)
{
    int depth = 0, bound = 0;
    bool at_start = true, in_declaration = false, in_initializer = false;

    for (; tk; tk = next_solid(tk)) {
        if (at_start) {
            in_declaration = depth && starts_declaration(tk);
            in_initializer = false;
        }
        at_start = false;
        switch (tk->kind) {
        case T_identifier:
            use_libc_function(tk->literal);
            if (bound && !in_initializer) {
                use_libc_function("abort");
                use_libc_function("__shecc_vla_alloc");
                use_libc_function("__shecc_vla_free");
            }
            break;
        case T_float:
        case T_double:
        case T_floating:
            libc_floating = true;
            break;
        case T_open_square:
            bound += in_declaration;
            break;
        case T_close_square:
            bound -= in_declaration;
            break;
        case T_assign:
            in_initializer = true;
            break;
        case T_comma:
            in_initializer = false;
            break;
        case T_open_curly:
            depth++;
            at_start = true;
            break;
        case T_close_curly:
            depth--;
            at_start = true;
            break;
        case T_open_bracket:
        case T_close_bracket:
        case T_colon:
        case T_semicolon:
        case T_else:
        case T_do:
            at_start = !bound && !in_declaration;
            if (tk->kind == T_semicolon)
                at_start = true;
            break;
        default:
            break;
        }
    }
}

/* Put the @declarations of the library and the functions it needs in front of
 * the program at @tk.
 */
static token_t *add_library(token_t *declarations, token_t *tk)
{
    token_t *last = declarations;

    while (last->next)
        last = last->next;
    if (!dynlink) {
        libc_functions = hashmap_create(1024);
        libc_names();
        use_libc_function("__start");
        find_libc_uses(tk);
        while (libc_waiting_idx)
            libc_item(libc_waiting[--libc_waiting_idx], false);
        hashmap_free(libc_functions);

        LIBC_SRC = strbuf_create(4096);
        for (int i = 0; i < LIBC_ITEMS; i++)
            if (libc_state[i] & (LIBC_WANTED | LIBC_ALWAYS))
                libc_item(i, true);
        last->next =
            preprocess_library(gen_libc_tokens("lib/c.c"), libc_floating);
        while (last->next)
            last = last->next;
    }
    last->next = tk;
    return declarations;
}
