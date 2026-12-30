// gpu/manifest/src/file.rs
#include "game.h"
#include "../../base/outside.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);

_Noreturn void stop(const char *message) {
    fprintf(stderr, "%s\n", message);
    exit(EXIT_FAILURE);
}

void raw(struct writer *out, const void *data, size_t size) {
    if (size > UINT32_MAX - out->size)
        stop("Shader bundle exceeds the host digest limit");
    if (out->size + size > out->capacity) {
        out->capacity = 2 * (out->size + size);
        out->data = realloc(out->data, out->capacity);
        if (!out->data)
            stop("Cannot allocate the Shader bundle");
    }
    memcpy(out->data + out->size, data, size);
    out->size += size;
}

void byte(struct writer *out, uint8_t value) {
    raw(out, &value, sizeof value);
}

void u32(struct writer *out, uint32_t value) {
    raw(out, &value, sizeof value);
}

void u64(struct writer *out, uint64_t value) {
    raw(out, &value, sizeof value);
}

void text(struct writer *out, const char *value) {
    u64(out, strlen(value));
    raw(out, value, strlen(value));
}

void publish(const char *path, struct writer out) {
    char *tmp;
    if (asprintf(&tmp, "%s.XXXXXX", path) < 0)
        stop("Cannot allocate shader output path");
    int fd = mkstemp(tmp);
    if (fd < 0)
        stop(path);
    FILE *file = fdopen(fd, "wb");
    bool ok = file && fwrite(out.data, 1, out.size, file) == out.size && !fflush(file) && !fsync(fd);
    if (file ? fclose(file) : close(fd))
        ok = false;
    if (!ok || rename(tmp, path)) {
        unlink(tmp);
        stop(path);
    }
    free(tmp);
}

void digest(struct writer *out, const void *data, size_t size) {
    if (size > UINT32_MAX)
        stop("Shader input exceeds the digest limit");
    struct u8_x32 hash = sha256((struct slice){data, (uint32_t)size});
    raw(out, hash.at, sizeof hash.at);
}

struct writer read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file || fseek(file, 0, SEEK_END))
        stop(path);
    long size = ftell(file);
    if (size <= 0 || size > UINT32_MAX || fseek(file, 0, SEEK_SET))
        stop(path);
    uint8_t *data = malloc(size + 1);
    if (!data || fread(data, 1, size, file) != (size_t)size || fclose(file))
        stop(path);
    data[size] = 0;
    return (struct writer){data, size, size + 1};
}
