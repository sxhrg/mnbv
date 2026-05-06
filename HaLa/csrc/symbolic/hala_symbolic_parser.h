/**
 * hala_symbolic_parser.h - Mathematical expression string parser for HaLa
 *
 * Industrial-grade Pratt / recursive-descent parser that converts an input
 * string into a HalaSymExpr expression tree.  Pure C API, C++ callable via
 * extern "C".
 *
 * Supported syntax (see grammar summary below):
 *   literals, symbols, arithmetic, relational, logical, function calls,
 *   lists, subscripts, assignment forms, calculus operators, lambda.
 *
 * Operator precedence (low → high):
 *   1. = := ->
 *   2. ||
 *   3. &&
 *   4. == != < <= > >=
 *   5. + -
 *   6. * /
 *   7. unary - !
 *   8. ^ (right-associative)
 *   9. function call, subscript []
 */
#pragma once
#ifndef HALA_SYMBOLIC_PARSER_H
#define HALA_SYMBOLIC_PARSER_H

#include "hala_symbolic_expr.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Token kinds
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum HalaSymTokenKind {
    TOK_EOF         =  0,  /* end of input                          */

    /* Literals */
    TOK_INTEGER     =  1,  /* 42, 0xFF, 0b1010                      */
    TOK_FLOAT       =  2,  /* 3.14, 1e-5, .5                        */
    TOK_IDENT       =  3,  /* x, sin, alpha, x_1                    */
    TOK_STRING      =  4,  /* "hello"                               */

    /* Arithmetic operators */
    TOK_PLUS        =  5,  /* +                                     */
    TOK_MINUS       =  6,  /* -                                     */
    TOK_STAR        =  7,  /* *                                     */
    TOK_SLASH       =  8,  /* /                                     */
    TOK_CARET       =  9,  /* ^                                     */

    /* Unary / logical */
    TOK_BANG        = 10,  /* !                                     */

    /* Relational */
    TOK_EQ          = 11,  /* ==                                    */
    TOK_NE          = 12,  /* !=                                    */
    TOK_LT          = 13,  /* <                                     */
    TOK_LE          = 14,  /* <=                                    */
    TOK_GT          = 15,  /* >                                     */
    TOK_GE          = 16,  /* >=                                    */

    /* Logical binary */
    TOK_AND         = 17,  /* &&                                    */
    TOK_OR          = 18,  /* ||                                    */

    /* Assignment / rule forms */
    TOK_ASSIGN      = 19,  /* =  (context-sensitive: not ==)        */
    TOK_ARROW       = 20,  /* ->                                    */
    TOK_COLON_EQ    = 21,  /* :=                                    */

    /* Grouping */
    TOK_LPAREN      = 22,  /* (                                     */
    TOK_RPAREN      = 23,  /* )                                     */
    TOK_LBRACKET    = 24,  /* [                                     */
    TOK_RBRACKET    = 25,  /* ]                                     */
    TOK_LBRACE      = 26,  /* {                                     */
    TOK_RBRACE      = 27,  /* }                                     */

    /* Punctuation */
    TOK_COMMA       = 28,  /* ,                                     */
    TOK_SEMICOLON   = 29,  /* ;                                     */
    TOK_COLON       = 30,  /* :                                     */
    TOK_DOT         = 31,  /* .                                     */
    TOK_DOTDOT      = 32,  /* ..                                    */
    TOK_UNDERSCORE  = 33,  /* _  (standalone, not part of ident)    */
    TOK_HASH        = 34,  /* #                                     */
    TOK_AT          = 35,  /* @                                     */
    TOK_PIPE        = 36,  /* |                                     */
    TOK_QUESTION    = 37,  /* ?                                     */

    /* Error sentinel */
    TOK_ERROR       = 38,  /* unrecognised character / bad literal  */

    TOK_COUNT       = 39
} HalaSymTokenKind;

/* ═══════════════════════════════════════════════════════════════════
 * Source location
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Identifies a position within the input string.
 * All fields are 1-based except offset (0-based byte index).
 */
typedef struct {
    uint32_t line;    /* 1-based line number                        */
    uint32_t col;     /* 1-based column number (UTF-8 code units)   */
    uint32_t offset;  /* byte offset from start of input            */
} HalaSymSourceLoc;

