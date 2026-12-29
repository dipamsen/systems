#ifndef BYTES_H
#define BYTES_H

#include <stdio.h>

struct array;

struct view {
    const unsigned char *buf;
    size_t len;
};

struct array create_buffer(void);
int append_buffer(struct array *a, unsigned char c);
unsigned char read_buffer(struct array a, ssize_t pos);
void destroy_buffer(struct array *a);
int readline_to_buffer(FILE *file, struct array *buf);

#endif // BYTES_H