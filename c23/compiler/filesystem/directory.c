// filesystem/src/directory.rs
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "directory.h"

#if EXACT_UNIX || EXACT_WINDOWS
struct slice backend_refuse(struct slice message) {
    return message;
}
#endif

#if EXACT_UNIX
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct directory_child_open {
    const struct directory *self;
    bool create;
    int32_t flags;
};
struct directory_leaf_open {
    const struct directory *self;
    int32_t flags;
};

static bool backend_with_cstr_directory(struct slice value,
                                        bool (*f)(void *context, struct slice, struct directory *out,
                                                  struct file_error *error),
                                        void *context, struct directory *out, struct file_error *error);
static bool backend_with_cstr_i32_u64_pair(struct slice value,
                                           bool (*f)(void *context, struct slice, struct i32_u64_pair *out,
                                                     struct file_error *error),
                                           void *context, struct i32_u64_pair *out, struct file_error *error);
static bool backend_open_cstr(int32_t parent, struct slice value, int32_t flags, int32_t *out,
                              struct file_error *error);
static bool directory_open_child(const struct directory *self, struct slice leaf, bool create, int32_t access,
                                 struct directory *out, struct file_error *error);
static bool directory_file_cstr_with_len(const struct directory *self, struct slice leaf, int32_t flags,
                                         struct i32_u64_pair *out, struct file_error *error);

// The access mode of a directory on the way to a leaf: an ancestor needs no read permission.
static int32_t directory_access(bool ancestor) {
#if EXACT_LINUX && defined(__linux__)
    return ancestor ? O_PATH : O_RDONLY;
#else
    (void)ancestor;
    return O_RDONLY;
#endif
}

// The name as a terminated C string, in the arena.
static char *directory_c_name(struct slice value) {
    char *name = allocate(value.length + 1);
    if (value.length)
        memcpy(name, value.at, value.length);
    return name;
}

// directory.rs:23-35
static bool backend_with_cstr_directory(struct slice value,
                                        bool (*f)(void *context, struct slice, struct directory *out,
                                                  struct file_error *error),
                                        void *context, struct directory *out, struct file_error *error) {
    for (uint32_t i = 0; i < value.length; i++)
        if (value.at[i] == 0) {
            *error = file_error_other(backend_refuse(TEXT("NUL in path")));
            return false;
        }
    return f(context, value, out, error);
}

// directory.rs:23-35
static bool backend_with_cstr_i32_u64_pair(struct slice value,
                                           bool (*f)(void *context, struct slice, struct i32_u64_pair *out,
                                                     struct file_error *error),
                                           void *context, struct i32_u64_pair *out,
                                           struct file_error *error) {
    for (uint32_t i = 0; i < value.length; i++)
        if (value.at[i] == 0) {
            *error = file_error_other(backend_refuse(TEXT("NUL in path")));
            return false;
        }
    return f(context, value, out, error);
}

// directory.rs:36-42
bool backend_checked(int32_t value, int32_t *out, struct file_error *error) {
    if (value < 0) {
        *error = file_error_last();
        return false;
    }
    *out = value;
    return true;
}

// directory.rs:43-60
static bool backend_open_cstr(int32_t parent, struct slice value, int32_t flags, int32_t *out,
                              struct file_error *error) {
    char *name = directory_c_name(value);
    int fd = openat(parent, name, flags | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK, 0644);
    if (fd < 0 && (errno == ELOOP || errno == ENOTDIR)) {
        *error = file_error_other(backend_refuse(
            TEXT("static app files cannot be symlinks; path must be a real directory or regular file")));
        return false;
    }
    return backend_checked(fd, out, error);
}

