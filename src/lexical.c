/*
 * Lexical Analyzer for a Subset of C — Core Engine
 */

#include "lexical.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * Keyword and Standard Function Tables
 * ========================================================================= */

static const char *const C_KEYWORDS[] = {
    /* ANSI C89 / C90 */
    "auto", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "float", "for", "goto", "if",
    "int", "long", "register", "return", "short", "signed", "sizeof", "static",
    "struct", "switch", "typedef", "union", "unsigned", "void", "volatile",
    "while",
    /* C99 additions */
    "inline", "restrict", "_Bool", "_Complex", "_Imaginary"
};

static const char *const STD_FUNCTIONS[] = {
    "printf", "scanf", "fprintf", "fscanf", "sprintf", "snprintf",
    "puts", "gets", "fgets", "fputs", "putc", "getc", "fputc", "fgetc",
    "putchar", "getchar", "malloc", "calloc", "realloc", "free",
    "strlen", "strcpy", "strncpy", "strcmp", "strncmp", "strcat",
    "memcpy", "memset", "exit"
};

/* =========================================================================
 * Internal Utilities: Safe Allocation & Dynamic String Buffer
 * ========================================================================= */

static char *str_dup_range(const char *src, size_t len) {
    char *copy = (char *)malloc(len + 1);
    if (!copy) {
        return NULL;
    }
    if (len > 0) {
        memcpy(copy, src, len);
    }
    copy[len] = '\0';
    return copy;
}

static char *str_dup(const char *src) {
    return str_dup_range(src, strlen(src));
}

typedef struct {
    char *data;
    size_t len;
    size_t cap;
    int oom;
} StrBuf;

static void sb_init(StrBuf *sb) {
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
    sb->oom = 0;
}

static int sb_push(StrBuf *sb, char c) {
    if (sb->oom) {
        return 0;
    }
    if (sb->len + 1 >= sb->cap) {
        size_t new_cap = sb->cap == 0 ? 32 : sb->cap * 2;
        char *grown = (char *)realloc(sb->data, new_cap);
        if (!grown) {
            sb->oom = 1;
            return 0;
        }
        sb->data = grown;
        sb->cap = new_cap;
    }
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
    return 1;
}

static void sb_trim_right(StrBuf *sb) {
    while (sb->len > 0) {
        unsigned char c = (unsigned char)sb->data[sb->len - 1];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            sb->data[--sb->len] = '\0';
        } else {
            break;
        }
    }
}

static void sb_free(StrBuf *sb) {
    free(sb->data);
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
    sb->oom = 0;
}

/* =========================================================================
 * Delimiter Stack for Bracket Matching
 * ========================================================================= */

typedef struct {
    char open_char;
    int line;
    int column;
} BracketEntry;

typedef struct {
    BracketEntry *items;
    size_t count;
    size_t cap;
    int oom;
} BracketStack;

static void bs_init(BracketStack *bs) {
    bs->items = NULL;
    bs->count = 0;
    bs->cap = 0;
    bs->oom = 0;
}

static int bs_push(BracketStack *bs, char ch, int line, int col) {
    if (bs->oom) {
        return 0;
    }
    if (bs->count >= bs->cap) {
        size_t new_cap = bs->cap == 0 ? 16 : bs->cap * 2;
        BracketEntry *grown = (BracketEntry *)realloc(bs->items, new_cap * sizeof(BracketEntry));
        if (!grown) {
            bs->oom = 1;
            return 0;
        }
        bs->items = grown;
        bs->cap = new_cap;
    }
    bs->items[bs->count].open_char = ch;
    bs->items[bs->count].line = line;
    bs->items[bs->count].column = col;
    bs->count++;
    return 1;
}

static void bs_free(BracketStack *bs) {
    free(bs->items);
    bs->items = NULL;
    bs->count = 0;
    bs->cap = 0;
}

static char matching_close(char open_ch) {
    switch (open_ch) {
        case '(': return ')';
        case '{': return '}';
        case '[': return ']';
        default:  return '\0';
    }
}

/* =========================================================================
 * Scanner State
 * ========================================================================= */

typedef struct {
    const char *src;
    size_t len;
    size_t pos;
    int line;
    int col;
    int at_line_start;
    int oom;
    LexerOptions opts;
    LexerResult *res;
    BracketStack brackets;
} Scanner;

static int at_end(const Scanner *s) {
    return s->pos >= s->len;
}

static char peek_at(const Scanner *s, size_t offset) {
    if (s->pos + offset >= s->len) {
        return '\0';
    }
    return s->src[s->pos + offset];
}

