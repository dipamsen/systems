#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "utils.h"

int head(int argc, char **argv) {
    // Usage: first 3 count.c

    char buf[24];
    
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <count> <file>\n", argv[0]);
        return 1;
    }

    char *end;
    errno = 0;
    long cnt = strtol(argv[1], &end, 10);
    if (*argv[1] == 0 || *end != 0 || errno != 0 || cnt < 0) {
        fprintf(stderr, "Invalid count\n");
        return 1;
    }

    FILE *f;
    f = fopen(argv[2], "r");
    if (f == NULL) {
        fprintf(stderr, "Unable to open file\n");
        return 1;
    }

    long lines_read = 0;
    while (lines_read < cnt) {
        char *out = fgets(buf, sizeof(buf), f);
        if (out == NULL) {
            break;
        }
        printf("%s", out);
        size_t len = strlen(out);
        if (len > 0 && out[len - 1] == '\n') lines_read++;
    }
   
    fclose(f);

    return 0;
}