// Files and directories as the standard library gives them on Unix: the same system calls, and the same
// error kinds and texts. Directory trees are removed and made as `remove_dir_all` and `create_dir_all`
// do, which never follow a link.
#ifndef _WIN32
#include "file.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

// The kind that the standard library gives an OS error. Kinds that the enumeration lacks are "other".
static enum file_error_kind kind_of_code(int code) {
    switch (code) {
    case ENOENT: return FILE_NOT_FOUND;
    case EEXIST: return FILE_ALREADY_EXISTS;
    case EACCES:
    case EPERM: return FILE_PERMISSION_DENIED;
    case ENOTDIR: return FILE_NOT_A_DIRECTORY;
    case EISDIR: return FILE_IS_A_DIRECTORY;
    case ENOTEMPTY: return FILE_DIRECTORY_NOT_EMPTY;
    case EINVAL: return FILE_INVALID_INPUT;
    case EPIPE: return FILE_BROKEN_PIPE;
    case EAGAIN: return FILE_WOULD_BLOCK;
    case EINTR: return FILE_INTERRUPTED;
    default: return FILE_OTHER;
    }
}

// The text of an OS error, as `io::Error` prints it.
static struct file_error error_of_code(int code) {
    struct slice text = format("{} (os error {})", slice_of(strerror(code)), (int64_t)code);
    return (struct file_error){kind_of_code(code), text};
}

// Writes the error of a failed call, when the caller asks, and gives false.
static bool fail(int code, struct file_error *error) {
    if (error) *error = error_of_code(code);
    return false;
}

static bool fail_text(enum file_error_kind kind, struct slice text, struct file_error *error) {
    if (error) *error = (struct file_error){kind, text};
    return false;
}

struct file_error file_error_last(void) {
    return error_of_code(errno);
}
struct file_error file_error_other(struct slice text) {
    return (struct file_error){FILE_OTHER, text};
}
struct file_error file_error_of(enum file_error_kind kind, struct slice text) {
    return (struct file_error){kind, text};
}

// A path as a terminated string for a system call. A path with a NUL byte is refused, as in Rust.
static bool c_path(struct slice path, const char **out, struct file_error *error) {
    for (uint32_t i = 0; i < path.length; i++)
        if (path.at[i] == '\0')
            return fail_text(FILE_INVALID_INPUT, TEXT("file name contained an unexpected NUL byte"), error);
    char *copy = allocate((size_t)path.length + 1);
    memcpy(copy, path.at, path.length);
    *out = copy;
    return true;
}

static int64_t nanoseconds(struct timespec time) {
    return (int64_t)time.tv_sec * 1000000000 + time.tv_nsec;
}

static struct file_information information_of(const struct stat *st) {
    enum file_kind kind = S_ISREG(st->st_mode)   ? FILE_REGULAR
                          : S_ISDIR(st->st_mode) ? FILE_DIRECTORY
                          : S_ISLNK(st->st_mode) ? FILE_LINK
                                                 : FILE_SPECIAL;
#ifdef __APPLE__
    struct timespec modified = st->st_mtimespec, changed = st->st_ctimespec;
#else
    struct timespec modified = st->st_mtim, changed = st->st_ctim;
#endif
    return (struct file_information){kind,
                                     (uint64_t)st->st_size,
                                     nanoseconds(modified),
                                     nanoseconds(changed),
                                     (uint64_t)st->st_dev,
                                     (uint64_t)st->st_ino,
                                     (uint32_t)st->st_nlink,
                                     (uint32_t)st->st_mode};
}

bool file_status(struct slice path, struct file_information *out, struct file_error *error) {
    const char *name;
    struct stat st;
    if (!c_path(path, &name, error)) return false;
    if (stat(name, &st) != 0) return fail(errno, error);
    *out = information_of(&st);
    return true;
}