static char advance(Scanner *s) {
    if (s->pos >= s->len) {
        return '\0';
    }
    char c = s->src[s->pos++];
    if (c == '\r') {
        if (s->pos < s->len && s->src[s->pos] == '\n') {
            s->pos++;
        }
        s->line++;
        s->col = 1;
        s->at_line_start = 1;
        return '\n';
    }
    if (c == '\n') {
        s->line++;
        s->col = 1;
        s->at_line_start = 1;
        return '\n';
    }
    s->col++;
    return c;
}

static int add_token(Scanner *s, TokenType type, const char *lexeme, int line, int col) {
    LexerResult *r = s->res;
    if (r->token_count >= r->token_capacity) {
        size_t new_cap = r->token_capacity == 0 ? 64 : r->token_capacity * 2;
        Token *grown = (Token *)realloc(r->tokens, new_cap * sizeof(Token));
        if (!grown) {
            s->oom = 1;
            return 0;
        }
        r->tokens = grown;
        r->token_capacity = new_cap;
    }

    char *copy = str_dup(lexeme);
    if (!copy) {
        s->oom = 1;
        return 0;
    }

    r->tokens[r->token_count].type = type;
    r->tokens[r->token_count].lexeme = copy;
    r->tokens[r->token_count].line = line;
    r->tokens[r->token_count].column = col;
    r->token_count++;

    if (type < TOKEN_TYPE_COUNT) {
        r->counts[type]++;
    }
    return 1;
}

static int add_error(Scanner *s, int line, int col, const char *lexeme, const char *message) {
    LexerResult *r = s->res;
    if (r->error_count >= r->error_capacity) {
        size_t new_cap = r->error_capacity == 0 ? 16 : r->error_capacity * 2;
        LexerError *grown = (LexerError *)realloc(r->errors, new_cap * sizeof(LexerError));
        if (!grown) {
            s->oom = 1;
            return 0;
        }
        r->errors = grown;
        r->error_capacity = new_cap;
    }

    char *lex_copy = str_dup(lexeme ? lexeme : "");
    char *msg_copy = str_dup(message ? message : "Lexical error");
    if (!lex_copy || !msg_copy) {
        free(lex_copy);
        free(msg_copy);
        s->oom = 1;
        return 0;
    }

    r->errors[r->error_count].line = line;
    r->errors[r->error_count].column = col;
    r->errors[r->error_count].lexeme = lex_copy;
    r->errors[r->error_count].message = msg_copy;
    r->error_count++;
    r->counts[TOKEN_ERROR]++;
    return 1;
}

/* =========================================================================
 * Public Classification & Validation Helpers
 * ========================================================================= */

LexerOptions lexer_default_options(void) {
    LexerOptions opts;
    opts.include_preprocessor = 1;
    opts.check_brackets = 1;
    return opts;
}

void lexer_result_init(LexerResult *result) {
    if (!result) {
        return;
    }
    memset(result, 0, sizeof(*result));
}

void lexer_result_free(LexerResult *result) {
    if (!result) {
        return;
    }
    for (size_t i = 0; i < result->token_count; i++) {
        free(result->tokens[i].lexeme);
    }
    free(result->tokens);

    for (size_t i = 0; i < result->error_count; i++) {
        free(result->errors[i].lexeme);
        free(result->errors[i].message);
    }
    free(result->errors);

    memset(result, 0, sizeof(*result));
}

const char *lexer_token_type_name(TokenType type) {
    switch (type) {
        case TOKEN_KEYWORD:        return "Keyword";
        case TOKEN_IDENTIFIER:     return "Identifier";
        case TOKEN_FUNCTION:       return "Function";
        case TOKEN_ARRAY:          return "Array";
        case TOKEN_INT_LITERAL:    return "Integer";
        case TOKEN_FLOAT_LITERAL:  return "Float";
        case TOKEN_HEX_LITERAL:    return "Hexadecimal";
        case TOKEN_OCTAL_LITERAL:  return "Octal";
        case TOKEN_BINARY_LITERAL: return "Binary";
        case TOKEN_STRING_LITERAL: return "String";
        case TOKEN_CHAR_LITERAL:   return "Character";
        case TOKEN_OPERATOR:       return "Operator";
        case TOKEN_DELIMITER:      return "Delimiter";
        case TOKEN_PREPROCESSOR:   return "Preprocessor";
        case TOKEN_ERROR:          return "Error";
        case TOKEN_EOF:            return "EOF";
        default:                   return "Unknown";
    }
}