// directory.rs:63-106
bool directory_root(struct slice path, bool create, struct directory *out, struct file_error *error) {
    // macOS's fixed system aliases are normalized without consulting a
    // mutable symlink. No user-controlled path component is resolved.
    struct slice normalized = path;
    if (EXACT_MACOS
        && (slice_in(path, "/var", "/tmp", "/etc") || slice_starts(path, TEXT("/var/"))
            || slice_starts(path, TEXT("/tmp/")) || slice_starts(path, TEXT("/etc/"))))
        normalized = format("/private{}", path);
    struct path_component_list parts = path_components(normalized);
    if (!parts.count || parts.at[0].kind != PATH_ROOT) {
        *error = file_error_other(backend_refuse(TEXT("root must be absolute")));
        return false;
    }
    int32_t root;
    if (!backend_checked(open("/", O_RDONLY | directory_access(parts.count > 1) | O_DIRECTORY | O_CLOEXEC),
                         &root, error))
        return false;
    struct directory dir = {root};
    for (uint32_t i = 1; i < parts.count; i++) {
        const struct path_component *part = &parts.at[i];
        struct directory next = {};
        bool opened = false;
        if (part->kind != PATH_NORMAL)
            *error = file_error_other(backend_refuse(TEXT("invalid root component")));
        else if (!text_is_utf8(part->text))
            *error = file_error_other(backend_refuse(TEXT("non-UTF8 path")));
        else
            opened = directory_open_child(&dir, part->text, create, directory_access(i + 1 < parts.count),
                                          &next, error);
        file_close(dir.value);
        if (!opened)
            return false;
        dir = next;
    }
    *out = dir;
    return true;
}

// directory.rs:107-109
bool directory_child(const struct directory *self, struct slice leaf, bool create, struct directory *out,
                     struct file_error *error) {
    return directory_open_child(self, leaf, create, O_RDONLY, out, error);
}

// The open of one child, or its creation when `create` is set and it is absent.
static bool directory_open_or_make(void *context, struct slice leaf, struct directory *out,
                                   struct file_error *error) {
    const struct directory_child_open *request = context;
    const struct directory *self = request->self;
    int32_t fd;
    if (backend_open_cstr(self->value, leaf, request->flags, &fd, error)) {
        *out = (struct directory){fd};
        return true;
    }
    if (!request->create || error->kind != FILE_NOT_FOUND)
        return false;
    if (mkdirat(self->value, directory_c_name(leaf), 0755) < 0 && errno != EEXIST) {
        *error = file_error_last();
        return false;
    }
    if (!backend_open_cstr(self->value, leaf, request->flags, &fd, error))
        return false;
    *out = (struct directory){fd};
    return true;
}

// directory.rs:110-126
static bool directory_open_child(const struct directory *self, struct slice leaf, bool create, int32_t access,
                                 struct directory *out, struct file_error *error) {
    struct directory_child_open request = {self, create, access | O_DIRECTORY};
    return backend_with_cstr_directory(leaf, directory_open_or_make, &request, out, error);
}

// directory.rs:145-152
static bool directory_file_cstr_with_len(const struct directory *self, struct slice leaf, int32_t flags,
                                         struct i32_u64_pair *out, struct file_error *error) {
    int32_t fd;
    if (!backend_open_cstr(self->value, leaf, flags, &fd, error))
        return false;
    struct file_information info;
    if (!file_status_of(fd, &info, error)) {
        file_close(fd);
        return false;
    }
    if (info.kind != FILE_REGULAR) {
        *error = file_error_other(backend_refuse(TEXT("static app files must be regular files")));
        file_close(fd);
        return false;
    }
    *out = (struct i32_u64_pair){fd, info.size};
    return true;
}

static bool directory_open_leaf(void *context, struct slice leaf, struct i32_u64_pair *out,
                                struct file_error *error) {
    const struct directory_leaf_open *request = context;
    return directory_file_cstr_with_len(request->self, leaf, request->flags, out, error);
}

