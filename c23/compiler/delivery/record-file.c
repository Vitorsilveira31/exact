// delivery/src/record.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "record-file.h"
#include <fcntl.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/stat.h>

bool delivery_open_existing(struct slice path, bool write, int *out, struct slice *error) {
    const char *name = delivery_path(path);
    int flags = (write ? O_RDWR : O_RDONLY) | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC;
    return delivery_regular_file(name ? open(name, flags) : -1, out, error);
}

bool delivery_open(struct slice path, int *out, struct slice *error) {
    return delivery_open_existing(path, false, out, error);
}

bool delivery_lock_file(struct slice path, int *out, struct slice *error) {
    const char *name = delivery_path(path);
    int flags = O_RDWR | O_CREAT | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC;
    int fd = name ? open(name, flags, 0600) : -1;
    if (fd < 0)
        return delivery_io(error);
    return delivery_regular_file(fd, out, error);
}

bool delivery_try_lock(int fd, bool shared, int *out, struct slice *error) {
    *out = -1;
    if (flock(fd, (shared ? LOCK_SH : LOCK_EX) | LOCK_NB) == 0) {
        *out = fd;
        return true;
    }
    int code = errno;
    close(fd);
    errno = code;
    return code == EWOULDBLOCK || delivery_io(error);
}

bool delivery_transaction(struct slice root, int *out, struct slice *error) {
    int fd;
    TRY(delivery_lock_file(path_join(root, TEXT("lock")), &fd, error));
    TRY(delivery_try_lock(fd, false, out, error));
    if (*out >= 0)
        return true;
    errno = EWOULDBLOCK;
    return delivery_io(error);
}

void delivery_unlock(int fd) {
    if (fd < 0)
        return;
    // A fork may have inherited a descriptor for this same open file.
    while (flock(fd, LOCK_UN) < 0 && errno == EINTR) {}
    close(fd);
}

static bool read_exact(int fd, char *bytes, uint32_t length, struct slice *error) {
    while (length) {
        ssize_t n = read(fd, bytes, length);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            if (!n)
                errno = EIO;
            return delivery_io(error);
        }
        bytes += n;
        length -= (uint32_t)n;
    }
    return true;
}

static bool write_synced(int fd, struct slice bytes, struct slice *error) {
    while (bytes.length) {
        ssize_t n = write(fd, bytes.at, bytes.length);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            if (!n)
                errno = EIO;
            return delivery_io(error);
        }
        bytes = slice_from(bytes, (uint32_t)n);
    }
    while (fsync(fd) < 0) {
        if (errno != EINTR)
            return delivery_io(error);
    }
    return true;
}

static bool replace_file(int dir, struct slice name, struct slice bytes, struct slice *error) {
    for (unsigned attempt = 0; attempt < 64; attempt++) {
        uint64_t nonce;
        arc4random_buf(&nonce, sizeof nonce);
        struct slice temp = format(".delivery-{:016x}", nonce);
        int fd;
        if (!delivery_dir_create_file(dir, temp, &fd, error)) {
            if (errno == EEXIST)
                continue;
            return false;
        }
        bool ok = write_synced(fd, bytes, error);
        if (close(fd) < 0 && ok)
            ok = delivery_io(error);
        if (!ok || !delivery_dir_rename(dir, temp, dir, name, error)) {
            struct slice ignored;
            delivery_dir_unlink_file(dir, temp, &ignored);
            return false;
        }
        return delivery_dir_sync(dir, error);
    }
    errno = EEXIST;
    return delivery_io(error);
}

bool delivery_write_bytes(struct slice path, struct slice bytes, struct slice *error) {
    struct slice_option parent = path_parent(path), name = path_file_name(path);
    if (!parent.some || !name.some) {
        errno = EINVAL;
        return delivery_io(error);
    }
    int dir;
    TRY(delivery_dir_open(parent.value.length ? parent.value : TEXT("."), &dir, error));
    bool ok = replace_file(dir, name.value, bytes, error);
    close(dir);
    return ok;
}

bool delivery_sync_dir(struct slice path, struct slice *error) {
    int dir;
    TRY(delivery_dir_open(path, &dir, error));
    bool ok = delivery_dir_sync(dir, error);
    close(dir);
    return ok;
}