int lexer_is_keyword(const char *word) {
    if (!word) {
        return 0;
    }
    size_t count = sizeof(C_KEYWORDS) / sizeof(C_KEYWORDS[0]);
    for (size_t i = 0; i < count; i++) {
        if (strcmp(word, C_KEYWORDS[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

int lexer_is_std_function(const char *word) {
    if (!word) {
        return 0;
    }
    size_t count = sizeof(STD_FUNCTIONS) / sizeof(STD_FUNCTIONS[0]);
    for (size_t i = 0; i < count; i++) {
        if (strcmp(word, STD_FUNCTIONS[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static int is_valid_int_suffix(const char *s) {
    if (!s || *s == '\0') {
        return 1;
    }
    int u_count = 0;
    int l_count = 0;
    char l_char = '\0';

    for (size_t i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == 'u' || c == 'U') {
            u_count++;
            if (u_count > 1) {
                return 0;
            }
            /* Cannot put u between two l's like lul */
            if (l_count == 1 && (s[i + 1] == 'l' || s[i + 1] == 'L')) {
                return 0;
            }
        } else if (c == 'l' || c == 'L') {
            if (l_count == 0) {
                l_char = c;
            } else if (l_count == 1) {
                if (c != l_char) {
                    return 0; /* Mixing l and L like lL is invalid in C */
                }
            } else {
                return 0;
            }
            l_count++;
        } else {
            return 0;
        }
    }
    return 1;
}

static int is_valid_float_suffix(const char *s) {
    if (!s || *s == '\0') {
        return 1;
    }
    if (s[1] != '\0') {
        return 0;
    }
    return (s[0] == 'f' || s[0] == 'F' || s[0] == 'l' || s[0] == 'L');
}

int lexer_is_valid_octal(const char *token) {
    if (!token || token[0] != '0' || token[1] == '\0') {
        return 0;
    }
    size_t i = 1;
    size_t digits = 0;
    while (token[i] != '\0' && token[i] >= '0' && token[i] <= '7') {
        digits++;
        i++;
    }
    if (digits == 0) {
        return 0;
    }
    return is_valid_int_suffix(token + i);
}

int lexer_is_valid_hexadecimal(const char *token) {
    if (!token || token[0] != '0' || (token[1] != 'x' && token[1] != 'X')) {
        return 0;
    }
    size_t i = 2;
    size_t digits = 0;
    while (token[i] != '\0' && isxdigit((unsigned char)token[i])) {
        digits++;
        i++;
    }
    if (digits == 0) {
        return 0;
    }
    return is_valid_int_suffix(token + i);
}

int lexer_is_valid_binary(const char *token) {
    if (!token || token[0] != '0' || (token[1] != 'b' && token[1] != 'B')) {
        return 0;
    }
    size_t i = 2;
    size_t digits = 0;
    while (token[i] == '0' || token[i] == '1') {
        digits++;
        i++;
    }
    if (digits == 0) {
        return 0;
    }
    return is_valid_int_suffix(token + i);
}

int lexer_is_valid_decimal(const char *token) {
    if (!token || token[0] == '\0') {
        return 0;
    }
    if (token[0] == '0') {
        /* 0 with optional integer suffix like 0u, 0L is decimal zero */
        return is_valid_int_suffix(token + 1);
    }
    size_t i = 0;
    size_t digits = 0;
    while (token[i] != '\0' && isdigit((unsigned char)token[i])) {
        digits++;
        i++;
    }
    if (digits == 0) {
        return 0;
    }
    return is_valid_int_suffix(token + i);
}

int lexer_is_valid_float(const char *token) {
    if (!token || token[0] == '\0') {
        return 0;
    }
    size_t i = 0;
    size_t int_digits = 0;
    size_t frac_digits = 0;
    int has_dot = 0;
    int has_exp = 0;

    while (isdigit((unsigned char)token[i])) {
        int_digits++;
        i++;
    }

    if (token[i] == '.') {
        has_dot = 1;
        i++;
        while (isdigit((unsigned char)token[i])) {
            frac_digits++;
            i++;
        }
    }

    if (int_digits == 0 && frac_digits == 0) {
        return 0;
    }

    if (token[i] == 'e' || token[i] == 'E') {
        has_exp = 1;
        i++;
        if (token[i] == '+' || token[i] == '-') {
            i++;
        }
        size_t exp_digits = 0;
        while (isdigit((unsigned char)token[i])) {
            exp_digits++;
            i++;
        }
        if (exp_digits == 0) {
            return 0;
        }
    }

    if (!has_dot && !has_exp) {
        return 0;
    }

    return is_valid_float_suffix(token + i);
}

/* =========================================================================
 * Token Scanners
 * ========================================================================= */

static void skip_single_line_comment(Scanner *s) {
    /* Skip opening "//" */
    advance(s);
    advance(s);

    while (!at_end(s)) {
        char c = peek_at(s, 0);
        if (c == '\\') {
            char next = peek_at(s, 1);
            if (next == '\n' || next == '\r') {
                advance(s);
                advance(s);
                continue;
            }
        }
        if (c == '\n' || c == '\r') {
            advance(s);
            return;
        }
        advance(s);
    }
}

static void skip_multi_line_comment(Scanner *s) {
    int start_line = s->line;
    int start_col = s->col;

    /* Skip opening "/" and "*" */
    advance(s);
    advance(s);

    while (!at_end(s)) {
        if (peek_at(s, 0) == '*' && peek_at(s, 1) == '/') {
            advance(s);
            advance(s);
            return;
        }
        advance(s);
    }

    add_error(s, start_line, start_col, "/*", "Unterminated multi-line comment");
}

static void scan_preprocessor(Scanner *s) {
    int start_line = s->line;
    int start_col = s->col;
    s->at_line_start = 0;
    StrBuf sb;
    sb_init(&sb);

    int in_str = 0;
    int in_chr = 0;

    while (!at_end(s)) {
        char c = peek_at(s, 0);

        if (c == '\n' || c == '\r') {
            break;
        }

        /* Handle backslash line continuation */
        if (c == '\\' && (peek_at(s, 1) == '\n' || peek_at(s, 1) == '\r')) {
            advance(s);
            advance(s);
            sb_push(&sb, ' ');
            continue;
        }

        /* Stop at trailing comments outside strings/chars */
        if (!in_str && !in_chr && c == '/') {
            char next = peek_at(s, 1);
            if (next == '/') {
                skip_single_line_comment(s);
                break;
            }
            if (next == '*') {
                skip_multi_line_comment(s);
                sb_push(&sb, ' ');
                continue;
            }
        }

        if (!in_chr && c == '"') {
            in_str = !in_str;
        } else if (!in_str && c == '\'') {
            in_chr = !in_chr;
        } else if ((in_str || in_chr) && c == '\\' && !at_end(s)) {
            sb_push(&sb, advance(s));
            if (!at_end(s) && peek_at(s, 0) != '\n' && peek_at(s, 0) != '\r') {
                sb_push(&sb, advance(s));
            }
            continue;
        }

        sb_push(&sb, advance(s));
    }

    sb_trim_right(&sb);
    if (sb.oom) {
        s->oom = 1;
    } else if (s->opts.include_preprocessor && sb.data) {
        add_token(s, TOKEN_PREPROCESSOR, sb.data, start_line, start_col);
    }

    sb_free(&sb);
}

static char peek_next_non_hspace(const Scanner *s) {
    size_t offset = 0;
    while (s->pos + offset < s->len) {
        char c = s->src[s->pos + offset];
        if (c == ' ' || c == '\t') {
            offset++;
            continue;
        }
        return c;
    }
    return '\0';
}

static void scan_identifier(Scanner *s) {
    int start_line = s->line;
    int start_col = s->col;
    s->at_line_start = 0;
    StrBuf sb;
    sb_init(&sb);

    while (!at_end(s)) {
        unsigned char c = (unsigned char)peek_at(s, 0);
        if (isalnum(c) || c == '_') {
            sb_push(&sb, advance(s));
        } else {
            break;
        }
    }

    if (sb.oom || !sb.data) {
        s->oom = 1;
        sb_free(&sb);
        return;
    }

    TokenType type;
    if (lexer_is_keyword(sb.data)) {
        type = TOKEN_KEYWORD;
    } else {
        char next = peek_next_non_hspace(s);
        if (next == '[') {
            type = TOKEN_ARRAY;
        } else if (next == '(' && lexer_is_std_function(sb.data)) {
            type = TOKEN_FUNCTION;
        } else {
            type = TOKEN_IDENTIFIER;
        }
    }

    add_token(s, type, sb.data, start_line, start_col);
    sb_free(&sb);
}

static void scan_number(Scanner *s) {
    int start_line = s->line;
    int start_col = s->col;
    s->at_line_start = 0;
    StrBuf sb;
    sb_init(&sb);

    int starts_with_dot = (peek_at(s, 0) == '.');
    int is_hex_prefix = (!starts_with_dot && peek_at(s, 0) == '0' &&
                         (peek_at(s, 1) == 'x' || peek_at(s, 1) == 'X'));
    int is_bin_prefix = (!starts_with_dot && peek_at(s, 0) == '0' &&
                         (peek_at(s, 1) == 'b' || peek_at(s, 1) == 'B'));

    if (is_hex_prefix || is_bin_prefix) {
        sb_push(&sb, advance(s));
        sb_push(&sb, advance(s));
        while (!at_end(s)) {
            unsigned char c = (unsigned char)peek_at(s, 0);
            if (isalnum(c) || c == '_') {
                sb_push(&sb, advance(s));
            } else {
                break;
            }
        }
    } else {
        char prev = '\0';
        while (!at_end(s)) {
            unsigned char c = (unsigned char)peek_at(s, 0);
            if (isalnum(c) || c == '_') {
                prev = advance(s);
                sb_push(&sb, prev);
            } else if (c == '.') {
                /* Avoid consuming ellipsis "..." */
                if (peek_at(s, 1) == '.' && peek_at(s, 2) == '.') {
                    break;
                }
                prev = advance(s);
                sb_push(&sb, prev);
            } else if ((c == '+' || c == '-') && (prev == 'e' || prev == 'E')) {
                prev = advance(s);
                sb_push(&sb, prev);
            } else {
                break;
            }
        }
    }

    if (sb.oom || !sb.data) {
        s->oom = 1;
        sb_free(&sb);
        return;
    }

    const char *tok = sb.data;

    if (is_hex_prefix) {
        if (lexer_is_valid_hexadecimal(tok)) {
            add_token(s, TOKEN_HEX_LITERAL, tok, start_line, start_col);
        } else {
            add_error(s, start_line, start_col, tok, "Invalid hexadecimal constant");
        }
    } else if (is_bin_prefix) {
        if (lexer_is_valid_binary(tok)) {
            add_token(s, TOKEN_BINARY_LITERAL, tok, start_line, start_col);
        } else {
            add_error(s, start_line, start_col, tok, "Invalid binary constant");
        }
    } else {
        int has_dot = (strchr(tok, '.') != NULL);
        int has_exp = (strchr(tok, 'e') != NULL || strchr(tok, 'E') != NULL);

        if (has_dot || has_exp) {
            if (lexer_is_valid_float(tok)) {
                add_token(s, TOKEN_FLOAT_LITERAL, tok, start_line, start_col);
            } else {
                add_error(s, start_line, start_col, tok, "Invalid floating-point constant");
            }
        } else if (tok[0] == '0' && tok[1] != '\0' && isdigit((unsigned char)tok[1])) {
            if (lexer_is_valid_octal(tok)) {
                add_token(s, TOKEN_OCTAL_LITERAL, tok, start_line, start_col);
            } else {
                add_error(s, start_line, start_col, tok, "Invalid octal constant");
            }
        } else if (lexer_is_valid_decimal(tok)) {
            add_token(s, TOKEN_INT_LITERAL, tok, start_line, start_col);
        } else {
            add_error(s, start_line, start_col, tok, "Invalid identifier (cannot start with a digit)");
        }
    }

    sb_free(&sb);
}

static void scan_string(Scanner *s) {
    int start_line = s->line;
    int start_col = s->col;
    s->at_line_start = 0;
    StrBuf sb;
    sb_init(&sb);

    sb_push(&sb, advance(s)); /* Opening '"' */
    int terminated = 0;

    while (!at_end(s)) {
        char c = peek_at(s, 0);
        if (c == '"') {
            sb_push(&sb, advance(s));
            terminated = 1;
            break;
        }
        if (c == '\n' || c == '\r') {
            break;
        }
        if (c == '\\') {
            if (peek_at(s, 1) == '\n' || peek_at(s, 1) == '\r') {
                /* Line continuation inside string literal */
                advance(s);
                advance(s);
                continue;
            }
            sb_push(&sb, advance(s));
            if (!at_end(s) && peek_at(s, 0) != '\n' && peek_at(s, 0) != '\r') {
                sb_push(&sb, advance(s));
            }
            continue;
        }
        sb_push(&sb, advance(s));
    }

    if (sb.oom || !sb.data) {
        s->oom = 1;
    } else if (!terminated) {
        add_error(s, start_line, start_col, sb.data, "Unterminated string literal");
    } else {
        add_token(s, TOKEN_STRING_LITERAL, sb.data, start_line, start_col);
    }

    sb_free(&sb);
}

static int is_valid_char_escape(const char *content, size_t len) {
    if (len < 2 || content[0] != '\\') {
        return 0;
    }
    char esc = content[1];
    switch (esc) {
        case 'a': case 'b': case 'f': case 'n': case 'r':
        case 't': case 'v': case '\\': case '\'': case '"': case '?':
            return len == 2;
        case 'x': {
            if (len < 3) {
                return 0;
            }
            for (size_t i = 2; i < len; i++) {
                if (!isxdigit((unsigned char)content[i])) {
                    return 0;
                }
            }
            return 1;
        }
        default:
            /* Octal escape sequence: 1 to 3 octal digits */
            if (esc >= '0' && esc <= '7') {
                if (len > 4) {
                    return 0;
                }
                for (size_t i = 1; i < len; i++) {
                    if (content[i] < '0' || content[i] > '7') {
                        return 0;
                    }
                }
                return 1;
            }
            return 0;
    }
}

static void scan_char(Scanner *s) {
    int start_line = s->line;
    int start_col = s->col;
    s->at_line_start = 0;
    StrBuf sb;
    sb_init(&sb);

    sb_push(&sb, advance(s)); /* Opening '\'' */
    int terminated = 0;

    while (!at_end(s)) {
        char c = peek_at(s, 0);
        if (c == '\'') {
            sb_push(&sb, advance(s));
            terminated = 1;
            break;
        }
        if (c == '\n' || c == '\r') {
            break;
        }
        if (c == '\\') {
            sb_push(&sb, advance(s));
            if (!at_end(s) && peek_at(s, 0) != '\n' && peek_at(s, 0) != '\r') {
                sb_push(&sb, advance(s));
            }
            continue;
        }
        sb_push(&sb, advance(s));
    }

    if (sb.oom || !sb.data) {
        s->oom = 1;
        sb_free(&sb);
        return;
    }

    if (!terminated) {
        add_error(s, start_line, start_col, sb.data, "Unterminated character literal");
    } else {
        size_t content_len = sb.len >= 2 ? sb.len - 2 : 0;
        const char *content = sb.data + 1;

        if (content_len == 0) {
            add_error(s, start_line, start_col, sb.data, "Empty character literal");
        } else if (content[0] == '\\') {
            if (is_valid_char_escape(content, content_len)) {
                add_token(s, TOKEN_CHAR_LITERAL, sb.data, start_line, start_col);
            } else {
                add_error(s, start_line, start_col, sb.data,
                          "Invalid escape sequence in character literal");
            }
        } else if (content_len == 1) {
            add_token(s, TOKEN_CHAR_LITERAL, sb.data, start_line, start_col);
        } else {
            add_error(s, start_line, start_col, sb.data,
                      "Character literal must contain exactly one character");
        }
    }

    sb_free(&sb);
}

static void handle_bracket(Scanner *s, char ch, int line, int col) {
    if (!s->opts.check_brackets) {
        return;
    }

    if (ch == '(' || ch == '{' || ch == '[') {
        if (!bs_push(&s->brackets, ch, line, col)) {
            s->oom = 1;
        }
        return;
    }

    if (ch == ')' || ch == '}' || ch == ']') {
        char sym[2] = {ch, '\0'};
        if (s->brackets.count == 0) {
            char msg[64];
            snprintf(msg, sizeof(msg), "Unmatched closing '%c'", ch);
            add_error(s, line, col, sym, msg);
            return;
        }

        BracketEntry top = s->brackets.items[s->brackets.count - 1];
        char expected = matching_close(top.open_char);
        if (expected == ch) {
            s->brackets.count--;
        } else {
            char msg[128];
            snprintf(msg, sizeof(msg),
                     "Mismatched delimiter: expected '%c' (for '%c' at line %d, col %d), found '%c'",
                     expected, top.open_char, top.line, top.column, ch);
            add_error(s, line, col, sym, msg);
        }
    }
}

static void scan_operator_or_delimiter(Scanner *s) {
    int start_line = s->line;
    int start_col = s->col;
    char c0 = peek_at(s, 0);
    char c1 = peek_at(s, 1);
    char c2 = peek_at(s, 2);

    /* Three-character operators */
    if ((c0 == '<' && c1 == '<' && c2 == '=') ||
        (c0 == '>' && c1 == '>' && c2 == '=') ||
        (c0 == '.' && c1 == '.' && c2 == '.')) {
        char op[4] = {c0, c1, c2, '\0'};
        advance(s);
        advance(s);
        advance(s);
        add_token(s, TOKEN_OPERATOR, op, start_line, start_col);
        s->at_line_start = 0;
        return;
    }

    /* Two-character operators */
    if ((c0 == '+' && (c1 == '+' || c1 == '=')) ||
        (c0 == '-' && (c1 == '-' || c1 == '=' || c1 == '>')) ||
        (c0 == '*' && c1 == '=') ||
        (c0 == '/' && c1 == '=') ||
        (c0 == '%' && c1 == '=') ||
        (c0 == '=' && c1 == '=') ||
        (c0 == '!' && c1 == '=') ||
        (c0 == '<' && (c1 == '=' || c1 == '<')) ||
        (c0 == '>' && (c1 == '=' || c1 == '>')) ||
        (c0 == '&' && (c1 == '&' || c1 == '=')) ||
        (c0 == '|' && (c1 == '|' || c1 == '=')) ||
        (c0 == '^' && c1 == '=')) {
        char op[3] = {c0, c1, '\0'};
        advance(s);
        advance(s);
        add_token(s, TOKEN_OPERATOR, op, start_line, start_col);
        s->at_line_start = 0;
        return;
    }

    /* Single-character operators */
    if (c0 == '+' || c0 == '-' || c0 == '*' || c0 == '/' || c0 == '%' ||
        c0 == '=' || c0 == '!' || c0 == '<' || c0 == '>' || c0 == '&' ||
        c0 == '|' || c0 == '^' || c0 == '~' || c0 == '?') {
        char op[2] = {c0, '\0'};
        advance(s);
        add_token(s, TOKEN_OPERATOR, op, start_line, start_col);
        s->at_line_start = 0;
        return;
    }

    /* Delimiters / punctuators */
    if (c0 == ';' || c0 == '{' || c0 == '}' || c0 == '(' || c0 == ')' ||
        c0 == '[' || c0 == ']' || c0 == ',' || c0 == '.' || c0 == ':') {
        char delim[2] = {c0, '\0'};
        advance(s);
        add_token(s, TOKEN_DELIMITER, delim, start_line, start_col);
        handle_bracket(s, c0, start_line, start_col);
        s->at_line_start = 0;
        return;
    }

    /* Unrecognized character */
    char unknown[2] = {c0, '\0'};
    advance(s);
    add_error(s, start_line, start_col, unknown, "Unrecognized character");
    s->at_line_start = 0;
}

/* =========================================================================
 * Core Analysis Entry Points
 * ========================================================================= */

int lexer_analyze_string(const char *source,
                         size_t length,
                         const LexerOptions *options,
                         LexerResult *result) {
    if (!source || !result) {
        return -1;
    }

    lexer_result_init(result);

    Scanner s;
    memset(&s, 0, sizeof(s));
    s.src = source;
    s.len = length;
    s.pos = 0;
    s.line = 1;
    s.col = 1;
    s.at_line_start = 1;
    s.opts = options ? *options : lexer_default_options();
    s.res = result;
    bs_init(&s.brackets);

    while (!at_end(&s) && !s.oom) {
        unsigned char c = (unsigned char)peek_at(&s, 0);

        /* Whitespace */
        if (isspace(c)) {
            advance(&s);
            continue;
        }

        /* Comments */
        if (c == '/' && peek_at(&s, 1) == '/') {
            skip_single_line_comment(&s);
            continue;
        }
        if (c == '/' && peek_at(&s, 1) == '*') {
            skip_multi_line_comment(&s);
            continue;
        }

        /* Preprocessor directive at line start */
        if (c == '#' && s.at_line_start) {
            scan_preprocessor(&s);
            continue;
        }

        /* Identifiers, keywords, functions, and arrays */
        if (isalpha(c) || c == '_') {
            scan_identifier(&s);
            continue;
        }

        /* Numeric literals (including leading-dot floats like .5) */
        if (isdigit(c) || (c == '.' && isdigit((unsigned char)peek_at(&s, 1)))) {
            scan_number(&s);
            continue;
        }

        /* String literals */
        if (c == '"') {
            scan_string(&s);
            continue;
        }

        /* Character literals */
        if (c == '\'') {
            scan_char(&s);
            continue;
        }

        /* Operators, delimiters, or unrecognized characters */
        scan_operator_or_delimiter(&s);
    }

    /* Report any unclosed opening delimiters */
    if (!s.oom && s.opts.check_brackets) {
        for (size_t i = s.brackets.count; i > 0; i--) {
            BracketEntry entry = s.brackets.items[i - 1];
            char sym[2] = {entry.open_char, '\0'};
            char msg[96];
            snprintf(msg, sizeof(msg),
                     "Unclosed '%c' (missing matching '%c')",
                     entry.open_char, matching_close(entry.open_char));
            add_error(&s, entry.line, entry.column, sym, msg);
        }
    }

    result->lines_processed = (length == 0) ? 0 : s.line;
    bs_free(&s.brackets);

    if (s.oom) {
        lexer_result_free(result);
        return -1;
    }

    return 0;
}

int lexer_analyze_file(const char *filepath,
                       const LexerOptions *options,
                       LexerResult *result) {
    if (!filepath || !result) {
        return -1;
    }

    FILE *fp = fopen(filepath, "rb");
    if (!fp) {
        return -1;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return -1;
    }

    long size = ftell(fp);
    if (size < 0) {
        fclose(fp);
        return -1;
    }
    rewind(fp);

    size_t buf_size = (size_t)size;
    char *buffer = (char *)malloc(buf_size + 1);
    if (!buffer) {
        fclose(fp);
        return -1;
    }

    size_t read_bytes = 0;
    if (buf_size > 0) {
        read_bytes = fread(buffer, 1, buf_size, fp);
        if (read_bytes != buf_size && ferror(fp)) {
            free(buffer);
            fclose(fp);
            return -1;
        }
    }
    buffer[read_bytes] = '\0';
    fclose(fp);

    int status = lexer_analyze_string(buffer, read_bytes, options, result);
    free(buffer);
    return status;
}

/* =========================================================================
 * Output Formatters
 * ========================================================================= */

static void print_table_separator(FILE *out) {
    fprintf(out, "+----------+-----------------+-----------------------------------------+\n");
}

void lexer_print_table(FILE *out, const char *filename, const LexerResult *result) {
    if (!out || !result) {
        return;
    }
    fprintf(out, "\nLexical Analysis of: %s\n", filename ? filename : "<stdin>");
    print_table_separator(out);
    fprintf(out, "| Line:Col | Type            | Value                                   |\n");
    print_table_separator(out);

    for (size_t i = 0; i < result->token_count; i++) {
        const Token *t = &result->tokens[i];
        char loc[32];
        snprintf(loc, sizeof(loc), "%d:%d", t->line, t->column);
        fprintf(out, "| %-8s | %-15s | %-39s |\n",
                loc, lexer_token_type_name(t->type), t->lexeme);
    }

    print_table_separator(out);
}

void lexer_print_compact(FILE *out, const char *filename, const LexerResult *result) {
    if (!out || !result) {
        return;
    }
    const char *name = filename ? filename : "<stdin>";
    fprintf(out, "Open    : %s : Success\n", name);
    fprintf(out, "Parsing : %s : Started\n\n", name);

    for (size_t i = 0; i < result->token_count; i++) {
        const Token *t = &result->tokens[i];
        fprintf(out, "%-15s : %s\n", lexer_token_type_name(t->type), t->lexeme);
    }

    fprintf(out, "\nParsing : %s : Done\n", name);
}

static void print_json_escaped(FILE *out, const char *str) {
    fputc('"', out);
    for (size_t i = 0; str && str[i] != '\0'; i++) {
        unsigned char c = (unsigned char)str[i];
        switch (c) {
            case '"':  fputs("\\\"", out); break;
            case '\\': fputs("\\\\", out); break;
            case '\b': fputs("\\b", out);  break;
            case '\f': fputs("\\f", out);  break;
            case '\n': fputs("\\n", out);  break;
            case '\r': fputs("\\r", out);  break;
            case '\t': fputs("\\t", out);  break;
            default:
                if (c < 0x20) {
                    fprintf(out, "\\u%04x", c);
                } else {
                    fputc(c, out);
                }
                break;
        }
    }
    fputc('"', out);
}

void lexer_print_json(FILE *out, const char *filename, const LexerResult *result) {
    if (!out || !result) {
        return;
    }
    fprintf(out, "{\n");
    fprintf(out, "  \"file\": ");
    print_json_escaped(out, filename ? filename : "<stdin>");
    fprintf(out, ",\n");
    fprintf(out, "  \"lines\": %d,\n", result->lines_processed);
    fprintf(out, "  \"token_count\": %zu,\n", result->token_count);
    fprintf(out, "  \"error_count\": %zu,\n", result->error_count);

    fprintf(out, "  \"tokens\": [\n");
    for (size_t i = 0; i < result->token_count; i++) {
        const Token *t = &result->tokens[i];
        fprintf(out, "    {\"line\": %d, \"column\": %d, \"type\": ", t->line, t->column);
        print_json_escaped(out, lexer_token_type_name(t->type));
        fprintf(out, ", \"value\": ");
        print_json_escaped(out, t->lexeme);
        fprintf(out, "}%s\n", (i + 1 < result->token_count) ? "," : "");
    }
    fprintf(out, "  ],\n");

    fprintf(out, "  \"errors\": [\n");
    for (size_t i = 0; i < result->error_count; i++) {
        const LexerError *e = &result->errors[i];
        fprintf(out, "    {\"line\": %d, \"column\": %d, \"lexeme\": ", e->line, e->column);
        print_json_escaped(out, e->lexeme);
        fprintf(out, ", \"message\": ");
        print_json_escaped(out, e->message);
        fprintf(out, "}%s\n", (i + 1 < result->error_count) ? "," : "");
    }
    fprintf(out, "  ]\n");
    fprintf(out, "}\n");
}

void lexer_print_summary(FILE *out, const LexerResult *result) {
    if (!out || !result) {
        return;
    }
    fprintf(out, "\nToken Summary:\n");
    fprintf(out, "+-----------------+--------+\n");
    fprintf(out, "| Category        | Count  |\n");
    fprintf(out, "+-----------------+--------+\n");
    for (int t = 0; t < TOKEN_ERROR; t++) {
        if (result->counts[t] > 0) {
            fprintf(out, "| %-15s | %6zu |\n",
                    lexer_token_type_name((TokenType)t), result->counts[t]);
        }
    }
    fprintf(out, "+-----------------+--------+\n");
    fprintf(out, "| %-15s | %6zu |\n", "Total Tokens", result->token_count);
    fprintf(out, "| %-15s | %6zu |\n", "Errors", result->error_count);
    fprintf(out, "+-----------------+--------+\n");
}

void lexer_print_errors(FILE *out, const char *filename, const LexerResult *result) {
    if (!out || !result || result->error_count == 0) {
        return;
    }
    const char *name = filename ? filename : "<stdin>";
    fprintf(out, "\nLexical Errors (%zu):\n", result->error_count);
    for (size_t i = 0; i < result->error_count; i++) {
        const LexerError *e = &result->errors[i];
        fprintf(out, "  %s:%d:%d: error: %s (near '%s')\n",
                name, e->line, e->column, e->message, e->lexeme);
    }
}
