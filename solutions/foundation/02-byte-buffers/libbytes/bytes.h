#ifndef BYTES_H
#define BYTES_H

#include <stdio.h>

struct array;

struct view {
    const unsigned char *buf;
    size_t len;
};

size_t array_length(const struct array *a);
size_t array_elem_size(const struct array *a);
struct array *array_create(size_t elem_size);
void *array_read(struct array *a, size_t pos);
int array_append(struct array *a, const void *src);
void array_destroy(struct array *a);


struct array *create_buffer(void);
int append_buffer(struct array *a, unsigned char c);
unsigned char read_buffer(struct array *a, size_t pos);

struct view buffer_view(const struct array *buf);

int readline_to_buffer(FILE *file, struct array *buf);

int split_into_fields(const struct array *buf, unsigned char delim, struct array *fields);

#endif // BYTES_H