#include <stdio.h>
#include "bytearray.h"

int main(void) {
    struct bytearray buf = create_buffer();
    size_t cnt = 0;

    while (1) {
        int out = readline_to_buffer(stdin, &buf);
        if (out == 1) {
            return 1;
        }
        if (out == EOF) {
            break;
        }
        cnt++;
        printf("%zu", cnt);
        for (size_t i = 0; i < buf.len; i++) {
            if (i == 0) printf(" ");
            printf("%c", buf.arr[i]);
        }
        printf("\n");
    }

    destroy_buffer(&buf);


    if (fflush(stdout) == EOF) {
        return 1;
    }
    
    return 0;
}