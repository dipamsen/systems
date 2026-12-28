#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#include "bytearray.h"

int main(void) {
    struct bytearray a = create_buffer();
    int c;

    while ((c = getchar()) != EOF) {
        if (append_buffer(&a, c)) {
            destroy_buffer(&a);
            return 1;
        }
    }

    for (ssize_t i = a.len - 1; i >= 0; i--) {
        if (putchar(read_buffer(a, i)) == EOF) {
            destroy_buffer(&a);
            return 1;
        }
    }

    destroy_buffer(&a);

    if (ferror(stdin) || fflush(stdout) == EOF) {
        return 1;
    }
    

    return 0;
}


