// Windows files use wide names and share reads, writes and deletes. The descriptor passed to the
// rest of the compiler owns the handle, including on 64-bit systems.
#ifdef _WIN32
#include "windows-text.h"
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <limits.h>
#include <winioctl.h>
#include <winternl.h>

enum { share_all = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE };

static enum file_error_kind kind_of_code(DWORD code) {
    switch (code) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_DRIVE:
    case ERROR_BAD_NETPATH:
    case ERROR_BAD_NET_NAME:
        return FILE_NOT_FOUND;
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS:
        return FILE_ALREADY_EXISTS;
    case ERROR_ACCESS_DENIED:
        return FILE_PERMISSION_DENIED;
    case ERROR_DIRECTORY:
        return FILE_NOT_A_DIRECTORY;
#ifdef ERROR_DIRECTORY_NOT_SUPPORTED
    case ERROR_DIRECTORY_NOT_SUPPORTED:
        return FILE_IS_A_DIRECTORY;
#endif
    case ERROR_DIR_NOT_EMPTY:
        return FILE_DIRECTORY_NOT_EMPTY;
    case ERROR_INVALID_PARAMETER:
    case ERROR_NEGATIVE_SEEK:
        return FILE_INVALID_INPUT;
    case ERROR_BROKEN_PIPE:
    case ERROR_NO_DATA:
        return FILE_BROKEN_PIPE;
    case ERROR_LOCK_VIOLATION:
        return FILE_WOULD_BLOCK;
    default:
        return FILE_OTHER;
    }
}

struct file_error file_error_of(enum file_error_kind kind, struct slice text) {
    return (struct file_error){kind, text};
}

struct file_error file_error_other(struct slice text) {
    return file_error_of(FILE_OTHER, text);
}

static bool fail_text(enum file_error_kind kind, struct slice text, struct file_error *error) {
    if (error)
        *error = file_error_of(kind, text);
    return false;
}

bool windows_utf8(const wchar_t *text, size_t count, struct slice *out, struct file_error *error) {
    if (!count) {
        *out = TEXT("");
        return true;
    }
    if (count > INT_MAX)
        return fail_text(FILE_INVALID_INPUT, TEXT("UTF-16 string too long"), error);
    int n =
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, (int)count, nullptr, 0, nullptr, nullptr);
    if (!n)
        return fail_text(FILE_INVALID_DATA, TEXT("invalid UTF-16 string"), error);
    char *bytes = allocate((size_t)n + 1);
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, (int)count, bytes, n, nullptr, nullptr) != n)
        return fail_text(FILE_INVALID_DATA, TEXT("invalid UTF-16 string"), error);
    *out = (struct slice){bytes, (uint32_t)n};
    return true;
}

bool windows_wide(struct slice text, wchar_t **out, struct file_error *error) {
    if (text.length > INT_MAX)
        return fail_text(FILE_INVALID_INPUT, TEXT("UTF-8 string too long"), error);
    if (text.length && memchr(text.at, 0, text.length))
        return fail_text(FILE_INVALID_INPUT, TEXT("strings passed to WinAPI cannot contain NULs"), error);
    wchar_t *wide = allocate(((size_t)text.length + 1) * sizeof *wide);
    if (text.length
        && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.at, (int)text.length, wide,
                                (int)text.length))
        return fail_text(FILE_INVALID_DATA, TEXT("invalid UTF-8 string"), error);
    *out = wide;
    return true;
}

static struct file_error error_of_code(DWORD code) {
    wchar_t message[2048];
    DWORD n = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                             message, 2048, nullptr);
    struct slice text;
    if (n == 0)
        text = format("OS Error {} (FormatMessageW() returned error {})", (int32_t)code, GetLastError());
    else {
        while (n && (message[n - 1] == ' ' || (message[n - 1] >= '\t' && message[n - 1] <= '\r')))
            n--;
        if (!windows_utf8(message, n, &text, nullptr))
            text = format("OS Error {} (FormatMessageW() returned invalid UTF-16)", (int32_t)code);
    }
    return file_error_of(kind_of_code(code), format("{} (os error {})", text, (int32_t)code));
}

