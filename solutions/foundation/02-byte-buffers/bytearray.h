#ifndef BYTEARRAY_H
#define BYTEARRAY_H

#include <unistd.h>
#include <stdio.h>

struct bytearray {
    unsigned char *arr;
    size_t len;
    size_t cap;
};

struct bytearray create_buffer(void);
int append_buffer(struct bytearray *a, unsigned char c);
unsigned char read_buffer(struct bytearray a, ssize_t pos);
void destroy_buffer(struct bytearray *a);
int readline_to_buffer(FILE *file, struct bytearray *buf);

#endif // BYTEARRAY_H