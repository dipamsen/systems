#ifndef BYTEARRAY_H
#define BYTEARRAY_H

#include <unistd.h>
#include <stdio.h>

struct bytearray {
    unsigned char *arr;
    size_t len;
    size_t cap;
};

struct bytearray init();
int append(struct bytearray *a, unsigned char c);
unsigned char read_array(struct bytearray a, ssize_t pos);
void destroy(struct bytearray *a);
int nextline(FILE *file, struct bytearray *buf);

#endif // BYTEARRAY_H