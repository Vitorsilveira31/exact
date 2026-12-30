// Temporary files and directories as the tempfile crate (3) makes them. A name is a prefix, six random
// letters or digits and a suffix; a name that is taken is tried again, up to 65536 times. A file is created
// exclusively, with mode 0600; a directory has mode 0700, or 0777 when it is shared. The umask applies to both.
// Persisting renames the file over a name, or without replacing one: renameatx_np with RENAME_EXCL on Apple,
// renameat2 with RENAME_NOREPLACE on Linux, and otherwise, or where the kernel refuses that flag, link and unlink.
#ifdef __linux__
#define _GNU_SOURCE
#endif
#include "command.h"
#include <fcntl.h>
#include <string.h>
#ifndef _WIN32
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
#else
#include <io.h>
#pragma push_macro("TEXT")
#include <windows.h>
#pragma pop_macro("TEXT")
#endif

enum { TEMPORARY_ATTEMPTS = 65536, TEMPORARY_RANDOM = 6 };
#define TEMPORARY_LETTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
#define TEMPORARY_RENAME_NOREPLACE 1 // RENAME_NOREPLACE of the Linux headers

bool character_is_escaped(uint32_t code); // text.c

static bool set_error(struct file_error *error, struct file_error inner) {
    *error = inner;
    return false;
}

static struct file_error nul_error(void) {
    return file_error_of(FILE_INVALID_INPUT, TEXT("file name contained an unexpected NUL byte"));
}

// The length of the well-formed UTF-8 sequence at `at`, or 0 when the bytes there are not one.
static uint32_t sequence_width(struct slice path, uint32_t at) {
    uint8_t lead = (uint8_t)path.at[at];
    uint32_t width = lead < 0x80                   ? 1
                     : lead >= 0xc2 && lead < 0xe0 ? 2
                     : lead >= 0xe0 && lead < 0xf0 ? 3
                     : lead >= 0xf0 && lead < 0xf5 ? 4
                                                   : 0;
    if (!width || path.length - at < width) return 0;
    return valid_utf8_length(path.at + at, width) == width ? width : 0;
}

// A character as `Path`'s Debug writes it inside the quotes.
static void put_path_character(struct builder *b, uint32_t code) {
    switch (code) {
    case 0: put(b, TEXT("\\0")); return;
    case '\t': put(b, TEXT("\\t")); return;
    case '\n': put(b, TEXT("\\n")); return;
    case '\r': put(b, TEXT("\\r")); return;
    case '\\': put(b, TEXT("\\\\")); return;
    case '"': put(b, TEXT("\\\"")); return;
    default: break;
    }
    if (code < 0x20 || code == 0x7f || (code >= 0x80 && character_is_escaped(code)))
        put_format(b, "\\u{{{:x}}}", code);
    else
        put_code_point(b, code);
}

// `Path`'s Debug: the path in quotes, where a byte that is not well-formed UTF-8 is written as `\xNN`.
static void put_path_debug(struct builder *b, struct slice path) {
    static const char hex_digits[] = "0123456789ABCDEF";
    put_byte(b, '"');
    for (uint32_t at = 0; at < path.length;) {
        if (sequence_width(path, at)) {
            put_path_character(b, next_code_point(path, &at));
            continue;
        }
        uint8_t byte = (uint8_t)path.at[at++];
        put(b, TEXT("\\x"));
        put_byte(b, hex_digits[byte >> 4]);
        put_byte(b, hex_digits[byte & 15]);
    }
    put_byte(b, '"');
}

// `io::Error::with_err_path`: the error's text is followed by the path it concerns.
static struct file_error at_path(struct file_error inner, struct slice path) {
    struct builder b = {};
    put(&b, inner.text);
    put(&b, TEXT(" at path "));
    put_path_debug(&b, path);
    return (struct file_error){inner.kind, built(&b)};
}

static void copy_text(char *to, struct slice from) {
    if (from.length) memcpy(to, from.at, from.length);
}

// The prefix and the suffix as given; a prefix that is not given is ".tmp" and a suffix that is not given is "".
static struct slice prefix_of(struct temporary_options options) {
    return options.prefix.at ? options.prefix : TEXT(".tmp");
}
static struct slice suffix_of(struct temporary_options options) {
    return options.suffix.at ? options.suffix : TEXT("");
}

