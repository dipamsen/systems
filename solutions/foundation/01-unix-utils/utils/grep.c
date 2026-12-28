#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utils.h"

int grep(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <pattern>\n", argv[0]);
        return 1;
    }

    char *pattern = argv[1];
    size_t n = 0;
    char *line = NULL;
    while (1) {
        ssize_t k = getline(&line, &n, stdin);
        if (k == -1) break;


        char *out = strstr(line, pattern);
        if (out != NULL) {
            fputs(line, stdout);
        }
    }

    free(line);

    if (ferror(stdin)) {
        fprintf(stderr, "Failed to read input.\n");
        return 1;
    }

    return 0;
}