bool file_link_status(struct slice path, struct file_information *out, struct file_error *error) {
    const char *name;
    struct stat st;
    if (!c_path(path, &name, error)) return false;
    if (lstat(name, &st) != 0) return fail(errno, error);
    *out = information_of(&st);
    return true;
}

// Whether `stat` (or `lstat`, when `follow` is false) succeeds, and what it found.
static bool stat_of(struct slice path, bool follow, struct stat *st) {
    const char *name;
    if (!c_path(path, &name, nullptr)) return false;
    return (follow ? stat(name, st) : lstat(name, st)) == 0;
}

bool path_exists(struct slice path) {
    struct stat st;
    return stat_of(path, true, &st);
}

bool path_is_file(struct slice path) {
    struct stat st;
    return stat_of(path, true, &st) && S_ISREG(st.st_mode);
}

bool path_is_directory(struct slice path) {
    struct stat st;
    return stat_of(path, true, &st) && S_ISDIR(st.st_mode);
}

bool path_is_link(struct slice path) {
    struct stat st;
    return stat_of(path, false, &st) && S_ISLNK(st.st_mode);
}

bool path_canonical(struct slice path, struct slice *out, struct file_error *error) {
    const char *name;
    if (!c_path(path, &name, error)) return false;
    char *resolved = realpath(name, nullptr);
    if (!resolved) return fail(errno, error);
    *out = slice_copy(slice_of(resolved));
    free(resolved);
    return true;
}

// Reads a descriptor to its end, from wherever it stands.
static bool read_to_end(int fd, struct u8_list *out, struct file_error *error) {
    while (true) {
        if (out->room - out->count < 4096) list_grow((void **)&out->at, &out->room, out->count, 4096, 1);
        ssize_t got = read(fd, out->at + out->count, out->room - out->count);
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) return fail(errno, error);
        if (got == 0) return true;
        out->count += (uint32_t)got;
    }
}

// Writes all of the bytes, as `write_all` does.
static bool write_all(int fd, struct slice bytes, struct file_error *error) {
    uint32_t done = 0;
    while (done < bytes.length) {
        ssize_t put_now = write(fd, bytes.at + done, bytes.length - done);
        if (put_now < 0 && errno == EINTR) continue;
        if (put_now < 0) return fail(errno, error);
        if (put_now == 0) return fail_text(FILE_OTHER, TEXT("failed to write whole buffer"), error);
        done += (uint32_t)put_now;
    }
    return true;
}

static bool open_path(struct slice path, int flags, mode_t mode, int *out, struct file_error *error) {
    const char *name;
    if (!c_path(path, &name, error)) return false;
    int fd = open(name, flags | O_CLOEXEC, mode);
    if (fd < 0) return fail(errno, error);
    *out = fd;
    return true;
}

bool file_read(struct slice path, struct u8_list *out, struct file_error *error) {
    int fd;
    *out = (struct u8_list){};
    if (!open_path(path, O_RDONLY, 0, &fd, error)) return false;
    bool done = read_to_end(fd, out, error);
    close(fd);
    return done;
}

bool file_read_text(struct slice path, struct slice *out, struct file_error *error) {
    struct u8_list bytes;
    if (!file_read(path, &bytes, error)) return false;
    struct slice text = text_of_bytes(bytes);
    if (!text_is_utf8(text))
        return fail_text(FILE_INVALID_DATA, TEXT("stream did not contain valid UTF-8"), error);
    *out = text;
    return true;
}

bool file_write(struct slice path, struct u8_list bytes, struct file_error *error) {
    int fd;
    if (!open_path(path, O_WRONLY | O_CREAT | O_TRUNC, 0666, &fd, error)) return false;
    bool done = write_all(fd, text_of_bytes(bytes), error);
    close(fd);
    return done;
}

bool file_write_text(struct slice path, struct slice text, struct file_error *error) {
    return file_write(path, bytes_of_text(text), error);
}

