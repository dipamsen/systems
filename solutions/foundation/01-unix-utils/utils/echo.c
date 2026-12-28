#include <stdio.h>
#include "utils.h"

int echo(int argc, char **argv) {
    int i;
    for (i = 1; i < argc; i += 1) {
        printf("%s", argv[i]);
        if (i != argc - 1) {
            printf(" ");
        }
    }
    printf("\n");

    return 0;
}

