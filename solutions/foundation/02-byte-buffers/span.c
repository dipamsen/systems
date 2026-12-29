#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/param.h>
#include "bytearray.h"

int main(int argc, char **argv) {
    if (argc != 3 || (argc == 3 && strlen(argv[2]) != 1)) {
        fprintf(stderr, "Usage: %s <width> <delim>\n", argv[0]);
        return 1;
    }
    
    unsigned char delim = (unsigned char) *argv[2];
    char *end;
    errno = 0;
    long k = strtol(argv[1], &end, 10);
    if (*argv[1] == 0 || *end != 0 || errno != 0 || k <= 0) {
        fprintf(stderr, "Invalid width\n");
        return 1;
    }

    struct bytearray buf = create_buffer();
    
    while (1) {
        int out = readline_to_buffer(stdin, &buf);
        if (out == 1) {
            destroy_buffer(&buf);
            return 1;
        }
        if (out == EOF) {
            break;
        }
        if (buf.len < (size_t) k) continue;
        size_t off = 0;
        size_t cnt = 0;
        for (size_t i = 0; i < (size_t) k; i++) {
            if (read_buffer(buf, i) == delim) cnt++;
        }
        size_t best_off = off;
        size_t best_cnt = cnt;
        while  (off + k < buf.len) {
            if (read_buffer(buf, off) == delim) cnt--;
            off++;
            if (read_buffer(buf, off + k - 1) == delim) cnt++;
            
            if (cnt > best_cnt) {
                best_off = off;
                best_cnt = cnt;
            }
        }

        printf("%zu %zu\n", best_off, best_cnt);
    }

    destroy_buffer(&buf);

    return 0;
}