// `env::temp_dir`: TMPDIR when it is set, even to an empty text. Without it, Apple systems give the user's own
// directory, and any other system gives /tmp, which `directory_temporary` returns.
static struct slice system_temporary(void) {
#ifdef __APPLE__
    struct slice_option set = environment(TEXT("TMPDIR"));
    if (set.some) return set.value;
    size_t size = confstr(_CS_DARWIN_USER_TEMP_DIR, nullptr, 0);
    if (!size) return TEXT("/tmp");
    char *buffer = allocate(size);
    if (confstr(_CS_DARWIN_USER_TEMP_DIR, buffer, size) != size) return TEXT("/tmp");
    return (struct slice){buffer, (uint32_t)(size - 1)};
#else
    return directory_temporary();
#endif
}

// The directory that the names go into, made absolute as `create_helper` does: a relative one is joined to the
// current directory, and the join keeps the directory's own text.
static bool absolute_directory(struct slice directory, struct slice *out, struct file_error *error) {
    struct slice current;
    if (path_is_absolute(directory)) {
        *out = directory;
        return true;
    }
    if (!directory_current(&current, error)) return false;
    *out = path_join(current, directory);
    return true;
}

// The prefix, six random characters and the suffix.
static struct slice random_name(struct slice prefix, struct slice suffix) {
    uint32_t count = prefix.length + TEMPORARY_RANDOM + suffix.length;
    char *name = allocate(count + 1);
    const char letters[] = TEMPORARY_LETTERS;
    copy_text(name, prefix);
    for (uint32_t i = 0; i < TEMPORARY_RANDOM; i++)
        name[prefix.length + i] = letters[random_u64() % (sizeof letters - 1)];
    copy_text(name + prefix.length + TEMPORARY_RANDOM, suffix);
    return (struct slice){name, count};
}

// Makes a directory or an exclusively created file at `path`, or fails with the error of the system.
static bool make_at(struct slice path, bool directory, bool shared, int32_t *file, struct file_error *error);

// Makes an entry with a new name in the directory, as `create_helper`: a taken name is tried again, and
// any other failure is reported with the path that it concerns.
static bool create_named(struct temporary_options options, bool directory, struct slice *path, int32_t *file,
                         struct file_error *error) {
    struct slice base;
    struct slice given = options.directory.length ? options.directory : system_temporary();
    if (!absolute_directory(given, &base, error)) return false;
    for (uint32_t attempt = 0; attempt < TEMPORARY_ATTEMPTS; attempt++) {
        struct slice name = path_join(base, random_name(prefix_of(options), suffix_of(options)));
        struct file_error inner = {};
        if (make_at(name, directory, options.shared, file, &inner)) {
            *path = name;
            return true;
        }
        if (inner.kind != FILE_ALREADY_EXISTS) return set_error(error, at_path(inner, name));
    }
    struct file_error taken = file_error_of(FILE_ALREADY_EXISTS, TEXT("too many temporary files exist"));
    return set_error(error, at_path(taken, base));
}

bool temporary_directory_new(struct temporary_options options, struct slice *path, struct file_error *error) {
    struct file_error local;
    int32_t unused = -1;
    return create_named(options, true, path, &unused, error ? error : &local);
}

bool temporary_file_new(struct temporary_options options, struct slice *path, int32_t *file,
                        struct file_error *error) {
    struct file_error local;
    return create_named(options, false, path, file, error ? error : &local);
}

#ifndef _WIN32

// The error of an OS error number, as `io::Error::from_raw_os_error` gives it.
static struct file_error error_for(int code) {
    errno = code;
    return file_error_last();
}

// A path as terminated text for a system call. A NUL byte in it is refused.
static bool c_string(struct slice path, const char **out, struct file_error *error) {
    if (path.length && memchr(path.at, '\0', path.length) != nullptr) return set_error(error, nul_error());
    char *copy = allocate((size_t)path.length + 1);
    copy_text(copy, path);
    *out = copy;
    return true;
}

