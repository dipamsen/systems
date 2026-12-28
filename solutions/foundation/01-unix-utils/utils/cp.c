#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include "utils.h"

int cp(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <source> <dest>\n", argv[0]);
        return 1;
    }

    char *src_path = argv[1];
    char *dst_path = argv[2];

    char buf[64];

    int src = open(src_path, O_RDONLY);
    if (src == -1) {
        fprintf(stderr, "Failed to open file %s.\n", src_path);
        return 1;
    }
    int dest = open(dst_path, O_CREAT | O_WRONLY | O_EXCL, 0644);
    if (dest == -1) {
        close(src);
        fprintf(stderr, "Failed to open file %s.\n", dst_path);
        return 1;
    }

    while (1) {
        ssize_t sz = access(src, buf, sizeof(buf));
        if (sz == -1) {
            close(src);
            close(dest);
            fprintf(stderr, "Failed to read from file %s.\n", src_path);
            return 1;
        }
        if (sz == 0) {
            break;
        }
        int written = 0;
        while (written < sz) {
            ssize_t out = write(dest, buf + written, sz - written);
            if (out == -1) {
                close(src);
                close(dest);
                fprintf(stderr, "Failed to write to file %s.\n", dst_path);
                return 1;
            }
            written += out;
        }
    }

    close(src);
    if (close(dest) == -1) {
        fprintf(stderr, "Something went wrong.\n");
        return 1;
    }

    return 0;
}
