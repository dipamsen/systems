#include <stdio.h>
#include "utils.h"

int cat(int argc, char **argv) {
    (void)argc;
    (void)argv;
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
