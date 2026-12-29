#include <stdio.h>
#include <string.h>
#include "bytes.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <pattern>\n", argv[0]);
        return 1;
    }

    char *pattern = argv[1];
    struct array *buf = create_buffer();
    while (1) {
        int rv = readline_to_buffer(stdin, buf);
        if (rv == 1) {
            array_destroy(buf);
            return 1;
        }
        if (rv == EOF) break;
        append_buffer(buf, '\0');

        char *line = (char *) buffer_view(buf).buf;

        char *out = strstr(line, pattern);
        if (out != NULL) {
            puts(line);
        }
    }

    array_destroy(buf);

    if (ferror(stdin)) {
        fprintf(stderr, "Failed to read input.\n");
        return 1;
    }

    return 0;
}
