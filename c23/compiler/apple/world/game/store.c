// apple/world/src/store.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "store.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

struct game_store {
    const char *path;
    int directory, lock;
    bool inhibited;
    char stem[NAME_MAX + 1];
    char save[NAME_MAX + 1];
    char *error;
};

static const char *message(struct game_store *store, const char *format, ...) {
    free(store->error);
    va_list ap;
    va_start(ap, format);
    int n = vasprintf(&store->error, format, ap);
    va_end(ap);
    if (n >= 0) return store->error;
    store->error = nullptr;
    return "could not report a world save error";
}

static const char *failure(struct game_store *s, const char *what, int code) {
    return message(s, "the world's save directory %s could not %s (%s (os error %d)); "
                      "fix: give the world a writable directory of the app's",
                   s->path, what, strerror(code), code);
}

static bool make_directories(const char *path) {
    if (!*path) return true;
    char *copy = strdup(path);
    if (!copy) return false;
    for (char *c = copy + 1;; ++c) {
        if (*c != '/' && *c) continue;
        bool end = *c == 0;
        *c = 0;
        if (mkdir(copy, 0777) && errno != EEXIST) {
            int code = errno;
            free(copy);
            errno = code;
            return false;
        }
        if (end) break;
        *c = '/';
    }
    free(copy);
    return true;
}

static bool file_stem(char *stem, const char *surface) {
    static const char hex[] = "0123456789ABCDEF";
    size_t n = 0;
    for (const uint8_t *p = (const uint8_t *)surface; *p; ++p) {
        unsigned c = *p;
        if (n + 3 + sizeof ".aside.4294967295.partial" > NAME_MAX + 1) return false;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_') {
            stem[n++] = c;
        } else {
            stem[n++] = '%';
            stem[n++] = hex[c >> 4];
            stem[n++] = hex[c & 15];
        }
    }
    stem[n] = 0;
    return true;
}

const char *game_store_open(struct game_store **out, const char *path, const char *surface) {
    struct game_store *s = calloc(1, sizeof *s);
    if (!s) return "could not allocate a world save store";
    *out = s;
    s->path = path;
    s->directory = s->lock = -1;
    if (!make_directories(path)) return failure(s, "be made", errno);
    s->directory = open(*path ? path : ".", O_DIRECTORY | O_RDONLY | O_CLOEXEC);
    if (s->directory < 0) return failure(s, "open its lock", errno);
    if (!file_stem(s->stem, surface)) return failure(s, "open its lock", ENAMETOOLONG);
    snprintf(s->save, sizeof s->save, "%s.save", s->stem);
    char lock[NAME_MAX + 1];
    snprintf(lock, sizeof lock, "%s.lock", s->stem);
    s->lock = openat(s->directory, lock, O_CREAT | O_WRONLY | O_CLOEXEC | O_NOFOLLOW, 0666);
    if (s->lock < 0) return failure(s, "open its lock", errno);
    if (!flock(s->lock, LOCK_EX | LOCK_NB)) return nullptr;
    if (errno != EWOULDBLOCK) return failure(s, "take its lock", errno);
    return message(s, "the world's save directory %s is already locked by another session for %s; "
                      "fix: close the existing session before mounting %s again", path, surface, surface);
}

static int read_file(struct game_store *s, const char *file, uint8_t **out, size_t *length) {
    *out = nullptr;
    *length = 0;
    int fd = openat(s->directory, file, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return errno;
    struct stat facts;
    int error = fstat(fd, &facts) ? errno : 0;
    if (!error && (!S_ISREG(facts.st_mode) || facts.st_size < 0)) error = EINVAL;
    size_t size = error ? 0 : (size_t)facts.st_size;
    uint8_t *bytes = error ? nullptr : malloc(size ? size : 1);
    if (!error && !bytes) error = ENOMEM;
    size_t used = 0;
    while (!error && used < size) {
        ssize_t n = read(fd, bytes + used, size - used);
        if (n > 0) used += n;
        else if (n == 0) error = EIO;
        else if (errno != EINTR) error = errno;
    }
    close(fd);
    if (error) free(bytes);
    else {
        *out = bytes;
        *length = used;
    }
    return error;
}

const char *game_store_load(struct game_store *s, uint8_t **bytes, size_t *length) {
    int result = read_file(s, s->save, bytes, length);
    return result && result != ENOENT ? failure(s, "read its save", result) : nullptr;
}

static const char *write_whole(struct game_store *s, const char *name, const uint8_t *bytes, size_t length) {
    char partial[NAME_MAX + 1];
    snprintf(partial, sizeof partial, "%s.partial", name);
    int fd = openat(s->directory, partial, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0666);
    if (fd < 0) return failure(s, "write a save whole", errno);
    int error = 0;
    size_t used = 0;
    while (!error && used < length) {
        ssize_t n = write(fd, bytes + used, length - used);
        if (n > 0) used += n;
        else if (!n) error = EIO;
        else if (errno != EINTR) error = errno;
    }
    if (!error && fsync(fd)) error = errno;
    if (close(fd) && !error) error = errno;
    if (!error && renameat(s->directory, partial, s->directory, name)) error = errno;
    if (!error && fsync(s->directory)) error = errno;
    return error ? failure(s, "write a save whole", error) : nullptr;
}

const char *game_store_keep(struct game_store *s, const uint8_t *bytes, size_t length) {
    if (s->inhibited)
        return message(s, "refused to replace %s/%s because a previous refused save could not be set aside; "
                          "fix: make %s writable and preserve the existing save", s->path, s->save, s->path);
    return write_whole(s, s->save, bytes, length);
}

const char *game_store_aside(struct game_store *s, const uint8_t *bytes, size_t length) {
    for (uint32_t slot = 1; slot; ++slot) {
        char name[NAME_MAX + 1];
        if (slot == 1) snprintf(name, sizeof name, "%s.aside", s->stem);
        else snprintf(name, sizeof name, "%s.aside.%u", s->stem, slot);
        uint8_t *prior;
        size_t count;
        int result = read_file(s, name, &prior, &count);
        if (result == ENOENT) {
            const char *error = write_whole(s, name, bytes, length);
            if (error) s->inhibited = true;
            return error;
        }
        if (result) {
            s->inhibited = true;
            return failure(s, "read its set-aside save", result);
        }
        bool same = count == length && !memcmp(prior, bytes, length);
        free(prior);
        if (same) return nullptr;
    }
    s->inhibited = true;
    return message(s, "too many set-aside saves in %s; fix: clear old set-aside files", s->path);
}

void game_store_close(struct game_store *s) {
    if (!s) return;
    if (s->lock >= 0) close(s->lock);
    if (s->directory >= 0) close(s->directory);
    free(s->error);
    free(s);
}
#endif
