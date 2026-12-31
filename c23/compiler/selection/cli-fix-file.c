// cli/src/ops/fix/file.rs: one file's outcome. Each step can end the file with a named reason;
// the file is all or nothing, so its edits apply together or none does.
#include "cli-fix.h"
#ifndef _WIN32
#include <sys/stat.h>
#endif

// `io::ErrorKind`'s text, with the special case of a missing file.
struct slice cli_fix_io_detail(const struct file_error *error) {
    if (error->kind == FILE_NOT_FOUND) return TEXT("there is no file at this path");
    switch (error->kind) {
    case FILE_ALREADY_EXISTS: return TEXT("entity already exists");
    case FILE_PERMISSION_DENIED: return TEXT("permission denied");
    case FILE_NOT_A_DIRECTORY: return TEXT("not a directory");
    case FILE_IS_A_DIRECTORY: return TEXT("is a directory");
    case FILE_DIRECTORY_NOT_EMPTY: return TEXT("directory not empty");
    case FILE_INVALID_INPUT: return TEXT("invalid input parameter");
    case FILE_INVALID_DATA: return TEXT("invalid data");
    case FILE_BROKEN_PIPE: return TEXT("broken pipe");
    case FILE_UNEXPECTED_END: return TEXT("unexpected end of file");
    case FILE_WOULD_BLOCK: return TEXT("operation would block");
    case FILE_INTERRUPTED: return TEXT("operation interrupted");
    default: return TEXT("other error");
    }
}

static struct cli_fix_outcome skipped(const struct id *id, struct slice detail) {
    return (struct cli_fix_outcome){.kind = CLI_FIX_OUTCOME_SKIPPED, .reason = {id, detail}};
}

static struct cli_fix_outcome failed(const struct file_error *error) {
    return (struct cli_fix_outcome){.kind = CLI_FIX_OUTCOME_FAILED,
                                    .reason = {&FIX_IO_FAILED, cli_fix_io_detail(error)}};
}

// What the entry is when it is not a regular file, from its metadata alone.
static const char *not_regular(const struct file_information *meta) {
    if (meta->kind == FILE_REGULAR) return nullptr;
#ifndef _WIN32
    if (S_ISFIFO((mode_t)meta->mode)) return "a FIFO";
    if (S_ISSOCK((mode_t)meta->mode)) return "a socket";
    if (S_ISBLK((mode_t)meta->mode) || S_ISCHR((mode_t)meta->mode)) return "a device";
#endif
    if (meta->kind == FILE_DIRECTORY) return "a directory";
    if (meta->kind == FILE_LINK) return "a symbolic link that resolves to nothing";
    return "not a regular file";
}

// A file's edits failed their checks: a stale revision, or edits that do not fit or overlap.
static struct cli_fix_outcome edits_refused(const struct cli_fix_edit_error_list *errors) {
    struct builder details = {};
    EACH (error, *errors) {
        if (error->kind == CLI_FIX_EDIT_ERROR_STALE)
            return skipped(&FIX_STALE_REVISION, error->actual);
        struct slice line = {};
        if (error->kind == CLI_FIX_EDIT_ERROR_OUT_OF_RANGE)
            line = format("{}..{} is outside 0..{} or splits a character", (uint64_t)error->start,
                          (uint64_t)error->end, (uint64_t)error->len);
        else if (error->kind == CLI_FIX_EDIT_ERROR_OVERLAP)
            line = format("{}..{} and {}..{} overlap", (uint64_t)error->first_start,
                          (uint64_t)error->first_end, (uint64_t)error->second_start,
                          (uint64_t)error->second_end);
        else
            line = error->error;
        if (details.length) put_text(&details, "; ");
        put(&details, line);
    }
    return skipped(&FIX_EDIT_INVALID, built(&details));
}

struct cli_fix_outcome cli_fix_decide_file(struct slice path, const struct diag_file_edit **edits,
                                           uint32_t count, bool dry_run) {
    struct file_information meta = {};
    struct file_error error = {};
    if (!file_link_status(path, &meta, &error)) return skipped(&FIX_IO_FAILED, cli_fix_io_detail(&error));
    const char *what = not_regular(&meta);
    if (what) return skipped(&FIX_IO_FAILED, format("it is {}", slice_of(what)));
    struct slice_option why = cli_fix_linked(&meta);
    if (why.some) return skipped(&FIX_IO_FAILED, why.value);
    struct u8_list bytes_list = {};
    if (!file_read(path, &bytes_list, &error)) return failed(&error);
    struct cli_fix_planned planned = {};
    struct cli_fix_edit_error_list errors = {};
    if (!cli_fix_plan_file(path, text_of_bytes(bytes_list), edits, count, &planned, &errors))
        return edits_refused(&errors);
    struct cli_fix_written written = {planned.after, planned.bytes.length};
    struct cli_fix_failure failure = {};
    if (!cli_fix_replace(path, &meta, planned.before, planned.bytes, dry_run, &failure)) {
        if (failure.kind == CLI_FIX_FAILURE_STALE) return skipped(&FIX_STALE_REVISION, failure.stale);
        return failed(&failure.error);
    }
    enum cli_fix_outcome_kind kind = dry_run ? CLI_FIX_OUTCOME_WOULD_APPLY : CLI_FIX_OUTCOME_APPLIED;
    return (struct cli_fix_outcome){.kind = kind, .written = written};
}

// Replaces the source a command read as `before`, for a verb other than `fix`, under the same
// rules, or says why not. A symbolic link stays, and its target changes.
bool cli_fix_write_source(struct slice path, struct slice before, struct slice after, struct slice *why) {
    struct slice resolved = {};
    struct file_error error = {};
    if (!path_canonical(path, &resolved, &error)) {
        *why = cli_fix_io_detail(&error);
        return false;
    }
    struct file_information meta = {};
    if (!file_link_status(resolved, &meta, &error)) {
        *why = cli_fix_io_detail(&error);
        return false;
    }
    struct slice_option linked = cli_fix_linked(&meta);
    if (linked.some) {
        *why = linked.value;
        return false;
    }
    struct slice expected = cli_fix_revision(before);
    struct cli_fix_failure failure = {};
    if (!cli_fix_replace(resolved, &meta, expected, after, false, &failure)) {
        *why = failure.kind == CLI_FIX_FAILURE_STALE ? TEXT("it changed after it was read")
                                                     : cli_fix_io_detail(&failure.error);
        return false;
    }
    return true;
}