struct file_error file_error_last(void) {
    return error_of_code(GetLastError());
}

bool windows_fail(DWORD code, struct file_error *error) {
    if (error)
        *error = error_of_code(code);
    return false;
}

static bool separator(wchar_t c) {
    return c == L'\\' || c == L'/';
}

// Normalize relative and long paths before adding the verbatim prefix. The prefix disables Win32
// normalization, including the conversion of forward slashes.
static bool wide_path(struct slice path, wchar_t **out, struct file_error *error) {
    wchar_t *p;
    TRY(windows_wide(path, &p, error));
    size_t n = wcslen(p);
    if (!n || !wcsncmp(p, L"\\\\?\\", 4) || !wcsncmp(p, L"\\??\\", 4)
        || (n < 247
            && ((separator(p[0]) && separator(p[1]))
                || (p[1] == ':' && (!p[2] || separator(p[2])) && !separator(p[0]))))) {
        *out = p;
        return true;
    }
    DWORD room = GetFullPathNameW(p, 0, nullptr, nullptr);
    while (room) {
        wchar_t *full = allocate(((size_t)room + 8) * sizeof *full) + 8;
        DWORD length = GetFullPathNameW(p, room, full, nullptr);
        if (length >= room) {
            room = length;
            continue;
        }
        if (!length)
            break;
        if (length >= 3 && full[1] == ':' && full[2] == '\\') {
            full -= 4;
            wmemcpy(full, L"\\\\?\\", 4);
        } else if (!wcsncmp(full, L"\\\\.\\", 4)) {
            full[2] = '?';
        } else if (!wcsncmp(full, L"\\\\", 2) && wcsncmp(full, L"\\\\?\\", 4)) {
            full -= 6;
            wmemcpy(full, L"\\\\?\\UNC\\", 8);
        }
        *out = full;
        return true;
    }
    return windows_fail(GetLastError(), error);
}

static int64_t nanoseconds(int64_t ticks) {
    // FILETIME counts 100 ns intervals since 1601. Clamp dates outside our nanosecond range.
    const int64_t epoch = 116444736000000000;
    if (ticks < epoch + INT64_MIN / 100)
        return INT64_MIN;
    if (ticks > epoch + INT64_MAX / 100)
        return INT64_MAX;
    return (ticks - epoch) * 100;
}

static enum file_kind file_kind_of(DWORD attrs, DWORD tag) {
    if ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(tag))
        return FILE_LINK;
    return (attrs & FILE_ATTRIBUTE_DIRECTORY) ? FILE_DIRECTORY : FILE_REGULAR;
}

static int64_t file_time(FILETIME time) {
    return nanoseconds((int64_t)(((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime));
}

static bool information(HANDLE file, struct file_information *out, struct file_error *error) {
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(file, &info))
        return windows_fail(GetLastError(), error);
    FILE_ATTRIBUTE_TAG_INFO tag = {};
    if ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
        && !GetFileInformationByHandleEx(file, FileAttributeTagInfo, &tag, sizeof tag))
        return windows_fail(GetLastError(), error);
    FILE_BASIC_INFO basic;
    bool has_change = GetFileInformationByHandleEx(file, FileBasicInfo, &basic, sizeof basic);
    *out = (struct file_information){
        .kind = file_kind_of(info.dwFileAttributes, tag.ReparseTag),
        .size = ((uint64_t)info.nFileSizeHigh << 32) | info.nFileSizeLow,
        .modified = file_time(info.ftLastWriteTime),
        .changed = has_change ? nanoseconds(basic.ChangeTime.QuadPart) : 0,
        .device = info.dwVolumeSerialNumber,
        .node = ((uint64_t)info.nFileIndexHigh << 32) | info.nFileIndexLow,
        .links = info.nNumberOfLinks,
        .mode = info.dwFileAttributes,
    };
    return true;
}

