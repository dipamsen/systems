#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <inttypes.h>
#include "bytearray.h"

#define DEFAULT_CAP 8

struct view {
    const unsigned char *buf;
    size_t len;
};

int append_field(struct view **arr, size_t *len, size_t *cap, struct view field) {
    if (*len >= *cap) {
        if (*cap > SIZE_MAX / 2 / sizeof(struct view)) {
            return 1;
        }
        size_t newcap = (*cap == 0) ? 1 : (2 * *cap);
        struct view *buf = realloc(*arr, newcap * sizeof(struct view));
        if (buf == NULL) {
            return 1;
        }
        *arr = buf;
        *cap = newcap;
    }
    (*arr)[*len] = field;
    (*len)++;
    return 0;
}

int main(void) {
    struct bytearray buf = create_buffer();
    int out = readline_to_buffer(stdin, &buf);
    if (out == 1) {
        destroy_buffer(&buf);
        return 1;
    }

    struct view *fields = malloc(DEFAULT_CAP * sizeof(struct view));
    if (fields == NULL) {
        destroy_buffer(&buf);
        return 1;
    }
    size_t len = 0;
    size_t cap = DEFAULT_CAP;


    if (out != EOF) {
        size_t off = 0;
        while (1) {
            unsigned char *ch = memchr(buf.arr + off, ',', buf.len - off);
            // ch = NULL: put the entire rest of buf.arr
            // else, put starting from off, upto length ch - buf.arr - off
            if (ch == NULL) ch = buf.arr + buf.len;
            size_t field_len = ch - buf.arr - off;
            struct view f;
            f.buf = buf.arr + off;
            f.len = field_len;
            if (append_field(&fields, &len, &cap, f)) {
                destroy_buffer(&buf);
                free(fields);
                return 1;
            }
            if (ch == buf.arr + buf.len) break;

            off += field_len + 1;
        }

        for (size_t i = 0; i < len; i++) {
            if (i != 0) printf(" ");
            printf("%zu", fields[i].len);
        }
        printf("\n");
    }

    destroy_buffer(&buf);
    free(fields);
    
    return 0;
}