/* ═══════════════════════════════════════════════════════════════════
 * Token
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * A single lexical token produced by HalaSymLexer.
 *
 * The sval pointer for TOK_IDENT and TOK_STRING is interned inside the
 * owning HalaSymContext and remains valid for the lifetime of that context.
 */
typedef struct {
    HalaSymTokenKind kind;
    HalaSymSourceLoc loc;      /* start position of this token in the input  */
    uint32_t         length;   /* byte length of the token text               */
    union {
        int64_t     ival;      /* TOK_INTEGER: parsed integer value           */
        double      fval;      /* TOK_FLOAT:   parsed floating-point value    */
        const char* sval;      /* TOK_IDENT, TOK_STRING: interned C string    */
    } data;
} HalaSymToken;

/* ═══════════════════════════════════════════════════════════════════
 * Lexer  (opaque handle)
 * ═══════════════════════════════════════════════════════════════════ */

/** Opaque lexer state.  Allocate with hala_sym_lexer_create(). */
typedef struct HalaSymLexer HalaSymLexer;

/**
 * Create a lexer for the NUL-terminated (or length-bounded) input string.
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param input     Pointer to the input text; must not be NULL.
 * @param input_len Byte length of input, or (uint32_t)-1 to use strlen().
 * @return          New lexer, or NULL on allocation failure.
 */
HALA_EXPORT HalaSymLexer* hala_sym_lexer_create(HalaSymContext* ctx,
                                                  const char*     input,
                                                  uint32_t        input_len);

/**
 * Destroy a lexer and release its internal resources.
 * lexer may be NULL (no-op).
 */
HALA_EXPORT void hala_sym_lexer_destroy(HalaSymLexer* lexer);

/**
 * Consume and return the next token from the input stream.
 * Returns a token with kind == TOK_EOF when the input is exhausted.
 * lexer must not be NULL.
 */
HALA_EXPORT HalaSymToken hala_sym_lexer_next(HalaSymLexer* lexer);

/**
 * Return the next token without consuming it (look-ahead by one).
 * Repeated calls return the same token until hala_sym_lexer_next() is called.
 * lexer must not be NULL.
 */
HALA_EXPORT HalaSymToken hala_sym_lexer_peek(HalaSymLexer* lexer);

/**
 * Return the current source position (start of the next token to be read).
 * lexer must not be NULL.
 */
HALA_EXPORT HalaSymSourceLoc hala_sym_lexer_loc(const HalaSymLexer* lexer);

/* ═══════════════════════════════════════════════════════════════════
 * Parse error record
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * A single parse or lex error with its source location and a human-readable
 * description.  The parser collects errors and attempts to recover so that
 * multiple errors can be reported in a single pass.
 */
typedef struct {
    HalaSymSourceLoc loc;
    char             message[256]; /* NUL-terminated UTF-8 error description */
} HalaSymParseError;

/* ═══════════════════════════════════════════════════════════════════
 * Parse result
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * The result of a hala_sym_parse() call.
 *
 * On success:  expr != NULL, error_count == 0.
 * On failure:  expr == NULL (or a partial tree), error_count > 0.
 *
 * The errors array is heap-allocated and must be freed by calling
 * hala_sym_parse_result_free().  The expr tree is owned by the context
 * and must NOT be freed separately.
 */
typedef struct {
    HalaSymExpr*       expr;           /* root of the parsed expression tree  */
    HalaSymParseError* errors;         /* dynamically allocated error array   */
    uint32_t           error_count;    /* number of valid entries in errors[] */
    uint32_t           error_capacity; /* allocated capacity of errors[]      */
} HalaSymParseResult;

