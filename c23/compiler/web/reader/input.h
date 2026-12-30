#ifndef COMPILER_WEB_READER_INPUT_H
#define COMPILER_WEB_READER_INPUT_H
#include "../reader-layout.h"

struct input {
    struct arena *arena;
    uint32_t size, length;
    char text[];
};

static struct input *header(char *text) {
    return (struct input *)(text - offsetof(struct input, text));
}

static inline const char *response(struct input *input, struct slice bytes) {
    input->length = bytes.length;
    return bytes.at;
}

#endif