static bool check_size(int fd, uint32_t limit, bool exact, struct stat *st, struct slice *error) {
    if (fstat(fd, st) < 0)
        return delivery_io(error);
    if (exact && st->st_size != limit) {
        *error = DELIVERY_LAUNCH_RECORD;
        return false;
    }
    if ((uint64_t)st->st_size > limit) {
        *error = TEXT("delivery checkpoint is oversized; restore a valid record");
        return false;
    }
    return true;
}

bool delivery_read_bounded(struct slice path, uint32_t limit, bool exact, struct json *out,
                           bool *found, struct slice *error) {
    int fd;
    *found = false;
    TRY(delivery_open(path, &fd, error));
    if (fd < 0)
        return true;
    struct stat before, after;
    if (!check_size(fd, limit, exact, &before, error)) {
        close(fd);
        return false;
    }
    uint32_t size = (uint32_t)before.st_size;
    char *bytes = size ? allocate(size) : nullptr;
    bool ok = read_exact(fd, bytes, size, error);
    if (ok && fstat(fd, &after) < 0)
        ok = delivery_io(error);
    close(fd);
    TRY(ok);
    if (after.st_size != before.st_size) {
        *error = TEXT("delivery checkpoint changed length during reading");
        return false;
    }
    TRY(delivery_parse_json((struct slice){bytes, size}, out, error));
    *found = true;
    return true;
}

bool delivery_write_checkpoint(struct slice path, struct slice header, struct slice body, struct slice *error) {
    if (header.length >= DELIVERY_CHECKPOINT_BYTES - 1) {
        *error = TEXT("delivery checkpoint header is oversized");
        return false;
    }
    struct builder b = {};
    put_byte(&b, '[');
    put(&b, header);
    put_bytes(&b, ' ', DELIVERY_CHECKPOINT_BYTES - 1 - b.length);
    put_byte(&b, ',');
    put(&b, body);
    put_byte(&b, ']');
    return delivery_write_bytes(path, built(&b), error);
}

static struct timespec modified(const struct stat *st) {
#ifdef __APPLE__
    return st->st_mtimespec;
#else
    return st->st_mtim;
#endif
}

bool delivery_read_header(struct slice path, uint32_t limit, struct json *out, struct delivery_checkpoint *file,
                          bool *found, struct slice *error) {
    file->fd = -1;
    *found = false;
    int fd;
    TRY(delivery_open(path, &fd, error));
    if (fd < 0)
        return true;
    char bytes[DELIVERY_CHECKPOINT_BYTES];
    struct stat st;
    if (!check_size(fd, limit, false, &st, error) || !read_exact(fd, bytes, sizeof bytes, error)) {
        close(fd);
        return false;
    }
    if (bytes[0] != '[' || bytes[sizeof bytes - 1] != ',') {
        close(fd);
        *error = TEXT("staging predates accepted trust metadata; refresh the signed head before activation");
        return false;
    }
    if (!delivery_parse_json((struct slice){bytes + 1, sizeof bytes - 2}, out, error)) {
        close(fd);
        return false;
    }
    struct timespec mtime = modified(&st);
    *file = (struct delivery_checkpoint){fd, st.st_size, mtime.tv_sec, mtime.tv_nsec};
    *found = true;
    return true;
}

bool delivery_checkpoint_current(const struct delivery_checkpoint *checkpoint, struct slice path,
                                 bool *out, struct slice *error) {
    *out = false;
    int fd;
    TRY(delivery_open(path, &fd, error));
    if (fd < 0)
        return true;
    struct stat held, visible;
    if (fstat(fd, &visible) < 0 || fstat(checkpoint->fd, &held) < 0) {
        int code = errno;
        close(fd);
        errno = code;
        return delivery_io(error);
    }
    close(fd);
    struct timespec mtime = modified(&visible);
    *out = visible.st_dev == held.st_dev && visible.st_ino == held.st_ino
        && (uint64_t)visible.st_size == checkpoint->length
        && mtime.tv_sec == checkpoint->modified_sec && mtime.tv_nsec == checkpoint->modified_nsec;
    return true;
}

void delivery_checkpoint_close(struct delivery_checkpoint *checkpoint) {
    if (checkpoint->fd >= 0)
        close(checkpoint->fd);
    checkpoint->fd = -1;
}
#endif
