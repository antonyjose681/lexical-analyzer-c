/*
 * Unit and Integration Test Suite for Lexical Analyzer
 */

#include "lexical.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define ASSERT_TRUE(cond)                                                          \
    do {                                                                           \
        if (!(cond)) {                                                             \
            fprintf(stderr, "  FAIL [%s:%d]: expected true: %s\n",                 \
                    __FILE__, __LINE__, #cond);                                    \
            return 1;                                                              \
        }                                                                          \
    } while (0)

#define ASSERT_EQ_INT(expected, actual)                                            \
    do {                                                                           \
        long _e = (long)(expected);                                                \
        long _a = (long)(actual);                                                  \
        if (_e != _a) {                                                            \
            fprintf(stderr, "  FAIL [%s:%d]: expected %ld, got %ld\n",             \
                    __FILE__, __LINE__, _e, _a);                                   \
            return 1;                                                              \
        }                                                                          \
    } while (0)

#define ASSERT_EQ_STR(expected, actual)                                            \
    do {                                                                           \
        if (strcmp((expected), (actual)) != 0) {                                   \
            fprintf(stderr, "  FAIL [%s:%d]: expected \"%s\", got \"%s\"\n",       \
                    __FILE__, __LINE__, (expected), (actual));                     \
            return 1;                                                              \
        }                                                                          \
    } while (0)

#define ASSERT_TOK(res, idx, expected_type, expected_lex)                          \
    do {                                                                           \
        ASSERT_TRUE((size_t)(idx) < (res).token_count);                            \
        ASSERT_EQ_INT((expected_type), (res).tokens[(idx)].type);                  \
        ASSERT_EQ_STR((expected_lex), (res).tokens[(idx)].lexeme);                 \
    } while (0)

static int run_test(const char *name, int (*fn)(void)) {
    g_tests_run++;
    int rc = fn();
    if (rc == 0) {
        printf("[PASS] %s\n", name);
    } else {
        printf("[FAIL] %s\n", name);
        g_tests_failed++;
    }
    return rc;
}

/* 1. Abstract example from design document: sum=3+2; (regression for + swallowed by number) */
static int test_expression_no_spaces(void) {
    const char *src = "sum=3+2;";
    LexerResult res;
    ASSERT_EQ_INT(0, lexer_analyze_string(src, strlen(src), NULL, &res));
    ASSERT_EQ_INT(0, res.error_count);
    ASSERT_EQ_INT(6, res.token_count);

    ASSERT_TOK(res, 0, TOKEN_IDENTIFIER, "sum");
    ASSERT_TOK(res, 1, TOKEN_OPERATOR, "=");
    ASSERT_TOK(res, 2, TOKEN_INT_LITERAL, "3");
    ASSERT_TOK(res, 3, TOKEN_OPERATOR, "+");
    ASSERT_TOK(res, 4, TOKEN_INT_LITERAL, "2");
    ASSERT_TOK(res, 5, TOKEN_DELIMITER, ";");

    lexer_result_free(&res);
    return 0;
}

/* 2. Keywords, Identifiers, Standard Functions, and Arrays */
static int test_keywords_identifiers_arrays(void) {
    const char *src =
        "inline int arr[10];\n"
        "int free = 0;\n"
        "printf(\"%d\", arr[0]);\n";
    LexerResult res;
    ASSERT_EQ_INT(0, lexer_analyze_string(src, strlen(src), NULL, &res));
    ASSERT_EQ_INT(0, res.error_count);

    ASSERT_TOK(res, 0, TOKEN_KEYWORD, "inline");
    ASSERT_TOK(res, 1, TOKEN_KEYWORD, "int");
    ASSERT_TOK(res, 2, TOKEN_ARRAY, "arr");
    ASSERT_TOK(res, 3, TOKEN_DELIMITER, "[");
    ASSERT_TOK(res, 4, TOKEN_INT_LITERAL, "10");
    ASSERT_TOK(res, 5, TOKEN_DELIMITER, "]");
    ASSERT_TOK(res, 6, TOKEN_DELIMITER, ";");

    /* 'free' as a variable name is NOT followed by '(' so stays Identifier */
    ASSERT_TOK(res, 7, TOKEN_KEYWORD, "int");
    ASSERT_TOK(res, 8, TOKEN_IDENTIFIER, "free");
    ASSERT_TOK(res, 9, TOKEN_OPERATOR, "=");
    ASSERT_TOK(res, 10, TOKEN_INT_LITERAL, "0");
    ASSERT_TOK(res, 11, TOKEN_DELIMITER, ";");

    /* 'printf' followed by '(' is classified as Function; 'arr' before '[' is Array */
    ASSERT_TOK(res, 12, TOKEN_FUNCTION, "printf");
    ASSERT_TOK(res, 13, TOKEN_DELIMITER, "(");
    ASSERT_TOK(res, 14, TOKEN_STRING_LITERAL, "\"%d\"");
    ASSERT_TOK(res, 15, TOKEN_DELIMITER, ",");
    ASSERT_TOK(res, 16, TOKEN_ARRAY, "arr");
    ASSERT_TOK(res, 17, TOKEN_DELIMITER, "[");
    ASSERT_TOK(res, 18, TOKEN_INT_LITERAL, "0");
    ASSERT_TOK(res, 19, TOKEN_DELIMITER, "]");
    ASSERT_TOK(res, 20, TOKEN_DELIMITER, ")");
    ASSERT_TOK(res, 21, TOKEN_DELIMITER, ";");

    lexer_result_free(&res);
    return 0;
}

/* 3. All numeric literal bases & floating-point formats */
static int test_numeric_literals_valid(void) {
    const char *src =
        "0 42 100UL 017 0755u 0x1A 0XFFull 0b1010 0B11 "
        "3.14 0.5 .25 10. 1e5 2.5e-3 1E+4f 3.14L";
    LexerResult res;
    ASSERT_EQ_INT(0, lexer_analyze_string(src, strlen(src), NULL, &res));
    ASSERT_EQ_INT(0, res.error_count);
    ASSERT_EQ_INT(17, res.token_count);

    ASSERT_TOK(res, 0, TOKEN_INT_LITERAL, "0");
    ASSERT_TOK(res, 1, TOKEN_INT_LITERAL, "42");
    ASSERT_TOK(res, 2, TOKEN_INT_LITERAL, "100UL");
    ASSERT_TOK(res, 3, TOKEN_OCTAL_LITERAL, "017");
    ASSERT_TOK(res, 4, TOKEN_OCTAL_LITERAL, "0755u");
    ASSERT_TOK(res, 5, TOKEN_HEX_LITERAL, "0x1A");
    ASSERT_TOK(res, 6, TOKEN_HEX_LITERAL, "0XFFull");
    ASSERT_TOK(res, 7, TOKEN_BINARY_LITERAL, "0b1010");
    ASSERT_TOK(res, 8, TOKEN_BINARY_LITERAL, "0B11");
    ASSERT_TOK(res, 9, TOKEN_FLOAT_LITERAL, "3.14");
    ASSERT_TOK(res, 10, TOKEN_FLOAT_LITERAL, "0.5");
    ASSERT_TOK(res, 11, TOKEN_FLOAT_LITERAL, ".25");
    ASSERT_TOK(res, 12, TOKEN_FLOAT_LITERAL, "10.");
    ASSERT_TOK(res, 13, TOKEN_FLOAT_LITERAL, "1e5");
    ASSERT_TOK(res, 14, TOKEN_FLOAT_LITERAL, "2.5e-3");
    ASSERT_TOK(res, 15, TOKEN_FLOAT_LITERAL, "1E+4f");
    ASSERT_TOK(res, 16, TOKEN_FLOAT_LITERAL, "3.14L");

    lexer_result_free(&res);
    return 0;
}

/* 4. Invalid numeric constants and digit-prefixed identifiers */
static int test_numeric_literals_invalid(void) {
    const char *src = "089 0x 0x1G 0b 0b102 3.14.15 1e+ 123abc";
    LexerResult res;
    ASSERT_EQ_INT(0, lexer_analyze_string(src, strlen(src), NULL, &res));
    ASSERT_EQ_INT(0, res.token_count);
    ASSERT_EQ_INT(8, res.error_count);

    ASSERT_EQ_STR("089", res.errors[0].lexeme);
    ASSERT_EQ_STR("0x", res.errors[1].lexeme);
    ASSERT_EQ_STR("0x1G", res.errors[2].lexeme);
    ASSERT_EQ_STR("0b", res.errors[3].lexeme);
    ASSERT_EQ_STR("0b102", res.errors[4].lexeme);
    ASSERT_EQ_STR("3.14.15", res.errors[5].lexeme);
    ASSERT_EQ_STR("1e+", res.errors[6].lexeme);
    ASSERT_EQ_STR("123abc", res.errors[7].lexeme);

    lexer_result_free(&res);
    return 0;
}

/* 5. Strings and Characters (valid escapes + error detection) */
static int test_strings_and_chars(void) {
    const char *src =
        "\"hello \\\"world\\\"\\n\" 'a' '\\n' '\\0' '\\012' '\\x41' '\\\\' '\\''";
    LexerResult res;
    ASSERT_EQ_INT(0, lexer_analyze_string(src, strlen(src), NULL, &res));
    ASSERT_EQ_INT(0, res.error_count);
    ASSERT_EQ_INT(8, res.token_count);

    ASSERT_TOK(res, 0, TOKEN_STRING_LITERAL, "\"hello \\\"world\\\"\\n\"");
    ASSERT_TOK(res, 1, TOKEN_CHAR_LITERAL, "'a'");
    ASSERT_TOK(res, 2, TOKEN_CHAR_LITERAL, "'\\n'");
    ASSERT_TOK(res, 3, TOKEN_CHAR_LITERAL, "'\\0'");
    ASSERT_TOK(res, 4, TOKEN_CHAR_LITERAL, "'\\012'");
    ASSERT_TOK(res, 5, TOKEN_CHAR_LITERAL, "'\\x41'");
    ASSERT_TOK(res, 6, TOKEN_CHAR_LITERAL, "'\\\\'");
    ASSERT_TOK(res, 7, TOKEN_CHAR_LITERAL, "'\\''");
    lexer_result_free(&res);

    const char *bad = "'' 'ab' '\\z' \"unterminated\n'x";
    ASSERT_EQ_INT(0, lexer_analyze_string(bad, strlen(bad), NULL, &res));
    ASSERT_EQ_INT(5, res.error_count);
    lexer_result_free(&res);
    return 0;
}

/* 6. Operators (1-, 2-, and 3-char) and delimiters */
static int test_operators_and_delimiters(void) {
    const char *src = "a <<= 1; b >>= 2; void f(int x, ...); p->v += ~x ? 1 : 0;";
    LexerResult res;
    ASSERT_EQ_INT(0, lexer_analyze_string(src, strlen(src), NULL, &res));
    ASSERT_EQ_INT(0, res.error_count);

    ASSERT_TOK(res, 1, TOKEN_OPERATOR, "<<=");
    ASSERT_TOK(res, 5, TOKEN_OPERATOR, ">>=");
    ASSERT_TOK(res, 14, TOKEN_OPERATOR, "...");
    ASSERT_TOK(res, 18, TOKEN_OPERATOR, "->");
    ASSERT_TOK(res, 20, TOKEN_OPERATOR, "+=");
    ASSERT_TOK(res, 21, TOKEN_OPERATOR, "~");
    ASSERT_TOK(res, 23, TOKEN_OPERATOR, "?");
    ASSERT_TOK(res, 25, TOKEN_DELIMITER, ":");

    lexer_result_free(&res);
    return 0;
}

/* 7. Preprocessor directives with spaces, comments, and line continuations */
static int test_preprocessor_and_comments(void) {
    const char *src =
        "#include <stdio.h>\n"
        "#define A 1 // trailing comment\n"
        "#define B \\\n"
        "    2\n"
        "/* multi\n"
        "   line */\n"
        "int x = A + B;\n";
    LexerResult res;
    ASSERT_EQ_INT(0, lexer_analyze_string(src, strlen(src), NULL, &res));
    ASSERT_EQ_INT(0, res.error_count);

    ASSERT_TOK(res, 0, TOKEN_PREPROCESSOR, "#include <stdio.h>");
    ASSERT_TOK(res, 1, TOKEN_PREPROCESSOR, "#define A 1");
    ASSERT_EQ_INT(2, res.tokens[1].line);
    ASSERT_TOK(res, 2, TOKEN_PREPROCESSOR, "#define B      2");
    ASSERT_EQ_INT(3, res.tokens[2].line);
    ASSERT_TOK(res, 3, TOKEN_KEYWORD, "int");
    ASSERT_EQ_INT(7, res.tokens[3].line);

    lexer_result_free(&res);

    /* Unterminated multi-line comment */
    const char *unterm = "int a; /* never ends";
    ASSERT_EQ_INT(0, lexer_analyze_string(unterm, strlen(unterm), NULL, &res));
    ASSERT_EQ_INT(1, res.error_count);
    ASSERT_EQ_STR("/*", res.errors[0].lexeme);
    lexer_result_free(&res);
    return 0;
}

/* 8. Bracket matching stack (unclosed, unmatched, and cross-nested) */
static int test_bracket_matching(void) {
    const char *bad1 = "int a = (1 + [2]); int b = ([1)];";
    LexerResult res;
    ASSERT_EQ_INT(0, lexer_analyze_string(bad1, strlen(bad1), NULL, &res));
    ASSERT_TRUE(res.error_count >= 1);
    lexer_result_free(&res);

    const char *bad2 = "int main(void) { int a[3; }";
    ASSERT_EQ_INT(0, lexer_analyze_string(bad2, strlen(bad2), NULL, &res));
    ASSERT_TRUE(res.error_count >= 1);
    lexer_result_free(&res);

    /* Disabling bracket check should suppress bracket errors */
    LexerOptions opts = lexer_default_options();
    opts.check_brackets = 0;
    ASSERT_EQ_INT(0, lexer_analyze_string(bad2, strlen(bad2), &opts, &res));
    ASSERT_EQ_INT(0, res.error_count);
    lexer_result_free(&res);
    return 0;
}

/* 9. Windows CRLF line endings & very long string literal (no buffer overflow) */
static int test_crlf_and_long_token(void) {
    size_t payload_len = 2048;
    char *big = (char *)malloc(payload_len + 64);
    ASSERT_TRUE(big != NULL);

    strcpy(big, "char *s = \"");
    memset(big + 11, 'A', payload_len);
    strcpy(big + 11 + payload_len, "\";\r\nint z = 1;\r\n");

    LexerResult res;
    ASSERT_EQ_INT(0, lexer_analyze_string(big, strlen(big), NULL, &res));
    ASSERT_EQ_INT(0, res.error_count);
    ASSERT_TOK(res, 4, TOKEN_STRING_LITERAL, res.tokens[4].lexeme);
    ASSERT_EQ_INT((long)(payload_len + 2), (long)strlen(res.tokens[4].lexeme));
    ASSERT_TOK(res, 6, TOKEN_KEYWORD, "int");
    ASSERT_EQ_INT(2, res.tokens[6].line);
    ASSERT_EQ_INT(1, res.tokens[6].column);

    lexer_result_free(&res);
    free(big);
    return 0;
}

/* 10. Integration tests against example C files */
static int test_example_files(void) {
    LexerResult res;

    ASSERT_EQ_INT(0, lexer_analyze_file("examples/tables.c", NULL, &res));
    ASSERT_EQ_INT(0, res.error_count);
    ASSERT_TRUE(res.token_count > 50);
    lexer_result_free(&res);

    ASSERT_EQ_INT(0, lexer_analyze_file("examples/sample_valid.c", NULL, &res));
    ASSERT_EQ_INT(0, res.error_count);
    ASSERT_TRUE(res.counts[TOKEN_ARRAY] >= 3);
    ASSERT_TRUE(res.counts[TOKEN_FLOAT_LITERAL] >= 4);
    ASSERT_TRUE(res.counts[TOKEN_HEX_LITERAL] >= 2);
    ASSERT_TRUE(res.counts[TOKEN_OCTAL_LITERAL] >= 1);
    ASSERT_TRUE(res.counts[TOKEN_BINARY_LITERAL] >= 1);
    ASSERT_TRUE(res.counts[TOKEN_PREPROCESSOR] >= 4);
    lexer_result_free(&res);

    ASSERT_EQ_INT(0, lexer_analyze_file("examples/sample_errors.c", NULL, &res));
    ASSERT_TRUE(res.error_count >= 9);
    lexer_result_free(&res);

    return 0;
}

int main(void) {
    printf("Running Lexical Analyzer test suite...\n\n");

    run_test("expression_no_spaces", test_expression_no_spaces);
    run_test("keywords_identifiers_arrays", test_keywords_identifiers_arrays);
    run_test("numeric_literals_valid", test_numeric_literals_valid);
    run_test("numeric_literals_invalid", test_numeric_literals_invalid);
    run_test("strings_and_chars", test_strings_and_chars);
    run_test("operators_and_delimiters", test_operators_and_delimiters);
    run_test("preprocessor_and_comments", test_preprocessor_and_comments);
    run_test("bracket_matching", test_bracket_matching);
    run_test("crlf_and_long_token", test_crlf_and_long_token);
    run_test("example_files", test_example_files);

    printf("\nSummary: %d/%d tests passed.\n", g_tests_run - g_tests_failed, g_tests_run);
    return g_tests_failed == 0 ? 0 : 1;
}
