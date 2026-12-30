// game/android/src/save.rs. Publish mount and sequence together with their payload.
#include "save.h"
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#define SAVE(suffix) EXACT_WORLD_NAME "." suffix

struct sequence {
    uint64_t mount, number;
};
enum { HEADER = 24 };

static bool newer(struct sequence a, struct sequence b) {
    return a.mount > b.mount || (a.mount == b.mount && a.number > b.number);
}

static int lock_saves(int dir) {
    int fd = openat(dir, SAVE("lock"), O_CLOEXEC | O_NOFOLLOW | O_CREAT | O_WRONLY, 0600);
    if (fd < 0)
        return -1;
    while (flock(fd, LOCK_EX) < 0)
        if (errno != EINTR) {
            close(fd);
            return -1;
        }
    return fd;
}

static bool read_exact(int fd, uint8_t *data, size_t n) {
    while (n) {
        ssize_t taken = read(fd, data, n);
        if (taken < 0 && errno == EINTR)
            continue;
        if (taken <= 0)
            return false;
        data += taken;
        n -= (size_t)taken;
    }
    return true;
}

static bool load_file(int dir, const char *name, bool header_only, uint8_t **data, size_t *length) {
    *data = nullptr;
    *length = 0;
    int fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0)
        return errno == ENOENT;
    struct stat st;
    bool ok = !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size >= 0 && (uint64_t)st.st_size <= SIZE_MAX;
    if (ok) {
        size_t n = header_only ? HEADER : (size_t)st.st_size;
        uint8_t *payload = malloc(n ? n : 1);
        ok = payload && read_exact(fd, payload, n);
        if (ok) {
            *data = payload;
            *length = n;
        } else {
            free(payload);
        }
    }
    close(fd);
    return ok;
}

static bool put_bytes(int fd, const void *data, size_t length) {
    const uint8_t *bytes = data;
    while (length) {
        ssize_t n = write(fd, bytes, length);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        length -= (size_t)n;
        bytes += n;
    }
    return true;
}

static bool replace_file(int dir, const char *temp, const char *path, const void *prefix, size_t prefix_size,
                         const void *bytes, size_t length) {
    if (unlinkat(dir, temp, 0) && errno != ENOENT)
        return false;
    int fd = openat(dir, temp, O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW | O_WRONLY, 0600);
    if (fd < 0)
        return false;
    bool written = put_bytes(fd, prefix, prefix_size) && put_bytes(fd, bytes, length);
    bool closed = !close(fd);
    if (written && closed && !renameat(dir, temp, dir, path))
        return true;
    unlinkat(dir, temp, 0);
    return false;
}

static bool publish(int dir, struct sequence seq, const uint8_t *bytes, size_t length) {
    uint8_t header[HEADER] = "\x89"
                             "EXSAVE\n";
    for (unsigned i = 0; i < 8; i++) {
        header[8 + i] = (uint8_t)(seq.mount >> (8 * i));
        header[16 + i] = (uint8_t)(seq.number >> (8 * i));
    }
    return replace_file(dir, SAVE("envelope.tmp"), SAVE("envelope"), header, HEADER, bytes, length);
}

static bool number(const uint8_t *text, size_t length, uint64_t *out) {
    size_t i = length && text[0] == '+';
    if (i == length)
        return false;
    uint64_t value = 0;
    for (; i < length; i++) {
        unsigned digit = text[i] - '0';
        if (digit > 9 || value > (UINT64_MAX - digit) / 10)
            return false;
        value = value * 10 + digit;
    }
    *out = value;
    return true;
}

static bool migrate(int dir, bool published, struct sequence *latest) {
    uint8_t *text;
    size_t n;
    struct sequence legacy = {};
    if (!load_file(dir, SAVE("seq"), false, &text, &n))
        return false;
    if (text) {
        uint8_t *colon = memchr(text, ':', n);
        bool parsed = colon && text[n - 1] == '\n' && number(text, (size_t)(colon - text), &legacy.mount)
                      && number(colon + 1, (size_t)(text + n - 1 - (colon + 1)), &legacy.number);
        free(text);
        if (!parsed)
            return false;
    } else {
        struct stat st;
        if (fstatat(dir, SAVE("save"), &st, AT_SYMLINK_NOFOLLOW))
            return errno == ENOENT;
        if (!S_ISREG(st.st_mode))
            return false;
    }
    if (!published || newer(legacy, *latest)) {
        uint8_t *data;
        if (!load_file(dir, SAVE("save"), false, &data, &n) || !data)
            return false;
        bool ok = publish(dir, legacy, data, n);
        free(data);
        if (!ok)
            return false;
        *latest = legacy;
    }
    if (unlinkat(dir, SAVE("seq"), 0) && errno != ENOENT)
        return false;
    return !unlinkat(dir, SAVE("save"), 0) || errno == ENOENT;
}

