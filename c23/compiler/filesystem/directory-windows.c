// filesystem/src/directory_windows.rs. The only absolute open is the drive root. Each subsequent
// lookup names one child of an open directory, even when a directory has moved.
#ifdef _WIN32
#include "directory.h"
// The compiler's style, maps and lowering tables use these Win32 type names.
#undef SIZE
#undef POINTS
#define SHORT WIN32_SHORT
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../base/windows-text.h"
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <winternl.h>
#undef SHORT

enum {
    share_all = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
    directory_access = FILE_LIST_DIRECTORY | FILE_TRAVERSE,
};

static bool refuse(struct slice text, struct file_error *error) {
    if (error)
        *error = file_error_other(text);
    return false;
}

static bool device_name(struct slice leaf) {
    uint32_t dot = slice_find(leaf, TEXT("."), 0);
    struct slice base = dot == NONE ? leaf : slice_to(leaf, dot);
    if (base.length < 3 || base.length > 6)
        return false;
    base = slice_ascii_upper(base);
    if (slice_in(base, "CON", "PRN", "AUX", "NUL", "CLOCK$"))
        return true;
    if (!slice_starts(base, TEXT("COM")) && !slice_starts(base, TEXT("LPT")))
        return false;
    return slice_in(slice_from(base, 3), "1", "2", "3", "4", "5", "6", "7", "8", "9", "¹", "²", "³");
}

static bool check_leaf(struct slice leaf, struct file_error *error) {
    if (!leaf.length || slice_ends(leaf, TEXT(".")) || slice_ends(leaf, TEXT(" ")) || device_name(leaf))
        return refuse(TEXT("not a relative filesystem name"), error);
    for (uint32_t i = 0; i < leaf.length; i++) {
        unsigned char c = leaf.at[i];
        if (c < ' ' || strchr("/\\:*?\"<>|", c))
            return refuse(TEXT("not a relative filesystem name"), error);
    }
    return true;
}

static bool validate(HANDLE file, bool directory, struct file_error *error) {
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(file, &info))
        return windows_fail(GetLastError(), error);
    if (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
        return refuse(
            TEXT("static app files cannot be symlinks or reparse points; root must be a real directory"),
            error);
    if (directory && !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        return refuse(TEXT("expected a directory handle"), error);
    if (!directory
        && ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || GetFileType(file) != FILE_TYPE_DISK))
        return refuse(TEXT("static app files must be regular files"), error);
    return true;
}

// A null leaf reopens the same object for a fresh enumeration cursor. An empty user name is invalid.
static bool open_at(const struct directory *parent, const struct slice *leaf, DWORD access, bool create,
                    bool directory, HANDLE *out, struct file_error *error) {
    wchar_t empty[] = L"";
    wchar_t *wide = empty;
    if (leaf) {
        TRY(check_leaf(*leaf, error));
        TRY(windows_wide(*leaf, &wide, error));
    }
    size_t count = wcslen(wide);
    if (count > 255)
        return refuse(TEXT("filesystem name too long"), error);
    USHORT bytes = (USHORT)(count * sizeof *wide);
    UNICODE_STRING name = {.Length = bytes, .MaximumLength = bytes, .Buffer = wide};
    OBJECT_ATTRIBUTES object = {.Length = sizeof object,
                                .RootDirectory = (HANDLE)_get_osfhandle(parent->value),
                                .ObjectName = &name,
                                .Attributes = OBJ_CASE_INSENSITIVE};
    IO_STATUS_BLOCK result;
    DWORD flags = FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT;
    if (directory)
        flags |= FILE_DIRECTORY_FILE;
    HANDLE file;
    NTSTATUS status =
        NtCreateFile(&file, access | FILE_READ_ATTRIBUTES | SYNCHRONIZE, &object, &result, nullptr,
                     FILE_ATTRIBUTE_NORMAL, share_all, create ? FILE_OPEN_IF : FILE_OPEN, flags, nullptr, 0);
    if (status < 0)
        return windows_fail(RtlNtStatusToDosError(status), error);
    if (!validate(file, directory, error)) {
        CloseHandle(file);
        return false;
    }
    *out = file;
    return true;
}

static bool take_directory(HANDLE handle, struct directory *out, struct file_error *error) {
    int fd = _open_osfhandle((intptr_t)handle, _O_BINARY | _O_NOINHERIT);
    if (fd < 0) {
        DWORD code = errno == EMFILE ? ERROR_TOO_MANY_OPEN_FILES : ERROR_INVALID_HANDLE;
        CloseHandle(handle);
        return windows_fail(code, error);
    }
    *out = (struct directory){fd};
    return true;
}

bool directory_child(const struct directory *self, struct slice leaf, bool create, struct directory *out,
                     struct file_error *error) {
    HANDLE handle;
    TRY(open_at(self, &leaf, directory_access, create, true, &handle, error));
    return take_directory(handle, out, error);
}

