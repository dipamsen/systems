#include <stdint.h>
#include <stdio.h>
#include <ctype.h>
#include "utils.h"

int wc(int argc, char **argv) {
    (void)argc;
    (void)argv;

    int ch;

    uint64_t lines = 0, words = 0, bytes = 0;
    int in_word = 0;

    while ((ch = getchar()) != EOF) {
        bytes++;
        if (ch == '\n') lines++;
        if (in_word == !!isspace(ch)) {
            if (in_word) words++;
            in_word = !in_word;
        }
    }
    if (in_word) words++;

    if (ferror(stdin)) {
        clearerr(stdin);
        return 1;
    }

    int rv = printf("%li %li %li\n", lines, words, bytes);
    if (rv < 0) {
        return 1;
    }

    return 0;
}