// The permissions of a copy are set on the destination when it is a regular file, also when it existed
// before, as `open_to_and_set_permissions` does.
static bool copy_permissions(int target, mode_t mode, struct file_error *error) {
    struct stat dest;
    if (fstat(target, &dest) != 0) return fail(errno, error);
    if (!S_ISREG(dest.st_mode)) return true;
    return fchmod(target, mode & 07777) == 0 ? true : fail(errno, error);
}

// `fs::copy`: a regular file is copied with its permissions. The copy-on-write clone that the standard
// library tries first on Apple systems gives the same bytes, so it is not repeated here.
bool file_copy(struct slice from, struct slice to, struct file_error *error) {
    int source, target;
    struct stat st;
    if (!open_path(from, O_RDONLY, 0, &source, error)) return false;
    if (fstat(source, &st) != 0) {
        int code = errno;
        close(source);
        return fail(code, error);
    }
    if (!S_ISREG(st.st_mode)) {
        close(source);
        return fail_text(FILE_INVALID_INPUT,
                         TEXT("the source path is neither a regular file nor a symlink to a regular file"),
                         error);
    }
    if (!open_path(to, O_WRONLY | O_CREAT | O_TRUNC, st.st_mode & 07777, &target, error)) {
        close(source);
        return false;
    }
    struct u8_list bytes = {};
    bool done = copy_permissions(target, st.st_mode, error) && read_to_end(source, &bytes, error)
                && write_all(target, text_of_bytes(bytes), error);
    close(source);
    close(target);
    return done;
}

// Runs one call on two terminated paths.
static bool two_paths(struct slice a, struct slice b, int (*call)(const char *, const char *),
                      struct file_error *error) {
    const char *first, *second;
    if (!c_path(a, &first, error) || !c_path(b, &second, error)) return false;
    return call(first, second) == 0 ? true : fail(errno, error);
}

static int rename_call(const char *from, const char *to) {
    return rename(from, to);
}
static int link_call(const char *target, const char *path) {
    return link(target, path);
}
static int symbolic_call(const char *target, const char *path) {
    return symlink(target, path);
}

bool file_rename(struct slice from, struct slice to, struct file_error *error) {
    return two_paths(from, to, rename_call, error);
}

bool file_remove(struct slice path, struct file_error *error) {
    const char *name;
    if (!c_path(path, &name, error)) return false;
    return unlink(name) == 0 ? true : fail(errno, error);
}

bool file_link(struct slice target, struct slice path, struct file_error *error) {
    return two_paths(target, path, symbolic_call, error);
}

bool file_hard_link(struct slice target, struct slice path, struct file_error *error) {
    return two_paths(target, path, link_call, error);
}

bool file_read_link(struct slice path, struct slice *out, struct file_error *error) {
    const char *name;
    if (!c_path(path, &name, error)) return false;
    size_t room = 256;
    while (true) {
        char *buffer = allocate(room);
        ssize_t got = readlink(name, buffer, room);
        if (got < 0) return fail(errno, error);
        if ((size_t)got < room) {
            *out = (struct slice){buffer, (uint32_t)got};
            return true;
        }
        room *= 2;
    }
}

// The kind of an entry from its `d_type`, or from a look at the entry when the system does not say.
static enum file_kind entry_kind(struct slice path, unsigned char type) {
    switch (type) {
    case DT_DIR: return FILE_DIRECTORY;
    case DT_LNK: return FILE_LINK;
    case DT_REG: return FILE_REGULAR;
    case DT_UNKNOWN: {
        struct file_information info;
        return file_link_status(path, &info, nullptr) ? info.kind : FILE_SPECIAL;
    }
    default: return FILE_SPECIAL;
    }
}

// The next entry other than "." and "..": 1 for an entry, 0 at the end, and -1 with `code` set when the
// system refuses. `errno` is read at once, before anything else can change it.
static int next_entry(DIR *dir, struct directory_entry *out, struct slice directory, int *code) {
    while (true) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            *code = errno;
            return *code ? -1 : 0;
        }
        struct slice name = slice_of(entry->d_name);
        if (slice_is(name, ".") || slice_is(name, "..")) continue;
        out->name = slice_copy(name);
        out->path = path_join(directory, out->name);
        out->kind = entry_kind(out->path, entry->d_type);
        return 1;
    }
}

