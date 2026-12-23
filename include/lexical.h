/*
 * Lexical Analyzer for a Subset of C
 *
 * Public interface for tokenizing C source code into structured tokens
 * with line/column tracking, numeric/literal validation, array recognition,
 * preprocessor handling, and delimiter balance diagnostics.
 */

#ifndef LEXICAL_H
#define LEXICAL_H

#include <stddef.h>
#include <stdio.h>

#define LEXER_VERSION "2.0.0"

typedef enum {
    TOKEN_KEYWORD = 0,
    TOKEN_IDENTIFIER,
    TOKEN_FUNCTION,
    TOKEN_ARRAY,
    TOKEN_INT_LITERAL,
    TOKEN_FLOAT_LITERAL,
    TOKEN_HEX_LITERAL,
    TOKEN_OCTAL_LITERAL,
    TOKEN_BINARY_LITERAL,
    TOKEN_STRING_LITERAL,
    TOKEN_CHAR_LITERAL,
    TOKEN_OPERATOR,
    TOKEN_DELIMITER,
    TOKEN_PREPROCESSOR,
    TOKEN_ERROR,
    TOKEN_EOF,
    TOKEN_TYPE_COUNT
} TokenType;

typedef struct {
    TokenType type;
    char *lexeme;
    int line;
    int column;
} Token;

typedef struct {
    int line;
    int column;
    char *lexeme;
    char *message;
} LexerError;

typedef struct {
    int include_preprocessor; /* 1 = emit TOKEN_PREPROCESSOR, 0 = ignore */
    int check_brackets;       /* 1 = validate (), {}, [] nesting */
} LexerOptions;

typedef struct {
    Token *tokens;
    size_t token_count;
    size_t token_capacity;

    LexerError *errors;
    size_t error_count;
    size_t error_capacity;

    size_t counts[TOKEN_TYPE_COUNT];
    int lines_processed;
} LexerResult;

/* Default options initializer */
LexerOptions lexer_default_options(void);

/* Result lifecycle */
void lexer_result_init(LexerResult *result);
void lexer_result_free(LexerResult *result);

/* Core analysis entry points (return 0 on I/O success, -1 on I/O or alloc failure) */
int lexer_analyze_string(const char *source,
                         size_t length,
                         const LexerOptions *options,
                         LexerResult *result);

int lexer_analyze_file(const char *filepath,
                       const LexerOptions *options,
                       LexerResult *result);

/* Token & classification helpers */
const char *lexer_token_type_name(TokenType type);
int lexer_is_keyword(const char *word);
int lexer_is_std_function(const char *word);
int lexer_is_valid_octal(const char *token);
int lexer_is_valid_hexadecimal(const char *token);
int lexer_is_valid_binary(const char *token);
int lexer_is_valid_decimal(const char *token);
int lexer_is_valid_float(const char *token);

/* Output formatting helpers */
void lexer_print_table(FILE *out, const char *filename, const LexerResult *result);
void lexer_print_compact(FILE *out, const char *filename, const LexerResult *result);
void lexer_print_json(FILE *out, const char *filename, const LexerResult *result);
void lexer_print_summary(FILE *out, const LexerResult *result);
void lexer_print_errors(FILE *out, const char *filename, const LexerResult *result);

#endif /* LEXICAL_H */
