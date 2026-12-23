#include <stdio.h>
#include <stdlib.h>

#define MAX_ITEMS 8
#define SCALE_FACTOR 1.5f // trailing comment after macro

/*
 * Comprehensive valid C sample covering keywords, arrays,
 * numeric literals (decimal, octal, hex, binary, float),
 * characters, strings, pointers, structs, and operators.
 */
struct Point {
    double x;
    double y;
};

int main(void) {
    int values[MAX_ITEMS] = {0, 1, 017, 0x1A, 0b1010, 42, 100UL, 255};
    float ratios[3] = {3.14f, .5f, 2.5e-3f};
    char newline = '\n';
    char hex_char = '\x41';
    const char *label = "Lexical \"Analyzer\" OK";

    struct Point pt = {10., 20.5};
    struct Point *ptr = &pt;
    double sum = ptr->x + ptr->y;

    int mask = 0x0F;
    mask <<= 2;
    mask >>= 1;

    for (int i = 0; i < MAX_ITEMS; i++) {
        if (values[i] >= 10 && values[i] != 42) {
            printf("%s: values[%d] = %d (sum = %.2f)%c",
                   label, i, values[i], sum + ratios[0], newline);
        }
    }

    putchar(hex_char);
    return 0;
}
