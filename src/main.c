/*
 * Lexical Analyzer for a Subset of C — Command-Line Interface
 */

#include "lexical.h"

#include <stdio.h>
#include <string.h>

typedef enum {
    FORMAT_TABLE = 0,
    FORMAT_COMPACT,
    FORMAT_JSON
} OutputFormat;

static void print_usage(FILE *out, const char *prog) {
    fprintf(out,
            "Usage: %s [options] <file.c>\n"
            "\n"
            "Options:\n"
            "  -f, --format <fmt>     Output format: table (default), compact, json\n"
            "  -s, --summary          Print token count summary\n"
            "      --no-preprocessor  Omit preprocessor directives from token output\n"
            "      --no-brackets      Disable delimiter/bracket matching checks\n"
            "  -v, --version          Show version information\n"
            "  -h, --help             Show this help message\n",
            prog);
}

int main(int argc, char *argv[]) {
    OutputFormat format = FORMAT_TABLE;
    LexerOptions options = lexer_default_options();
    int show_summary = 0;
    const char *filepath = NULL;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            print_usage(stdout, argv[0]);
            return 0;
        }
        if (strcmp(arg, "-v") == 0 || strcmp(arg, "--version") == 0) {
            printf("lexer %s\n", LEXER_VERSION);
            return 0;
        }
        if (strcmp(arg, "-s") == 0 || strcmp(arg, "--summary") == 0) {
            show_summary = 1;
            continue;
        }
        if (strcmp(arg, "--no-preprocessor") == 0) {
            options.include_preprocessor = 0;
            continue;
        }
        if (strcmp(arg, "--no-brackets") == 0) {
            options.check_brackets = 0;
            continue;
        }
        if (strcmp(arg, "-f") == 0 || strcmp(arg, "--format") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: %s requires an argument (table, compact, or json)\n", arg);
                return 1;
            }
            const char *fmt = argv[++i];
            if (strcmp(fmt, "table") == 0) {
                format = FORMAT_TABLE;
            } else if (strcmp(fmt, "compact") == 0) {
                format = FORMAT_COMPACT;
            } else if (strcmp(fmt, "json") == 0) {
                format = FORMAT_JSON;
            } else {
                fprintf(stderr, "Error: unknown format '%s' (expected table, compact, or json)\n", fmt);
                return 1;
            }
            continue;
        }
        if (arg[0] == '-' && arg[1] != '\0') {
            fprintf(stderr, "Error: unknown option '%s'\n\n", arg);
            print_usage(stderr, argv[0]);
            return 1;
        }
        if (filepath != NULL) {
            fprintf(stderr, "Error: multiple input files specified ('%s' and '%s')\n",
                    filepath, arg);
            return 1;
        }
        filepath = arg;
    }

    if (filepath == NULL) {
        print_usage(stderr, argv[0]);
        return 1;
    }

    LexerResult result;
    lexer_result_init(&result);

    if (lexer_analyze_file(filepath, &options, &result) != 0) {
        fprintf(stderr, "Error: failed to read file '%s'\n", filepath);
        return 1;
    }

    switch (format) {
        case FORMAT_TABLE:
            lexer_print_table(stdout, filepath, &result);
            if (show_summary) {
                lexer_print_summary(stdout, &result);
            }
            if (result.error_count > 0) {
                lexer_print_errors(stderr, filepath, &result);
                fprintf(stderr, "\nAnalysis failed with %zu error(s).\n", result.error_count);
            } else {
                printf("\nAnalysis complete: %zu token(s), 0 errors.\n", result.token_count);
            }
            break;

        case FORMAT_COMPACT:
            lexer_print_compact(stdout, filepath, &result);
            if (show_summary) {
                lexer_print_summary(stdout, &result);
            }
            if (result.error_count > 0) {
                lexer_print_errors(stderr, filepath, &result);
            }
            break;

        case FORMAT_JSON:
            lexer_print_json(stdout, filepath, &result);
            break;
    }

    int exit_code = (result.error_count > 0) ? 1 : 0;
    lexer_result_free(&result);
    return exit_code;
}