// directory.rs:156-162
bool directory_read(const struct directory *self, struct slice leaf, struct u8_list *out,
                    struct file_error *error) {
    struct directory_leaf_open request = {self, O_RDONLY};
    struct i32_u64_pair opened;
    if (!backend_with_cstr_i32_u64_pair(leaf, directory_open_leaf, &request, &opened, error))
        return false;
    bool ok = file_read_from(opened.first, out, error);
    file_close(opened.first);
    return ok;
}

// Reads up to `limit` bytes to the end of the file, as `Read::take(limit).read_to_end` does.
static bool directory_read_at_most(int32_t file, uint64_t limit, struct u8_list *out,
                                   struct file_error *error) {
    *out = (struct u8_list){};
    uint8_t chunk[4096];
    while (limit) {
        size_t want = limit < sizeof chunk ? limit : sizeof chunk;
        ssize_t got = read(file, chunk, want);
        if (got < 0 && errno == EINTR)
            continue;
        if (got < 0) {
            *error = file_error_last();
            return false;
        }
        if (!got)
            break;
        EXTEND(out, ((struct u8_list){chunk, (uint32_t)got, (uint32_t)got}));
        limit -= got;
    }
    return true;
}

// directory.rs:165-181
bool directory_read_bounded(const struct directory *self, struct slice leaf, size_t max_bytes,
                            struct u8_list *out, struct file_error *error) {
    struct directory_leaf_open request = {self, O_RDONLY};
    struct i32_u64_pair opened;
    if (!backend_with_cstr_i32_u64_pair(leaf, directory_open_leaf, &request, &opened, error))
        return false;
    uint64_t limit = max_bytes < UINT64_MAX ? (uint64_t)max_bytes + 1 : UINT64_MAX;
    bool ok = directory_read_at_most(opened.first, limit, out, error);
    file_close(opened.first);
    if (!ok)
        return false;
    if (out->count > max_bytes) {
        *error =
            file_error_other(backend_refuse(format("file `{}` exceeds {}-byte read limit", leaf, max_bytes)));
        return false;
    }
    return true;
}

// directory.rs:182-185
bool directory_names(const struct directory *self, struct slice_list *out, struct file_error *error) {
    struct slice_list_bool_pair names;
    if (!directory_names_bounded(self, SIZE_MAX, &names, error))
        return false;
    *out = names.first;
    return true;
}

// Copies the names of the entries that are not `.` or `..`, up to `limit`, as `readdir` gives them.
static bool directory_names_read(DIR *stream, size_t limit, struct slice_list *names, bool *truncated,
                                 struct file_error *error) {
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(stream);
        if (!entry) {
            if (errno) {
                *error = file_error_last();
                return false;
            }
            return true;
        }
#if EXACT_APPLE
        // d_namlen is the length of the name, without the terminating NUL.
        struct slice leaf = {entry->d_name, entry->d_namlen};
#else
        struct slice leaf = slice_of(entry->d_name);
#endif
        if (!text_is_utf8(leaf)) {
            *error = file_error_other(backend_refuse(TEXT("non-UTF8 filename")));
            return false;
        }
        if (slice_is(leaf, ".") || slice_is(leaf, ".."))
            continue;
        if (names->count >= limit) {
            *truncated = true;
            return true;
        }
        PUSH(names, slice_copy(leaf));
    }
}

// directory.rs:190-247
bool directory_names_bounded(const struct directory *self, size_t limit, struct slice_list_bool_pair *out,
                             struct file_error *error) {
    int32_t fd;
    if (!backend_open_cstr(self->value, TEXT("."), O_RDONLY | O_DIRECTORY, &fd, error))
        return false;
    DIR *stream = fdopendir(fd);
    if (!stream) {
        file_close(fd);
        *error = file_error_last();
        return false;
    }
    struct slice_list names = {};
    bool truncated = false;
    bool ok = directory_names_read(stream, limit, &names, &truncated, error);
    closedir(stream);
    if (!ok)
        return false;
    SORT(&names, slice_order);
    *out = (struct slice_list_bool_pair){names, truncated};
    return true;
}
#endif
