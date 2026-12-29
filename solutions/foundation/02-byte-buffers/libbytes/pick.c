#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include "bytes.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <field_num>\n", argv[0]);
        return 1;
    }

    char *end;
    errno = 0;
    long k = strtol(argv[1], &end, 10);
    if (*argv[1] == 0 || *end != 0 || errno != 0 || k <= 0) {
        fprintf(stderr, "Invalid field_num\n");
        return 1;
    }

    struct array *buf = create_buffer();
    struct array *fields = array_create(sizeof(struct view));
    if (buf == NULL) return 1;
    while (1) {
        int rv = readline_to_buffer(stdin, buf);
        if (rv == 1) {
            array_destroy(buf);
            array_destroy(fields);
            return 1;
        }
        if (rv == EOF) break;

        split_into_fields(buf, ',', fields);
        if ((size_t) k > array_length(fields)) {
            printf("\n");
        } else {
            struct view f = *(struct view *)array_read(fields, k - 1);
            fwrite(f.buf, 1, f.len, stdout);
            printf("\n");
        }
    }

    array_destroy(buf);
    array_destroy(fields);

    return 0;
}