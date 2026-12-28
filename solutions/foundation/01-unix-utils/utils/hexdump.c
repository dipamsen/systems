#include <stdint.h>
#include <stdio.h>
#include "utils.h"

int hexdump(int argc, char **argv) {
    (void)argc;
    (void)argv;

    int ch;
    int off = 0;
    int done = 0;

    while (!done) {
        int i;
        for (i = 0; i < 16; i++) {
            ch = getchar();
            if (ch == EOF) {
                done = 1;
                break;
            }
            if (i == 0) {
                printf("%08x ", off);
            }
            printf(" %02x", ch);
        }
        if (i > 0) printf("\n");
        off += 16;
    }


    if (ferror(stdin)) {
        clearerr(stdin);
        return 1;
    }

    return 0;
}