bool directory_root(struct slice path, bool create, struct directory *out, struct file_error *error) {
    struct path_component_list parts = path_components(path);
    if (!parts.count || parts.at[0].kind != PATH_PREFIX)
        return refuse(TEXT("root must be absolute"), error);
    struct slice drive = parts.at[0].text;
    if (slice_starts(drive, TEXT("\\\\?\\")))
        drive = slice_from(drive, 4);
    if (drive.length != 2 || !is_ascii_letter(drive.at[0]) || drive.at[1] != ':')
        return refuse(TEXT("root requires an absolute local drive path"), error);
    if (parts.count < 2 || parts.at[1].kind != PATH_ROOT)
        return refuse(TEXT("root must be absolute"), error);

    wchar_t root[] = {(wchar_t)ascii_upper(drive.at[0]), L':', L'\\', 0};
    HANDLE handle =
        CreateFileW(root, directory_access | FILE_READ_ATTRIBUTES | SYNCHRONIZE, share_all, nullptr,
                    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return windows_fail(GetLastError(), error);
    if (!validate(handle, true, error)) {
        CloseHandle(handle);
        return false;
    }
    struct directory dir;
    TRY(take_directory(handle, &dir, error));
    for (uint32_t i = 2; i < parts.count; i++) {
        struct path_component part = parts.at[i];
        struct directory next;
        bool opened = part.kind == PATH_NORMAL ? directory_child(&dir, part.text, create, &next, error)
                                               : refuse(TEXT("invalid root component"), error);
        file_close(dir.value);
        if (!opened)
            return false;
        dir = next;
    }
    *out = dir;
    return true;
}

// Read one extra byte to distinguish a file exactly at the limit from an oversized file.
// The file may grow after it is opened, so its metadata cannot make this decision.
static bool read_bytes(HANDLE file, struct slice leaf, size_t max_bytes, struct u8_list *out,
                       struct file_error *error) {
    struct u8_list bytes = {};
    uint32_t limit = max_bytes >= UINT32_MAX ? UINT32_MAX : (uint32_t)max_bytes + 1;
    for (;;) {
        if (bytes.count == bytes.room) {
            if (bytes.room == limit)
                return windows_fail(ERROR_FILE_TOO_LARGE, error);
            uint32_t room = bytes.room > limit / 2 ? limit : min_u32(limit, max_u32(4096, bytes.room * 2));
            bytes.at = reallocate(bytes.at, bytes.room, room);
            bytes.room = room;
        }
        DWORD count;
        if (!ReadFile(file, bytes.at + bytes.count, bytes.room - bytes.count, &count, nullptr)) {
            DWORD code = GetLastError();
            if (code == ERROR_HANDLE_EOF)
                break;
            return windows_fail(code, error);
        }
        if (!count)
            break;
        bytes.count += count;
        if (bytes.count > max_bytes)
            return refuse(format("file `{}` exceeds {}-byte read limit", leaf, max_bytes), error);
    }
    *out = bytes;
    return true;
}

bool directory_read_bounded(const struct directory *self, struct slice leaf, size_t max_bytes,
                            struct u8_list *out, struct file_error *error) {
    HANDLE handle;
    TRY(open_at(self, &leaf, FILE_READ_DATA, false, false, &handle, error));
    bool ok = read_bytes(handle, leaf, max_bytes, out, error);
    CloseHandle(handle);
    return ok;
}

bool directory_read(const struct directory *self, struct slice leaf, struct u8_list *out,
                    struct file_error *error) {
    return directory_read_bounded(self, leaf, SIZE_MAX, out, error);
}

static bool list_names(HANDLE cursor, size_t limit, struct slice_list_bool_pair *out,
                       struct file_error *error) {
    alignas(8) uint8_t buffer[65536];
    FILE_INFO_BY_HANDLE_CLASS query = FileIdBothDirectoryRestartInfo;
    struct slice_list *names = &out->first;
    while (GetFileInformationByHandleEx(cursor, query, buffer, sizeof buffer)) {
        query = FileIdBothDirectoryInfo;
        size_t offset = 0;
        for (;;) {
            if (offset > sizeof buffer - sizeof(FILE_ID_BOTH_DIR_INFO))
                return refuse(TEXT("invalid directory entry"), error);
            const FILE_ID_BOTH_DIR_INFO *entry = (const void *)(buffer + offset);
            size_t header = offsetof(FILE_ID_BOTH_DIR_INFO, FileName);
            DWORD bytes = entry->FileNameLength;
            if (bytes % sizeof(wchar_t) || bytes > sizeof buffer - offset - header)
                return refuse(TEXT("invalid directory name"), error);
            size_t count = bytes / sizeof(wchar_t);
            struct slice leaf;
            if (!windows_utf8(entry->FileName, count, &leaf, nullptr))
                return refuse(TEXT("non-Unicode filename"), error);
            if (!slice_is(leaf, ".") && !slice_is(leaf, "..")) {
                TRY(check_leaf(leaf, error));
                if (count > 255)
                    return refuse(TEXT("filesystem name too long"), error);
                if (names->count >= limit) {
                    out->second = true;
                    return true;
                }
                PUSH(names, leaf);
            }
            DWORD next = entry->NextEntryOffset;
            if (!next)
                break;
            if (next < header + bytes || next % 8 || next > sizeof buffer - offset)
                return refuse(TEXT("invalid directory offset"), error);
            offset += next;
        }
    }
    DWORD code = GetLastError();
    return code == ERROR_NO_MORE_FILES || windows_fail(code, error);
}

bool directory_names_bounded(const struct directory *self, size_t limit, struct slice_list_bool_pair *out,
                             struct file_error *error) {
    HANDLE cursor;
    TRY(open_at(self, nullptr, FILE_LIST_DIRECTORY, false, true, &cursor, error));
    struct slice_list_bool_pair result = {};
    bool ok = list_names(cursor, limit, &result, error);
    CloseHandle(cursor);
    if (!ok)
        return false;
    SORT(&result.first, slice_order);
    *out = result;
    return true;
}

bool directory_names(const struct directory *self, struct slice_list *out, struct file_error *error) {
    struct slice_list_bool_pair result;
    TRY(directory_names_bounded(self, SIZE_MAX, &result, error));
    *out = result.first;
    return true;
}
#endif
