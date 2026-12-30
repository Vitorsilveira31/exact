// delivery/src/directory.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "directory.h"
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>

enum { DIR_FLAGS = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC };

bool delivery_io(struct slice *error) {
    int code = errno;
    if (error)
        *error = format("delivery I/O: {}", file_error_last().text);
    errno = code;
    return false;
}

bool delivery_is_leaf(int code) {
    return code == ENOTDIR || code == ELOOP;
}

const char *delivery_path(struct slice path) {
    if (!path.length || memchr(path.at, 0, path.length)) {
        errno = EINVAL;
        return nullptr;
    }
    char *s = allocate((size_t)path.length + 1);
    memcpy(s, path.at, path.length);
    s[path.length] = 0;
    return s;
}

// A child must be a single component. O_NOFOLLOW applies to the final component only.
static const char *child_name(struct slice name) {
    if (slice_is(name, ".") || slice_is(name, "..") || (name.length && memchr(name.at, '/', name.length))) {
        errno = EINVAL;
        return nullptr;
    }
    return delivery_path(name);
}

bool delivery_dir_open(struct slice path, int *out, struct slice *error) {
    const char *name = delivery_path(path);
    *out = name ? open(name, DIR_FLAGS) : -1;
    return *out >= 0 || delivery_io(error);
}

bool delivery_dir_child(int dir, struct slice name, int *out, struct slice *error) {
    const char *s = child_name(name);
    *out = s ? openat(dir, s, DIR_FLAGS) : -1;
    return *out >= 0 || errno == ENOENT || delivery_io(error);
}

int delivery_dir_create(int dir, struct slice name) {
    const char *s = child_name(name);
    return s ? mkdirat(dir, s, 0700) : -1;
}

bool delivery_dir_ensure(int dir, struct slice name, int *out, struct slice *error) {
    if (delivery_dir_create(dir, name) < 0 && errno != EEXIST)
        return delivery_io(error);
    TRY(delivery_dir_child(dir, name, out, error));
    if (*out < 0) {
        *error = TEXT("release is no longer staged; discard its late completion");
        return false;
    }
    return true;
}

bool delivery_dir_names(int dir, struct slice_list *out, struct slice *error) {
    // Opening "." gives the iterator an independent directory offset.
    int fd = openat(dir, ".", DIR_FLAGS);
    if (fd < 0)
        return delivery_io(error);
    DIR *stream = fdopendir(fd);
    if (!stream) {
        int code = errno;
        close(fd);
        errno = code;
        return delivery_io(error);
    }
    struct slice_list entries = {};
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(stream);
        if (!entry) {
            int code = errno;
            if (closedir(stream) && !code)
                code = errno;
            if (code) {
                errno = code;
                return delivery_io(error);
            }
            *out = entries;
            return true;
        }
        struct slice name = slice_of(entry->d_name);
        if (!slice_is(name, ".") && !slice_is(name, ".."))
            PUSH(&entries, slice_copy(name));
    }
}

bool delivery_regular_file(int fd, int *out, struct slice *error) {
    *out = -1;
    if (fd < 0)
        return errno == ENOENT || delivery_io(error);
    struct stat status;
    if (fstat(fd, &status) < 0) {
        int code = errno;
        close(fd);
        errno = code;
        return delivery_io(error);
    }
    if (!S_ISREG(status.st_mode)) {
        close(fd);
        errno = EINVAL;
        *error = TEXT("delivery file must be regular");
        return false;
    }
    *out = fd;
    return true;
}

bool delivery_dir_open_file(int dir, struct slice name, bool write, int *out, struct slice *error) {
    const char *s = child_name(name);
    int flags = (write ? O_RDWR : O_RDONLY) | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC;
    return delivery_regular_file(s ? openat(dir, s, flags) : -1, out, error);
}

bool delivery_dir_create_file(int dir, struct slice name, int *out, struct slice *error) {
    const char *s = child_name(name);
    int flags = O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC;
    *out = s ? openat(dir, s, flags, 0600) : -1;
    return *out >= 0 || delivery_io(error);
}

bool delivery_dir_rename(int dir, struct slice from, int to, struct slice name, struct slice *error) {
    const char *src = child_name(from);
    const char *dst = child_name(name);
    return (src && dst && renameat(dir, src, to, dst) == 0) || delivery_io(error);
}

bool delivery_dir_unlink_file(int dir, struct slice name, struct slice *error) {
    const char *s = child_name(name);
    return (s && unlinkat(dir, s, 0) == 0) || delivery_io(error);
}

bool delivery_dir_remove_empty(int dir, struct slice name, struct slice *error) {
    const char *s = child_name(name);
    return (s && unlinkat(dir, s, AT_REMOVEDIR) == 0) || delivery_io(error);
}

bool delivery_dir_sync(int dir, struct slice *error) {
    while (fsync(dir) < 0) {
        if (errno == EINTR)
            continue;
        *error = format("sync delivery directory; reopen the store to check the visible commit: {}",
                        file_error_last().text);
        return false;
    }
    return true;
}

bool delivery_dir_clear(int dir, struct slice *error) {
    struct slice_list names;
    TRY(delivery_dir_names(dir, &names, error));
    EACH(name, names) {
        int child;
        struct slice detail;
        if (!delivery_dir_child(dir, *name, &child, &detail)) {
            if (!delivery_is_leaf(errno)) {
                *error = detail;
                return false;
            }
            TRY(delivery_dir_unlink_file(dir, *name, error));
        } else if (child >= 0) {
            bool cleared = delivery_dir_clear(child, error);
            close(child);
            TRY(cleared);
            TRY(delivery_dir_remove_empty(dir, *name, error));
        }
    }
    return true;
}
#endif