/* ═══════════════════════════════════════════════════════════════════
 * Parser API
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Parse a complete mathematical expression from a NUL-terminated string.
 *
 * The parser implements a Pratt (top-down operator precedence) strategy
 * combined with recursive descent for special forms.  It performs error
 * recovery so that multiple errors may be reported in a single call.
 *
 * Supported constructs:
 *   - Integer literals:          42, -7, 0xFF, 0b1010
 *   - Float literals:            3.14, 1e-5, .5, 2.0E+3
 *   - Symbol identifiers:        x, alpha, x_1
 *   - String literals:           "hello"
 *   - Arithmetic:                a+b, a-b, a*b, a/b, a^b, -a
 *   - Comparison:                a==b, a!=b, a<b, a<=b, a>b, a>=b
 *   - Logical:                   a&&b, a||b, !a
 *   - Parenthesised expr:        (a + b)
 *   - Function call:             sin(x), f(x, y, z)
 *   - List literal:              {1, 2, 3}
 *   - Subscript:                 a[i], M[i][j]
 *   - Eager assignment:          x = expr
 *   - Delayed assignment:        x := expr
 *   - Rewrite rule:              lhs -> rhs
 *   - Piecewise:                 Piecewise(cond1, val1, cond2, val2, ...)
 *   - Derivative:                D(expr, x)  or  Derivative(expr, x)
 *   - Integral (indefinite):     Integrate(expr, x)
 *   - Integral (definite):       Integrate(expr, x, a, b)
 *   - Limit:                     Limit(expr, x, a)
 *   - Sum:                       Sum(expr, {i, a, b})
 *   - Product:                   Product(expr, {i, a, b})
 *   - Lambda:                    x |-> expr
 *
 * @param ctx   Owning symbolic context; must not be NULL.
 * @param input NUL-terminated expression string; must not be NULL.
 * @return      HalaSymParseResult; call hala_sym_parse_result_free() when done.
 */
HALA_EXPORT HalaSymParseResult hala_sym_parse(HalaSymContext* ctx,
                                               const char*     input);

/**
 * Release the error array inside a HalaSymParseResult.
 *
 * This function frees result->errors and zeroes the error fields.
 * It does NOT release result->expr (that is owned by the context).
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param result Pointer to the result to clean up; must not be NULL.
 */
HALA_EXPORT void hala_sym_parse_result_free(HalaSymContext*    ctx,
                                             HalaSymParseResult* result);

/* ═══════════════════════════════════════════════════════════════════
 * Grammar reference (informational)
 * ═══════════════════════════════════════════════════════════════════
 *
 * Operator precedence table (binding power, low → high):
 *
 *   Level 1  (right-assoc)  =  :=  ->
 *   Level 2  (left-assoc)   ||
 *   Level 3  (left-assoc)   &&
 *   Level 4  (left-assoc)   ==  !=  <  <=  >  >=
 *   Level 5  (left-assoc)   +  -
 *   Level 6  (left-assoc)   *  /
 *   Level 7  (prefix)       unary-  !
 *   Level 8  (right-assoc)  ^
 *   Level 9  (postfix)      f(...)  a[...]
 *
 * BNF sketch:
 *
 *   expr        ::= assign_expr
 *   assign_expr ::= or_expr ( ('=' | ':=' | '->') assign_expr )?
 *   or_expr     ::= and_expr ( '||' and_expr )*
 *   and_expr    ::= cmp_expr ( '&&' cmp_expr )*
 *   cmp_expr    ::= add_expr ( ('=='|'!='|'<'|'<='|'>'|'>=') add_expr )*
 *   add_expr    ::= mul_expr ( ('+'|'-') mul_expr )*
 *   mul_expr    ::= unary_expr ( ('*'|'/') unary_expr )*
 *   unary_expr  ::= ('-'|'!') unary_expr | pow_expr
 *   pow_expr    ::= postfix_expr ( '^' unary_expr )?
 *   postfix_expr::= primary ( '(' arg_list ')' | '[' expr ']' )*
 *   primary     ::= INTEGER | FLOAT | STRING
 *                 | IDENT
 *                 | '(' expr ')'
 *                 | '{' list_items '}'
 *                 | lambda_expr
 *   lambda_expr ::= IDENT '|->' expr
 *   list_items  ::= ( expr (',' expr)* )?
 *   arg_list    ::= ( expr (',' expr)* )?
 *
 * Special-form identifiers resolved during parsing:
 *   Piecewise, D, Derivative, Integrate, Limit, Sum, Product
 *
 * ═══════════════════════════════════════════════════════════════════ */

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_PARSER_H */
