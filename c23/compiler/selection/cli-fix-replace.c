// cli/src/ops/fix/replace.rs: replacing one file atomically.
//
// The new content is written into a copy of the original, at a sibling name this process creates
// exclusively. Immediately before the rename the file is read again, and it is replaced only if it
// still has the revision its edits were computed from. The copy is removed on every path out but
// the rename.
#include "cli-fix.h"
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif
#if defined(__APPLE__)
#include <copyfile.h>
#endif

struct slice_option cli_fix_linked(const struct file_information *meta) {
    struct slice_option result = {};
#ifndef _WIN32
    if (meta->links > 1) {
        result.some = true;
        result.value = format("it has {} hard links, and replacing it would part them", (uint64_t)meta->links);
    }
#else
    (void)meta;
#endif
    return result;
}

// Creates an empty sibling of `path` that did not exist.
static bool reserve(struct slice path, struct slice *out, struct file_error *error) {
    struct slice_option name_option = path_file_name(path);
    struct slice name = name_option.some ? name_option.value : TEXT("");
    for (uint32_t n = 0; n < 1000; n++) {
        struct slice file = format(".{}.exact-fix.{}.{}", name, (uint64_t)process_id(), (uint64_t)n);
        struct slice candidate = path_with_file_name(path, file);
        int32_t handle;
        struct file_options options = {.write = true, .create_new = true};
        if (file_open(candidate, options, &handle, error)) {
            file_close(handle);
            *out = candidate;
            return true;
        }
        if (error->kind == FILE_ALREADY_EXISTS) continue;
        return false;
    }
    *error = file_error_of(FILE_ALREADY_EXISTS, TEXT("every temporary name beside it is taken"));
    return false;
}

static void remove_copy(struct slice copy) {
    struct file_error ignored = {};
    if (copy.length) file_remove(copy, &ignored);
}

static bool fail_io(struct cli_fix_failure *failure, struct file_error error, struct slice copy) {
    remove_copy(copy);
    failure->kind = CLI_FIX_FAILURE_IO;
    failure->error = error;
    return false;
}

// Copies the original into the copy, with its permissions, ACLs and extended attributes on macOS
// and its permissions elsewhere.
static bool copy_original(struct slice path, struct slice copy, struct file_error *error) {
#if defined(__APPLE__)
    struct file_options read_options = {.read = true}, write_options = {.write = true, .truncate = true};
    int32_t from = -1, to = -1;
    if (!file_open(path, read_options, &from, error)) return false;
    if (!file_open(copy, write_options, &to, error)) {
        file_close(from);
        return false;
    }
    if (fcopyfile(from, to, nullptr, COPYFILE_ALL) < 0) {
        *error = file_error_last();
        file_close(from);
        file_close(to);
        return false;
    }
    file_close(from);
    file_close(to);
    return true;
#else
    return file_copy(path, copy, error);
#endif
}

// Gives the copy the original's owner when the process may. The C file information carries no
// owner, so it is read from the original here.
static void keep_owner(struct slice path, struct slice copy) {
#ifndef _WIN32
    struct stat source;
    if (lstat(slice_c(path), &source) != 0) return;
    if (lchown(slice_c(copy), source.st_uid, source.st_gid) != 0) return;
#else
    (void)path;
    (void)copy;
#endif
}

// Opens the copy for writing, emptied, even when the original's mode does not let its owner write.
static bool open_writable(struct slice copy, const struct file_information *meta, int32_t *out,
                          struct file_error *error) {
#ifndef _WIN32
    if (chmod(slice_c(copy), (mode_t)((meta->mode & 07777) | 0200)) != 0) {
        *error = file_error_last();
        return false;
    }
#else
    (void)meta;
#endif
    struct file_options options = {.write = true, .truncate = true};
    return file_open(copy, options, out, error);
}

bool cli_fix_replace(struct slice path, const struct file_information *meta, struct slice before,
                     struct slice bytes, bool rehearse, struct cli_fix_failure *failure) {
    struct file_error io = {};
    struct slice copy = {};
    if (!reserve(path, &copy, &io)) return fail_io(failure, io, copy);
    if (!copy_original(path, copy, &io)) return fail_io(failure, io, copy);
    keep_owner(path, copy);
    int32_t out = -1;
    if (!open_writable(copy, meta, &out, &io)) return fail_io(failure, io, copy);
    if (!file_write_to(out, bytes, &io)) {
        file_close(out);
        return fail_io(failure, io, copy);
    }
#ifndef _WIN32
    // After the owner, which clears set-id bits when it changes.
    if (fchmod(out, (mode_t)(meta->mode & 07777)) != 0) {
        io = file_error_last();
        file_close(out);
        return fail_io(failure, io, copy);
    }
#endif
    if (!file_synchronize(out, &io)) {
        file_close(out);
        return fail_io(failure, io, copy);
    }
    file_close(out);
    struct u8_list current = {};
    if (!file_read(path, &current, &io)) return fail_io(failure, io, copy);
    struct slice now = cli_fix_revision(text_of_bytes(current));
    if (!slice_equal(now, before)) {
        remove_copy(copy);
        failure->kind = CLI_FIX_FAILURE_STALE;
        failure->stale = now;
        return false;
    }
    if (rehearse) {
        if (!file_remove(copy, &io)) return fail_io(failure, io, copy);
        return true;
    }
    if (!file_rename(copy, path, &io)) return fail_io(failure, io, copy);
    failure->kind = CLI_FIX_FAILURE_NONE;
    return true;
}
