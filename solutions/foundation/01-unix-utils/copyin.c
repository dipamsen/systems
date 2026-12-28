#include <stdio.h>

int main(void) {
    int ch;

    while ((ch = getchar()) != EOF) {
        if (putchar(ch) == EOF) {
            return 1;
        }
    }

    if (ferror(stdin)) {
        clearerr(stdin);
        return 1;
    }

    if (fflush(stdout) == EOF) {
        return 1;
    }

    return 0;
}
