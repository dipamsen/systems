#ifndef BYTES_H
#define BYTES_H

#include <stdio.h>

struct buffer;

struct view {
    const unsigned char *buf;
    size_t len;
};

struct buffer create_buffer(void);
int append_buffer(struct buffer *a, unsigned char c);
unsigned char read_buffer(struct buffer a, ssize_t pos);
void destroy_buffer(struct buffer *a);
int readline_to_buffer(FILE *file, struct buffer *buf);

#endif // BYTES_H