bool directory_entries(struct slice path, struct directory_entry_list *out, struct file_error *error) {
    const char *name;
    *out = (struct directory_entry_list){};
    if (!c_path(path, &name, error)) return false;
    DIR *dir = opendir(name);
    if (!dir) return fail(errno, error);
    while (true) {
        struct directory_entry entry;
        int code = 0;
        int status = next_entry(dir, &entry, path, &code);
        if (status == 0) break;
        if (status < 0) {
            closedir(dir);
            return fail(code, error);
        }
        PUSH(out, entry);
    }
    closedir(dir);
    return true;
}

bool directory_make(struct slice path, struct file_error *error) {
    const char *name;
    if (!c_path(path, &name, error)) return false;
    return mkdir(name, 0777) == 0 ? true : fail(errno, error);
}

// `create_dir_all`: the missing ancestors are made from the top down, and a directory already there is
// not an error.
bool directory_make_all(struct slice path, struct file_error *error) {
    const char *name;
    if (!c_path(path, &name, error)) return false;
    if (path.length == 0 || !path_parent(path).some) return true;
    struct slice_list ancestors = path_ancestors(path);
    uint32_t uncreated = 0;
    for (uint32_t i = 0; i < ancestors.count; i++) {
        struct slice ancestor = ancestors.at[i];
        if (ancestor.length == 0 || !path_parent(ancestor).some) break;
        if (directory_make(ancestor, nullptr)) break;
        int code = errno;
        if (code == ENOENT) {
            uncreated++;
            continue;
        }
        if (code == EEXIST && path_is_directory(ancestor)) break;
        return fail(code, error);
    }
    for (uint32_t i = uncreated; i-- > 0;) {
        if (directory_make(ancestors.at[i], nullptr)) continue;
        int code = errno;
        if (code == EEXIST && path_is_directory(ancestors.at[i])) continue;
        return fail(code, error);
    }
    return true;
}

bool directory_remove(struct slice path, struct file_error *error) {
    const char *name;
    if (!c_path(path, &name, error)) return false;
    return rmdir(name) == 0 ? true : fail(errno, error);
}

// Opens a directory without following a link: a file or a link in its place fails with `ENOTDIR` or
// `ELOOP`.
static int open_directory(int parent, const char *name) {
    return openat(parent, name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_DIRECTORY);
}

static bool remove_tree(int parent, const char *name, bool top, struct file_error *error);

// Removes each entry of an open directory, which the call closes. Only a directory is entered; a
// link, a file, or any other entry is unlinked. An entry that vanishes meanwhile is no error.
static bool remove_contents(int dir_fd, struct file_error *error) {
    DIR *dir = fdopendir(dir_fd);
    if (!dir) {
        int code = errno;
        close(dir_fd);
        return fail(code, error);
    }
    bool done = true;
    while (true) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            int code = errno;
            if (code) {
                done = fail(code, error);
            }
            break;
        }
        struct slice name = slice_of(entry->d_name);
        if (slice_is(name, ".") || slice_is(name, "..")) continue;
        struct file_error child_error = {};
        bool child_done;
        if (entry->d_type == DT_DIR || entry->d_type == DT_UNKNOWN) {
            child_done = remove_tree(dir_fd, entry->d_name, false, &child_error);
        } else {
            child_done = unlinkat(dir_fd, entry->d_name, 0) == 0 || fail(errno, &child_error);
        }
        if (!child_done && child_error.kind != FILE_NOT_FOUND) {
            done = fail_text(child_error.kind, child_error.text, error);
            break;
        }
    }
    closedir(dir);
    return done;
}