static bool make_at(struct slice path, bool directory, bool shared, int32_t *file, struct file_error *error) {
    const char *name;
    if (!c_string(path, &name, error)) return false;
    if (directory) {
        if (mkdir(name, shared ? 0777 : 0700) == 0) return true;
        return set_error(error, error_for(errno));
    }
    int descriptor = open(name, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (descriptor < 0) return set_error(error, error_for(errno));
    *file = descriptor;
    return true;
}

// `rename` for an existing name, or, without replacing one, the first of renameatx_np, renameat2 and
// link-then-unlink that the system has. Only "not supported" refusals move on to the next.
static bool move_file(struct slice path, struct slice to, bool replace, struct file_error *error) {
    const char *from, *target;
    if (!c_string(path, &from, error) || !c_string(to, &target, error)) return false;
    if (replace) {
        if (rename(from, target) == 0) return true;
        return set_error(error, error_for(errno));
    }
#ifdef __APPLE__
    if (renameatx_np(AT_FDCWD, from, AT_FDCWD, target, RENAME_EXCL) == 0) return true;
    if (errno != ENOSYS && errno != EINVAL) return set_error(error, error_for(errno));
#elif defined __linux__
    if (syscall(SYS_renameat2, AT_FDCWD, from, AT_FDCWD, target, TEMPORARY_RENAME_NOREPLACE) == 0)
        return true;
    if (errno != ENOSYS && errno != EINVAL) return set_error(error, error_for(errno));
#endif
    if (link(from, target) != 0) return set_error(error, error_for(errno));
    unlink(from);
    return true;
}

#else

// The text of a Windows error, as `io::Error` prints it: the system's message without its line end.
static struct file_error error_of_windows(DWORD code) {
    wchar_t *wide = nullptr;
    DWORD units = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM
                                     | FORMAT_MESSAGE_IGNORE_INSERTS,
                                 nullptr, code, 0, (LPWSTR)&wide, 0, nullptr);
    int bytes = units ? WideCharToMultiByte(CP_UTF8, 0, wide, (int)units, nullptr, 0, nullptr, nullptr) : 0;
    char *utf8 = allocate((size_t)bytes + 1);
    if (bytes) WideCharToMultiByte(CP_UTF8, 0, wide, (int)units, utf8, bytes, nullptr, nullptr);
    if (wide) LocalFree(wide);
    struct slice message = slice_trim_end((struct slice){utf8, (uint32_t)bytes});
    enum file_error_kind kind = FILE_OTHER;
    switch (code) {
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS: kind = FILE_ALREADY_EXISTS; break;
    case ERROR_ACCESS_DENIED: kind = FILE_PERMISSION_DENIED; break;
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND: kind = FILE_NOT_FOUND; break;
    }
    return file_error_of(kind, format("{} (os error {})", message, (int64_t)code));
}

// The path as UTF-16 for the wide functions. A NUL character in it is refused.
static bool wide_string(struct slice path, wchar_t **out, struct file_error *error) {
    if (path.length && memchr(path.at, '\0', path.length) != nullptr) return set_error(error, nul_error());
    int units = MultiByteToWideChar(CP_UTF8, 0, path.at, (int)path.length, nullptr, 0);
    wchar_t *text = allocate(((size_t)units + 1) * sizeof *text);
    MultiByteToWideChar(CP_UTF8, 0, path.at, (int)path.length, text, units);
    *out = text;
    return true;
}

static bool make_at(struct slice path, bool directory, bool shared, int32_t *file, struct file_error *error) {
    wchar_t *name;
    (void)shared; // Windows has no modes; the directory's access comes from its parent
    if (!wide_string(path, &name, error)) return false;
    if (directory) {
        if (CreateDirectoryW(name, nullptr)) return true;
        return set_error(error, error_of_windows(GetLastError()));
    }
    HANDLE handle = CreateFileW(name, GENERIC_READ | GENERIC_WRITE,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return set_error(error, error_of_windows(GetLastError()));
    *file = _open_osfhandle((intptr_t)handle, _O_RDWR);
    return true;
}

// `MoveFileExW`: with MOVEFILE_REPLACE_EXISTING over a name, and without any flag otherwise.
static bool move_file(struct slice path, struct slice to, bool replace, struct file_error *error) {
    wchar_t *from, *target;
    if (!wide_string(path, &from, error) || !wide_string(to, &target, error)) return false;
    DWORD flags = replace ? MOVEFILE_REPLACE_EXISTING : 0;
    if (MoveFileExW(from, target, flags)) return true;
    return set_error(error, error_of_windows(GetLastError()));
}

#endif

bool temporary_persist(struct slice path, struct slice to, struct file_error *error) {
    struct file_error local;
    return move_file(path, to, true, error ? error : &local);
}

bool temporary_persist_new(struct slice path, struct slice to, struct file_error *error) {
    struct file_error local;
    return move_file(path, to, false, error ? error : &local);
}
