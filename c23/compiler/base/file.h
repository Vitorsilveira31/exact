// Paths, files, processes and the environment, as Rust's standard library gives them. A failing call
// writes `*error`, which may be null when nobody asks why.
#ifndef COMPILER_FILE_H
#define COMPILER_FILE_H
#include "common.h"

// ---- paths -------------------------------------------------------------------------------------
// A path is text. These read it by components: `a//b/` and `a/./b` are the path `a/b`.

enum path_component_kind : uint8_t { PATH_PREFIX, PATH_ROOT, PATH_CURRENT, PATH_PARENT, PATH_NORMAL };
struct path_component {
    enum path_component_kind kind;
    struct slice text;
};
struct path_component_list {
    struct path_component *at;
    uint32_t count, room;
};
struct path_component_list path_components(struct slice path);
struct slice path_of(struct path_component_list components); // `collect::<PathBuf>()`

struct slice path_join(struct slice base, struct slice path); // an absolute `path` replaces the base
struct slice_option path_parent(struct slice path);           // none for the root and for ""
struct slice_option path_file_name(struct slice path);        // none when it ends in `..`
struct slice_option path_file_stem(struct slice path);
struct slice_option path_extension(struct slice path); // without its dot
struct slice path_with_extension(struct slice path, struct slice extension);
struct slice path_with_file_name(struct slice path, struct slice name);
struct slice_option path_strip_prefix(struct slice path, struct slice base);
bool path_starts_with(struct slice path, struct slice base);
bool path_ends_with(struct slice path, struct slice child);
bool path_is_absolute(struct slice path);
struct slice_list path_ancestors(struct slice path); // the path itself first
bool path_same(struct slice a, struct slice b);  // component by component
int path_order(struct slice a, struct slice b); // likewise: `a/b` is before `a-b`, unlike as text

// ---- files -------------------------------------------------------------------------------------

struct file_error file_error_last(void);               // of the last system call: `io::Error::last_os_error()`
struct file_error file_error_other(struct slice text); // `io::Error::other(text)`
struct file_error file_error_of(enum file_error_kind kind, struct slice text); // `io::Error::new(kind, text)`

bool file_status(struct slice path, struct file_information *out, struct file_error *error); // `fs::metadata`
// Of a link itself: `fs::symlink_metadata`.
bool file_link_status(struct slice path, struct file_information *out, struct file_error *error);
bool path_exists(struct slice path);
bool path_is_file(struct slice path);
bool path_is_directory(struct slice path);
bool path_is_link(struct slice path);
// `canonicalize`: absolute, without links and `..`.
bool path_canonical(struct slice path, struct slice *out, struct file_error *error);

bool file_read(struct slice path, struct u8_list *out, struct file_error *error);
// `fs::read_to_string`, which refuses what is not UTF-8.
bool file_read_text(struct slice path, struct slice *out, struct file_error *error);
bool file_write(struct slice path, struct u8_list bytes, struct file_error *error);
bool file_write_text(struct slice path, struct slice text, struct file_error *error);
bool file_copy(struct slice from, struct slice to, struct file_error *error);
bool file_rename(struct slice from, struct slice to, struct file_error *error);
bool file_remove(struct slice path, struct file_error *error);
bool file_link(struct slice target, struct slice path, struct file_error *error); // a symbolic one
bool file_hard_link(struct slice target, struct slice path, struct file_error *error);
bool file_read_link(struct slice path, struct slice *out, struct file_error *error);

struct directory_entry {
    struct slice path, name;
    enum file_kind kind; // of a link, FILE_LINK
};
struct directory_entry_list {
    struct directory_entry *at;
    uint32_t count, room;
};
// `fs::read_dir`: the entries in the order in which the system gives them.
bool directory_entries(struct slice path, struct directory_entry_list *out, struct file_error *error);
bool directory_make(struct slice path, struct file_error *error);
bool directory_make_all(struct slice path, struct file_error *error); // with its parents, or already there
bool directory_remove(struct slice path, struct file_error *error);
bool directory_remove_all(struct slice path, struct file_error *error);

// An open file is its descriptor, as `File`. Close it: nothing does that at the end of a scope.
struct file_options {
    bool read, write, append, create, create_new, truncate;
    bool no_follow; // O_NOFOLLOW
};
bool file_open(struct slice path, struct file_options options, int32_t *out, struct file_error *error);
void file_close(int32_t file);
bool file_status_of(int32_t file, struct file_information *out, struct file_error *error);
bool file_read_from(int32_t file, struct u8_list *out, struct file_error *error); // to its end
bool file_write_to(int32_t file, struct slice text, struct file_error *error);     // all of it
bool file_synchronize(int32_t file, struct file_error *error);
bool file_try_lock(int32_t file, struct file_error *error); // FILE_WOULD_BLOCK when another holds it
void file_unlock(int32_t file);

// The bytes as text without a check, and back.
static inline struct slice text_of_bytes(struct u8_list bytes) {
    return (struct slice){(const char *)bytes.at, bytes.count};
}
static inline struct u8_list bytes_of_text(struct slice text) {
    return (struct u8_list){(uint8_t *)text.at, text.length, text.length};
}
bool text_is_utf8(struct slice bytes);

// ---- the process ---------------------------------------------------------------------------------

struct slice_option environment(struct slice name); // `env::var`
struct slice directory_temporary(void);
bool directory_current(struct slice *out, struct file_error *error);
bool program_path(struct slice *out, struct file_error *error); // `env::current_exe`
uint32_t process_id(void);
int64_t clock_now(void);       // nanoseconds since 1970: `SystemTime::now()`
int64_t clock_monotonic(void); // nanoseconds: `Instant::now()`
void pause_for(int64_t nanoseconds);
uint64_t random_u64(void);

bool input_read_all(struct slice *out, struct file_error *error); // standard input to its end
// One line with its line break; the empty text at the end.
bool input_read_line(struct slice *out, struct file_error *error);

enum process_stream : uint8_t { PROCESS_SHARED, PROCESS_CAPTURED, PROCESS_DISCARDED };
struct process {
    struct slice_list words; // the program and its arguments
    struct slice directory;  // "" for the current one
    struct slice_option input; // none: it reads this program's
    enum process_stream output, errors;
};
struct process_result {
    int32_t code; // -1 when a signal ended it
    struct slice output, errors; // what was captured
};
// Runs a program and waits for its end. False when it cannot start.
bool process_run(const struct process *process, struct process_result *out, struct file_error *error);
#ifndef _WIN32
bool process_run_cancellable(const struct process *process, struct process_result *out,
                             struct file_error *error, void *token, bool (*cancelled)(void *));
#endif
#endif
