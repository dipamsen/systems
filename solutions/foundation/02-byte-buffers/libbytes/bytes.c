#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include "bytes.h"

#define DEFAULT_CAPACITY 10

struct array {
    void *arr;
    size_t elem_size;
    size_t len;
    size_t cap;
};

struct array create_buffer(void) {
    unsigned char *arr = malloc(DEFAULT_CAPACITY);
    struct array out;
    out.arr = arr;
    out.len = 0;
    out.cap = (arr == NULL) ? 0 : DEFAULT_CAPACITY;
    return out;
}

int append_buffer(struct array *a, unsigned char c) {
    if (a->len >= a->cap) {
        if (a->cap > SIZE_MAX / 2) {
            return 1;
        }
        size_t grown = a->cap == 0 ? 1 : 2 * a->cap;
        unsigned char *buf = realloc(a->arr, grown);
        if (buf == NULL) {
            return 1;
        }
        a->arr = buf;
        a->cap = grown;
    }
    a->arr[a->len] = c;
    a->len++;
    return 0;
}

unsigned char read_buffer(struct array a, ssize_t pos) {
    if (pos < 0 || pos >= (ssize_t) a.len) return 0;
    return a.arr[pos];
}

void destroy_buffer(struct array *a) {
    free(a->arr);
    a->arr = NULL;
    a->len = 0;
    a->cap = 0;
}

int readline_to_buffer(FILE *file, struct array *buf) {
    buf->len = 0;
    int c;
    while ((c = fgetc(file)) != '\n' && c != EOF) {
        if (append_buffer(buf, c)) {
            return 1;
        }
    }
    if (c == EOF) {
        if (ferror(file)) return 1;
        if (buf->len > 0) {
            return 0;
        }
        return EOF;
    } 
    return 0;
}