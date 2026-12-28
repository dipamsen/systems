#include <stdio.h>
#include <string.h>
#include "utils.h"

static const char *commands[] = {"cat","cp","echo","grep","head","hexdump","wc"};
static const handler handlers[] = {cat, cp, echo, grep, head, hexdump, wc};

static handler get_handler(char *command) {
    size_t n = sizeof(commands) / sizeof(commands[0]);
    for (size_t i = 0; i < n; i++) {
        if (!strcmp(commands[i], command)) {
            return handlers[i];
        }
    }
    return NULL;
}

int main(int argc, char **argv) {
    if (argc <= 1) {
        fprintf(stderr, "Usage: %s command [...arguments]\n", argv[0]);
        fprintf(stderr, "  Available commands: cat, cp, echo, grep, head, hexdump, wc\n");

        return 1;
    }

    handler cmd = get_handler(argv[1]);
    if (cmd == NULL) {
        fprintf(stderr, "Usage: %s command [...arguments]\n", argv[0]);
        fprintf(stderr, "  Available commands: cat, cp, echo, grep, head, hexdump, wc\n");

        return 1;
    }

    return cmd(argc - 1, &argv[1]);
}