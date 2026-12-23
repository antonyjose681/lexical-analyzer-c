/* Sample file intentionally containing lexical errors for demonstration */

int main(void) {
    int 123bad = 0;
    int bad_oct = 089;
    int bad_hex = 0x1G;
    int bad_bin = 0b102;
    float bad_flt = 3.14.15;
    char empty_ch = '';
    char multi_ch = 'ab';
    const char *msg = "unterminated string
    int stray = 10 @ 2;
    int arr[5 = {1, 2, 3};
    return 0;
}