static HANDLE open_metadata(const wchar_t *name, bool follow) {
    DWORD flags = FILE_FLAG_BACKUP_SEMANTICS | (follow ? 0 : FILE_FLAG_OPEN_REPARSE_POINT);
    return CreateFileW(name, 0, share_all, nullptr, OPEN_EXISTING, flags, nullptr);
}

static bool status(struct slice path, bool follow, struct file_information *out, struct file_error *error) {
    wchar_t *name;
    TRY(wide_path(path, &name, error));
    HANDLE file = open_metadata(name, follow);
    if (file != INVALID_HANDLE_VALUE) {
        bool ok = information(file, out, error);
        CloseHandle(file);
        return ok;
    }
    // A locked file may still expose cached metadata through its directory entry.
    DWORD code = GetLastError();
    if (code != ERROR_SHARING_VIOLATION && code != ERROR_ACCESS_DENIED)
        return windows_fail(code, error);
    WIN32_FIND_DATAW row;
    HANDLE search = FindFirstFileExW(name, FindExInfoBasic, &row, FindExSearchNameMatch, nullptr, 0);
    if (search == INVALID_HANDLE_VALUE)
        return windows_fail(code, error);
    FindClose(search);
    enum file_kind kind = file_kind_of(row.dwFileAttributes, row.dwReserved0);
    if (follow && kind == FILE_LINK)
        return windows_fail(code, error);
    *out = (struct file_information){
        .kind = kind,
        .size = ((uint64_t)row.nFileSizeHigh << 32) | row.nFileSizeLow,
        .modified = file_time(row.ftLastWriteTime),
        .mode = row.dwFileAttributes,
    };
    return true;
}

bool file_status(struct slice path, struct file_information *out, struct file_error *error) {
    return status(path, true, out, error);
}

bool file_link_status(struct slice path, struct file_information *out, struct file_error *error) {
    return status(path, false, out, error);
}

bool path_exists(struct slice path) {
    struct file_information info;
    return file_status(path, &info, nullptr);
}

bool path_is_file(struct slice path) {
    struct file_information info;
    return file_status(path, &info, nullptr) && info.kind == FILE_REGULAR;
}

bool path_is_directory(struct slice path) {
    struct file_information info;
    return file_status(path, &info, nullptr) && info.kind == FILE_DIRECTORY;
}

bool path_is_link(struct slice path) {
    struct file_information info;
    return file_link_status(path, &info, nullptr) && info.kind == FILE_LINK;
}