// Removes the entry `name` of `parent` (or of the working directory) when it is a directory, with its
// contents. At the top, a path that is not a directory is an error, as it is for `remove_dir_all`.
static bool remove_tree(int parent, const char *name, bool top, struct file_error *error) {
    int fd = open_directory(parent, name);
    if (fd < 0) {
        int code = errno;
        if (top || (code != ENOTDIR && code != ELOOP)) return fail(code, error);
        return unlinkat(parent, name, 0) == 0 || fail(errno, error);
    }
    if (!remove_contents(fd, error)) return false;
    if (unlinkat(parent, name, AT_REMOVEDIR) == 0) return true;
    return errno == ENOENT || fail(errno, error);
}

// `remove_dir_all`: a link is removed as a link, and anything else must be a directory.
bool directory_remove_all(struct slice path, struct file_error *error) {
    const char *name;
    struct stat st;
    if (!c_path(path, &name, error)) return false;
    if (lstat(name, &st) != 0) return fail(errno, error);
    if (S_ISLNK(st.st_mode)) return unlink(name) == 0 ? true : fail(errno, error);
    return remove_tree(AT_FDCWD, name, true, error);
}

// The open options as the standard library turns them into flags, with its refusals.
static bool open_flags(struct file_options o, int *out, struct file_error *error) {
    if (!o.read && !o.write && !o.append) {
        if (o.create || o.create_new || o.truncate)
            return fail_text(FILE_INVALID_INPUT,
                             TEXT("creating or truncating a file requires write or append access"), error);
        return fail_text(FILE_INVALID_INPUT,
                         TEXT("must specify at least one of read, write, or append access"), error);
    }
    if (o.append)
        *out = o.read ? O_RDWR | O_APPEND : O_WRONLY | O_APPEND;
    else
        *out = o.read && o.write ? O_RDWR : o.write ? O_WRONLY : O_RDONLY;
    if (!o.write && !o.append) {
        if (o.truncate || o.create || o.create_new)
            return fail_text(FILE_INVALID_INPUT,
                             TEXT("creating or truncating a file requires write or append access"), error);
    } else if (o.append && o.truncate && !o.create_new) {
        return fail_text(FILE_INVALID_INPUT, TEXT("append and truncate cannot both be enabled"), error);
    }
    if (o.create_new)
        *out |= O_CREAT | O_EXCL;
    else if (o.create && o.truncate)
        *out |= O_CREAT | O_TRUNC;
    else if (o.create)
        *out |= O_CREAT;
    else if (o.truncate)
        *out |= O_TRUNC;
    if (o.no_follow) *out |= O_NOFOLLOW;
    return true;
}

// The path is converted before the options are checked, as `OpenOptions::open` does.
bool file_open(struct slice path, struct file_options options, int32_t *out, struct file_error *error) {
    const char *name;
    int flags, fd;
    if (!c_path(path, &name, error) || !open_flags(options, &flags, error)) return false;
    fd = open(name, flags | O_CLOEXEC, 0666);
    if (fd < 0) return fail(errno, error);
    *out = fd;
    return true;
}

void file_close(int32_t file) {
    close(file);
}

bool file_status_of(int32_t file, struct file_information *out, struct file_error *error) {
    struct stat st;
    if (fstat(file, &st) != 0) return fail(errno, error);
    *out = information_of(&st);
    return true;
}

bool file_read_from(int32_t file, struct u8_list *out, struct file_error *error) {
    *out = (struct u8_list){};
    return read_to_end(file, out, error);
}

bool file_write_to(int32_t file, struct slice text, struct file_error *error) {
    return write_all(file, text, error);
}

bool file_synchronize(int32_t file, struct file_error *error) {
    return fsync(file) == 0 ? true : fail(errno, error);
}

bool file_try_lock(int32_t file, struct file_error *error) {
    return flock(file, LOCK_EX | LOCK_NB) == 0 ? true : fail(errno, error);
}

void file_unlock(int32_t file) {
    flock(file, LOCK_UN);
}

bool text_is_utf8(struct slice bytes) {
    return valid_utf8(bytes.at, bytes.length);
}
#endif
