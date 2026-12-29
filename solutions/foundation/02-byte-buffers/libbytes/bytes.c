#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <string.h>
#include "bytes.h"

#define DEFAULT_CAPACITY 10

struct array {
    void *arr;
    size_t elem_size;
    size_t len;
    size_t cap;
};

size_t array_length(const struct array *a) {
    return a->len;
}

size_t array_elem_size(const struct array *a) {
    return a->elem_size;
}

struct array *array_create(size_t elem_size) {
    if (elem_size == 0 || DEFAULT_CAPACITY > SIZE_MAX / elem_size) return NULL;
    unsigned char *arr = malloc(DEFAULT_CAPACITY * elem_size);
    struct array *out = malloc(sizeof(struct array));
    if (out == NULL) {
        free(arr);
        return NULL;
    }
    out->arr = arr;
    out->elem_size = elem_size;
    out->len = 0;
    out->cap = (arr == NULL) ? 0 : DEFAULT_CAPACITY;
    return out;
}

int array_append(struct array *a, const void *src) {
    if (a->len >= a->cap) {
        if (a->cap > SIZE_MAX / 2 / a->elem_size) {
            return 1;
        }
        size_t grown = a->cap == 0 ? 1 : 2 * a->cap;
        unsigned char *buf = realloc(a->arr, grown * a->elem_size);
        if (buf == NULL) {
            return 1;
        }
        a->arr = buf;
        a->cap = grown;
    }
    memcpy((unsigned char *) a->arr + a->len * a->elem_size, src, a->elem_size);
    a->len++;
    return 0;
}

void *array_read(struct array *a, size_t pos) {
    if (pos >= a->len) return NULL;
    return (unsigned char *) a->arr + pos * a->elem_size;
}

void array_destroy(struct array *a) {
    if (a == NULL) return;
    free(a->arr);
    free(a);
}

struct array *create_buffer(void) {
    return array_create(1);
}

int append_buffer(struct array *a, unsigned char c) {
    return array_append(a, &c);
}

unsigned char read_buffer(struct array *a, size_t pos) {
    unsigned char *ptr = array_read(a, pos);
    if (ptr == NULL) return 0;
    return *ptr;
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

struct view buffer_view(const struct array *buf) {
    struct view sv;
    sv.buf = buf->arr;
    sv.len = buf->len;
    return sv;
}

int split_into_fields(const struct array *buf, unsigned char delim, struct array *fields) {
    size_t off = 0;
    fields->len = 0;
    while (1) {
        unsigned char *start = (unsigned char *) buf->arr;
        unsigned char *ch = NULL;
        if (off != buf->len)
            ch = memchr(start + off, delim, buf->len - off);
        // ch = NULL: put the entire rest of buf.arr
        // else, put starting from off, upto length ch - buf.arr - off
        if (ch == NULL) ch = start + buf->len;
        size_t field_len = ch - start - off;
        struct view f;
        f.buf = start + off;
        f.len = field_len;
        if (array_append(fields, &f)) {
            return 1;
        }
        if (ch == start + buf->len) break;

        off += field_len + 1;
    }
    return 0;
}