bool path_canonical(struct slice path, struct slice *out, struct file_error *error) {
    wchar_t *source;
    TRY(wide_path(path, &source, error));
    HANDLE file = open_metadata(source, true);
    if (file == INVALID_HANDLE_VALUE)
        return windows_fail(GetLastError(), error);
    DWORD room = MAX_PATH;
    for (;;) {
        wchar_t *name = allocate((size_t)room * sizeof *name);
        DWORD n = GetFinalPathNameByHandleW(file, name, room, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        if (n >= room) {
            room = n;
            continue;
        }
        DWORD code = GetLastError();
        CloseHandle(file);
        return n ? windows_utf8(name, n, out, error) : windows_fail(code, error);
    }
}

static bool fail_handle(HANDLE handle, DWORD code, struct file_error *error) {
    CloseHandle(handle);
    return windows_fail(code, error);
}

bool file_open(struct slice path, struct file_options o, int32_t *out, struct file_error *error) {
    wchar_t *name;
    TRY(wide_path(path, &name, error));
    if (!o.write && !o.append && (o.truncate || o.create || o.create_new))
        return fail_text(FILE_INVALID_INPUT,
                         TEXT("creating or truncating a file requires write or append access"), error);
    if (!o.read && !o.write && !o.append)
        return fail_text(FILE_INVALID_INPUT,
                         TEXT("must specify at least one of read, write, or append access"), error);
    if (o.append && o.truncate && !o.create_new)
        return fail_text(FILE_INVALID_INPUT, TEXT("append and truncate cannot both be enabled"), error);

    DWORD access = o.read ? GENERIC_READ : 0;
    if (o.append)
        access |= FILE_GENERIC_WRITE & ~FILE_WRITE_DATA;
    else if (o.write)
        access |= GENERIC_WRITE;
    DWORD disposition = o.create_new ? CREATE_NEW : o.create ? OPEN_ALWAYS : OPEN_EXISTING;
    DWORD flags = o.no_follow || o.create_new ? FILE_FLAG_OPEN_REPARSE_POINT : 0;
    HANDLE handle = CreateFileW(name, access, share_all, nullptr, disposition, flags, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return windows_fail(GetLastError(), error);
    bool existed = disposition == OPEN_EXISTING
                   || (disposition == OPEN_ALWAYS && GetLastError() == ERROR_ALREADY_EXISTS);
    if (o.no_follow && existed) {
        FILE_ATTRIBUTE_TAG_INFO info;
        if (!GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &info, sizeof info))
            return fail_handle(handle, GetLastError(), error);
        if (info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
            return fail_handle(handle, ERROR_CANT_RESOLVE_FILENAME, error);
    }
    // Do this on the open handle, after checking the reparse point, to preserve existing attributes.
    if (o.truncate && existed && !SetEndOfFile(handle))
        return fail_handle(handle, GetLastError(), error);
    int fd = _open_osfhandle((intptr_t)handle, _O_BINARY | _O_NOINHERIT);
    if (fd == -1)
        return fail_handle(handle, errno == EMFILE ? ERROR_TOO_MANY_OPEN_FILES : ERROR_INVALID_HANDLE, error);
    *out = fd;
    return true;
}

void file_close(int32_t file) {
    _close(file);
}

static HANDLE native_file(int32_t fd) {
    return (HANDLE)_get_osfhandle(fd);
}

bool file_status_of(int32_t file, struct file_information *out, struct file_error *error) {
    return information(native_file(file), out, error);
}

bool file_read_from(int32_t file, struct u8_list *out, struct file_error *error) {
    HANDLE handle = native_file(file);
    *out = (struct u8_list){};
    for (;;) {
        if (out->count > UINT32_MAX - 4096)
            return windows_fail(ERROR_FILE_TOO_LARGE, error);
        if (out->room - out->count < 4096)
            list_grow((void **)&out->at, &out->room, out->count, 4096, 1);
        DWORD n;
        if (!ReadFile(handle, out->at + out->count, out->room - out->count, &n, nullptr)) {
            DWORD code = GetLastError();
            return code == ERROR_BROKEN_PIPE || code == ERROR_HANDLE_EOF || windows_fail(code, error);
        }
        if (!n)
            return true;
        out->count += n;
    }
}

bool file_write_to(int32_t file, struct slice text, struct file_error *error) {
    HANDLE handle = native_file(file);
    uint32_t done = 0;
    while (done < text.length) {
        DWORD n;
        if (!WriteFile(handle, text.at + done, text.length - done, &n, nullptr))
            return windows_fail(GetLastError(), error);
        if (!n)
            return fail_text(FILE_OTHER, TEXT("failed to write whole buffer"), error);
        done += n;
    }
    return true;
}

bool file_synchronize(int32_t file, struct file_error *error) {
    return FlushFileBuffers(native_file(file)) || windows_fail(GetLastError(), error);
}

bool file_try_lock(int32_t file, struct file_error *error) {
    OVERLAPPED region = {};
    return LockFileEx(native_file(file), LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, MAXDWORD,
                      MAXDWORD, &region)
           || windows_fail(GetLastError(), error);
}

void file_unlock(int32_t file) {
    OVERLAPPED region = {};
    UnlockFileEx(native_file(file), 0, MAXDWORD, MAXDWORD, &region);
}

bool file_read(struct slice path, struct u8_list *out, struct file_error *error) {
    int32_t fd;
    *out = (struct u8_list){};
    TRY(file_open(path, (struct file_options){.read = true}, &fd, error));
    bool ok = file_read_from(fd, out, error);
    file_close(fd);
    return ok;
}

bool text_is_utf8(struct slice bytes) {
    return valid_utf8(bytes.at, bytes.length);
}

bool file_read_text(struct slice path, struct slice *out, struct file_error *error) {
    struct u8_list bytes;
    TRY(file_read(path, &bytes, error));
    struct slice text = text_of_bytes(bytes);
    if (!text_is_utf8(text))
        return fail_text(FILE_INVALID_DATA, TEXT("stream did not contain valid UTF-8"), error);
    *out = text;
    return true;
}

bool file_write_text(struct slice path, struct slice text, struct file_error *error) {
    int32_t fd;
    struct file_options options = {.write = true, .create = true, .truncate = true};
    TRY(file_open(path, options, &fd, error));
    bool ok = file_write_to(fd, text, error);
    file_close(fd);
    return ok;
}

bool file_write(struct slice path, struct u8_list bytes, struct file_error *error) {
    return file_write_text(path, text_of_bytes(bytes), error);
}

bool file_copy(struct slice from, struct slice to, struct file_error *error) {
    wchar_t *source, *target;
    TRY(wide_path(from, &source, error));
    TRY(wide_path(to, &target, error));
    return CopyFileW(source, target, FALSE) || windows_fail(GetLastError(), error);
}

bool file_rename(struct slice from, struct slice to, struct file_error *error) {
    wchar_t *source, *target;
    TRY(wide_path(from, &source, error));
    TRY(wide_path(to, &target, error));
    if (MoveFileExW(source, target, MOVEFILE_REPLACE_EXISTING))
        return true;
    DWORD code = GetLastError();
    if (code == ERROR_ACCESS_DENIED) {
        HANDLE file = CreateFileW(source, DELETE, share_all, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            DWORD bytes = (DWORD)(wcslen(target) * sizeof *target);
            DWORD size = sizeof(FILE_RENAME_INFO) + bytes;
            FILE_RENAME_INFO *info = allocate(size);
            info->Flags = FILE_RENAME_FLAG_REPLACE_IF_EXISTS | FILE_RENAME_FLAG_POSIX_SEMANTICS;
            info->FileNameLength = bytes;
            memcpy(info->FileName, target, bytes);
            bool ok = SetFileInformationByHandle(file, FileRenameInfoEx, info, size);
            DWORD failure = GetLastError();
            CloseHandle(file);
            if (ok)
                return true;
            if (failure == ERROR_DIR_NOT_EMPTY)
                code = failure;
        }
    }
    return windows_fail(code, error);
}

static bool posix_delete(HANDLE file) {
    FILE_DISPOSITION_INFO_EX info = {.Flags = FILE_DISPOSITION_FLAG_DELETE
                                              | FILE_DISPOSITION_FLAG_POSIX_SEMANTICS
                                              | FILE_DISPOSITION_FLAG_IGNORE_READONLY_ATTRIBUTE};
    return SetFileInformationByHandle(file, FileDispositionInfoEx, &info, sizeof info);
}

bool file_remove(struct slice path, struct file_error *error) {
    wchar_t *name;
    TRY(wide_path(path, &name, error));
    if (DeleteFileW(name))
        return true;
    DWORD code = GetLastError();
    if (code == ERROR_ACCESS_DENIED) {
        HANDLE file = CreateFileW(name, DELETE, share_all, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            bool ok = posix_delete(file);
            CloseHandle(file);
            if (ok)
                return true;
        }
    }
    return windows_fail(code, error);
}

bool file_link(struct slice target, struct slice path, struct file_error *error) {
    wchar_t *original, *name;
    TRY(windows_wide(target, &original, error));
    TRY(wide_path(path, &name, error));
    if (CreateSymbolicLinkW(name, original, SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
        return true;
    if (GetLastError() == ERROR_INVALID_PARAMETER && CreateSymbolicLinkW(name, original, 0))
        return true;
    return windows_fail(GetLastError(), error);
}

bool file_hard_link(struct slice target, struct slice path, struct file_error *error) {
    wchar_t *original, *name;
    TRY(wide_path(target, &original, error));
    TRY(wide_path(path, &name, error));
    return CreateHardLinkW(name, original, nullptr) || windows_fail(GetLastError(), error);
}

// Both junction and symbolic link buffers place the substitute name and its byte length first.
// The offset is relative to the names, which follow an additional flags word for symbolic links.
struct link_header {
    DWORD tag;
    WORD length, reserved;
    WORD offset, bytes, print_offset, print_bytes;
};

static bool link_target(const uint8_t *data, DWORD size, struct slice *out, struct file_error *error) {
    struct link_header header;
    if (size < sizeof header)
        return windows_fail(ERROR_INVALID_REPARSE_DATA, error);
    memcpy(&header, data, sizeof header);
    if (header.tag != IO_REPARSE_TAG_SYMLINK && header.tag != IO_REPARSE_TAG_MOUNT_POINT)
        return fail_text(FILE_OTHER, TEXT("Unsupported reparse point type"), error);
    DWORD begin = sizeof header;
    bool relative = false;
    if (header.tag == IO_REPARSE_TAG_SYMLINK) {
        if (size < begin + sizeof(DWORD))
            return windows_fail(ERROR_INVALID_REPARSE_DATA, error);
        relative = data[begin] & 1;
        begin += sizeof(DWORD);
    }
    begin += header.offset;
    if ((begin | header.bytes) & 1 || begin + header.bytes > size
        || begin + header.bytes > 8u + header.length)
        return windows_fail(ERROR_INVALID_REPARSE_DATA, error);
    size_t count = header.bytes / sizeof(wchar_t);
    wchar_t *name = allocate((count + 1) * sizeof *name);
    memcpy(name, data + begin, header.bytes);
    if (!relative && !wcsncmp(name, L"\\??\\", 4)) {
        name[1] = L'\\';
        // Drop the verbatim prefix only when the ordinary path resolves to exactly the same name.
        if (count < MAX_PATH) {
            bool unc = !wcsncmp(name + 4, L"UNC\\", 4);
            if (unc || (count >= 7 && name[5] == L':' && name[6] == L'\\')) {
                size_t skip = unc ? 6 : 4;
                if (unc)
                    name[6] = L'\\';
                wchar_t full[MAX_PATH];
                DWORD n = GetFullPathNameW(name + skip, MAX_PATH, full, nullptr);
                if (!n)
                    return windows_fail(GetLastError(), error);
                if (n == count - skip && !wmemcmp(full, name + skip, n))
                    return windows_utf8(full, n, out, error);
                if (unc)
                    name[6] = L'C';
            }
        }
    }
    return windows_utf8(name, count, out, error);
}

bool file_read_link(struct slice path, struct slice *out, struct file_error *error) {
    wchar_t *name;
    TRY(wide_path(path, &name, error));
    HANDLE file = open_metadata(name, false);
    if (file == INVALID_HANDLE_VALUE)
        return windows_fail(GetLastError(), error);
    alignas(8) uint8_t data[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
    DWORD bytes;
    if (!DeviceIoControl(file, FSCTL_GET_REPARSE_POINT, nullptr, 0, data, sizeof data, &bytes, nullptr))
        return fail_handle(file, GetLastError(), error);
    CloseHandle(file);
    return link_target(data, bytes, out, error);
}

bool directory_entries(struct slice path, struct directory_entry_list *out, struct file_error *error) {
    *out = (struct directory_entry_list){};
    if (!path.length)
        return windows_fail(ERROR_PATH_NOT_FOUND, error);
    wchar_t *pattern;
    TRY(wide_path(path_join(path, TEXT("*")), &pattern, error));
    WIN32_FIND_DATAW row;
    HANDLE search = FindFirstFileExW(pattern, FindExInfoBasic, &row, FindExSearchNameMatch, nullptr, 0);
    if (search == INVALID_HANDLE_VALUE) {
        DWORD code = GetLastError();
        return code == ERROR_FILE_NOT_FOUND || windows_fail(code, error);
    }
    do {
        if (!wcscmp(row.cFileName, L".") || !wcscmp(row.cFileName, L".."))
            continue;
        struct slice name;
        if (!windows_utf8(row.cFileName, wcslen(row.cFileName), &name, error)) {
            FindClose(search);
            return false;
        }
        PUSH(out, (struct directory_entry){.path = path_join(path, name),
                                           .name = name,
                                           .kind = file_kind_of(row.dwFileAttributes, row.dwReserved0)});
    } while (FindNextFileW(search, &row));
    DWORD code = GetLastError();
    FindClose(search);
    return code == ERROR_NO_MORE_FILES || windows_fail(code, error);
}

bool directory_make(struct slice path, struct file_error *error) {
    wchar_t *name;
    TRY(wide_path(path, &name, error));
    return CreateDirectoryW(name, nullptr) || windows_fail(GetLastError(), error);
}

static bool make_or_exists(struct slice path, struct file_error *error) {
    return directory_make(path, error) || path_is_directory(path);
}

bool directory_make_all(struct slice path, struct file_error *error) {
    if (!path.length)
        return true;
    struct slice_list ancestors = path_ancestors(path);
    struct file_error failure;
    uint32_t missing = 0;
    while (missing < ancestors.count) {
        struct slice parent = ancestors.at[missing];
        if (make_or_exists(parent, &failure))
            break;
        if (failure.kind != FILE_NOT_FOUND || missing + 1 == ancestors.count
            || !ancestors.at[missing + 1].length)
            return fail_text(failure.kind, failure.text, error);
        missing++;
    }
    while (missing)
        TRY(make_or_exists(ancestors.at[--missing], &failure)
            || fail_text(failure.kind, failure.text, error));
    return true;
}

bool directory_remove(struct slice path, struct file_error *error) {
    wchar_t *name;
    TRY(wide_path(path, &name, error));
    return RemoveDirectoryW(name) || windows_fail(GetLastError(), error);
}

// Remove children through their parent handle. Joining a child name to the original path would allow
// a renamed directory or junction to redirect deletion outside the tree.
static DWORD open_child(HANDLE parent, FILE_ID_BOTH_DIR_INFO *entry, bool descend, HANDLE *out) {
    if (!entry->FileNameLength || entry->FileNameLength > USHRT_MAX
        || entry->FileNameLength % sizeof(wchar_t))
        return ERROR_INVALID_NAME;
    USHORT bytes = (USHORT)entry->FileNameLength;
    UNICODE_STRING name = {.Length = bytes, .MaximumLength = bytes, .Buffer = entry->FileName};
    OBJECT_ATTRIBUTES object = {.Length = sizeof object,
                                .RootDirectory = parent,
                                .ObjectName = &name,
                                .Attributes = OBJ_DONT_REPARSE};
    DWORD access = DELETE | SYNCHRONIZE;
    if (descend)
        access |= FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES;
    DWORD options = FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT;
    IO_STATUS_BLOCK result;
    for (int attempt = 0;; attempt++) {
        HANDLE file;
        NTSTATUS status = NtOpenFile(&file, access, &object, &result, share_all, options);
        if (NT_SUCCESS(status)) {
            *out = file;
            return ERROR_SUCCESS;
        }
        // STATUS_DELETE_PENDING maps to access denied, but another remover already owns that entry.
        if ((DWORD)status == 0xc0000056)
            return ERROR_SUCCESS;
        DWORD code = RtlNtStatusToDosError(status);
        if (kind_of_code(code) == FILE_NOT_FOUND)
            return ERROR_SUCCESS;
        if (code == ERROR_INVALID_PARAMETER && object.Attributes) {
            object.Attributes = 0;
            continue;
        }
        if (code != ERROR_SHARING_VIOLATION || attempt >= 49)
            return code;
        SwitchToThread();
    }
}

static DWORD delete_handle(HANDLE file) {
    FILE_DISPOSITION_INFO info = {TRUE};
    for (int attempt = 0;; attempt++) {
        if (posix_delete(file) || SetFileInformationByHandle(file, FileDispositionInfo, &info, sizeof info))
            return ERROR_SUCCESS;
        DWORD code = GetLastError();
        if (code != ERROR_DIR_NOT_EMPTY || attempt >= 49)
            return code;
        SwitchToThread();
    }
}

static bool dot_entry(const FILE_ID_BOTH_DIR_INFO *entry) {
    return (entry->FileNameLength == sizeof(wchar_t) && entry->FileName[0] == '.')
           || (entry->FileNameLength == 2 * sizeof(wchar_t) && !wmemcmp(entry->FileName, L"..", 2));
}

// Returns one open directory, or null once there are no more children to remove. Recheck each
// directory on its handle because the entry could change between enumeration and open.
static DWORD remove_until_directory(HANDLE parent, HANDLE *next) {
    alignas(8) uint8_t buffer[16384];
    FILE_INFO_BY_HANDLE_CLASS query = FileIdBothDirectoryRestartInfo;
    while (GetFileInformationByHandleEx(parent, query, buffer, sizeof buffer)) {
        query = FileIdBothDirectoryInfo;
        FILE_ID_BOTH_DIR_INFO *entry = (void *)buffer;
        for (;;) {
            if (!dot_entry(entry)) {
                bool descend = (entry->FileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                               && !(entry->FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
                HANDLE child = nullptr;
                DWORD code = open_child(parent, entry, descend, &child);
                if (code)
                    return code;
                if (child) {
                    if (descend) {
                        *next = child;
                        return ERROR_SUCCESS;
                    }
                    code = delete_handle(child);
                    CloseHandle(child);
                    if (code)
                        return code;
                }
            }
            if (!entry->NextEntryOffset)
                break;
            entry = (void *)((uint8_t *)entry + entry->NextEntryOffset);
        }
    }
    DWORD code = GetLastError();
    return code == ERROR_NO_MORE_FILES ? ERROR_SUCCESS : code;
}

bool directory_remove_all(struct slice path, struct file_error *error) {
    wchar_t *name;
    TRY(wide_path(path, &name, error));
    DWORD access = DELETE | FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES;
    DWORD flags = FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT;
    HANDLE root = CreateFileW(name, access, share_all, nullptr, OPEN_EXISTING, flags, nullptr);
    if (root == INVALID_HANDLE_VALUE)
        return windows_fail(GetLastError(), error);
    struct {
        HANDLE *at;
        uint32_t count, room;
    } stack = {};
    PUSH(&stack, root);
    DWORD code = ERROR_SUCCESS;
    while (stack.count) {
        HANDLE file = *LAST(stack);
        FILE_ATTRIBUTE_TAG_INFO info;
        if (!GetFileInformationByHandleEx(file, FileAttributeTagInfo, &info, sizeof info)) {
            code = GetLastError();
            break;
        }
        enum file_kind kind = file_kind_of(info.FileAttributes, info.ReparseTag);
        if (kind == FILE_DIRECTORY) {
            HANDLE next = nullptr;
            code = remove_until_directory(file, &next);
            if (code)
                break;
            if (next) {
                PUSH(&stack, next);
                continue;
            }
        } else if (kind != FILE_LINK && stack.count == 1) {
            code = ERROR_DIRECTORY;
            break;
        }
        code = delete_handle(file);
        if (code)
            break;
        CloseHandle(file);
        stack.count--;
    }
    while (stack.count)
        CloseHandle(stack.at[--stack.count]);
    return !code || windows_fail(code, error);
}
#endif