static bool persisted(int dir, struct sequence *latest) {
    uint8_t *header;
    size_t n;
    if (!load_file(dir, SAVE("envelope"), true, &header, &n))
        return false;
    *latest = (struct sequence){};
    bool exists = header != nullptr;
    if (exists) {
        if (memcmp(header,
                   "\x89"
                   "EXSAVE\n",
                   8)) {
            free(header);
            return false;
        }
        for (unsigned i = 0; i < 8; i++) {
            latest->mount |= (uint64_t)header[8 + i] << (8 * i);
            latest->number |= (uint64_t)header[16 + i] << (8 * i);
        }
        free(header);
    }
    return migrate(dir, exists, latest);
}

static bool reserve_mount(struct world_save *writer, struct sequence latest) {
    uint8_t *line;
    size_t n;
    uint64_t reserved = 0;
    if (!load_file(writer->directory, SAVE("mounts"), false, &line, &n))
        return false;
    if (line) {
        bool ok = n && line[n - 1] == '\n' && number(line, n - 1, &reserved);
        free(line);
        if (!ok)
            return false;
    }
    if (reserved < latest.mount)
        reserved = latest.mount;
    if (reserved == UINT64_MAX)
        return false;
    writer->mount = reserved + 1;
    writer->sequence = latest.number;
    char value[32];
    int len = snprintf(value, sizeof value, "%" PRIu64 "\n", writer->mount);
    return len > 0 && (size_t)len < sizeof value
           && replace_file(writer->directory, SAVE("mounts.tmp"), SAVE("mounts"), nullptr, 0, value, len);
}

void world_save_close(struct world_save *writer) {
    if (writer->directory >= 0)
        close(writer->directory);
    writer->directory = -1;
}

const char *world_save_open(const char *files, struct world_save *writer, uint8_t **previous,
                            size_t *length) {
    *previous = nullptr;
    *length = 0;
    writer->directory = open(files, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (writer->directory < 0 && errno == ENOENT && !mkdir(files, 0700))
        writer->directory = open(files, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    int lock = writer->directory < 0 ? -1 : lock_saves(writer->directory);
    if (lock < 0) {
        world_save_close(writer);
        return "Cannot open the game's save directory and lock.";
    }
    struct sequence latest;
    bool ok = persisted(writer->directory, &latest)
              && load_file(writer->directory, SAVE("envelope"), false, previous, length)
              && (!*previous || *length >= HEADER) && reserve_mount(writer, latest);
    close(lock);
    if (!ok) {
        free(*previous);
        *previous = nullptr;
        *length = 0;
        world_save_close(writer);
        return "Cannot read the Android save envelope or reserve the next mount.";
    }
    if (*previous) {
        *length -= HEADER;
        memmove(*previous, *previous + HEADER, *length);
    }
    return nullptr;
}

const char *world_save_write(struct world_save *writer, const uint8_t *bytes, size_t length, bool aside) {
    if (writer->sequence == UINT64_MAX)
        return "Game save sequence exhausted.";
    int dir = writer->directory;
    int lock = lock_saves(dir);
    if (lock < 0)
        return "Cannot lock the game's save file.";
    struct sequence next = {writer->mount, ++writer->sequence};
    const char *failure = nullptr;
    if (aside) {
        char path[sizeof EXACT_WORLD_NAME + 64];
        int n =
            snprintf(path, sizeof path, SAVE("aside-%" PRIu64 "-%" PRIu64 ".save"), next.mount, next.number);
        if (n < 0 || (size_t)n >= sizeof path
            || !replace_file(dir, SAVE("aside.tmp"), path, nullptr, 0, bytes, length))
            failure = "Cannot set the refused game save aside.";
    } else {
        struct sequence latest;
        if (!persisted(dir, &latest))
            failure = "Cannot inspect the latest Android save envelope.";
        else if (!newer(next, latest))
            failure = "A newer game mount has already saved.";
        else if (!publish(dir, next, bytes, length))
            failure = "Cannot publish the Android save envelope.";
    }
    close(lock);
    return failure;
}
