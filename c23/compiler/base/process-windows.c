// Windows implementation of the process operations in file.h.
#ifdef _WIN32
#include "windows-text.h"
#include "command.h"

struct slice_option environment(struct slice name) {
    wchar_t *key;
    struct slice value;
    if (!windows_wide(name, &key, nullptr))
        return (struct slice_option){};
    DWORD room = 256;
    for (;;) {
        wchar_t *buffer = allocate(room * sizeof *buffer);
        SetLastError(ERROR_SUCCESS);
        DWORD count = GetEnvironmentVariableW(key, buffer, room);
        if (!count && GetLastError() != ERROR_SUCCESS)
            return (struct slice_option){};
        if (count < room) {
            if (!windows_utf8(buffer, count, &value, nullptr))
                return (struct slice_option){};
            return (struct slice_option){true, value};
        }
        room = count;
    }
}

struct slice directory_temporary(void) {
    // Older Windows releases only export GetTempPathW.
    typedef DWORD(WINAPI * temp_path)(DWORD, LPWSTR);
    temp_path get = (temp_path)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetTempPath2W");
    if (!get)
        get = GetTempPathW;
    wchar_t path[MAX_PATH + 2];
    DWORD count = get(MAX_PATH + 2, path);
    struct slice result;
    if (!count || count >= MAX_PATH + 2 || !windows_utf8(path, count, &result, nullptr))
        panic(TEXT("cannot find the temporary directory"));
    return result;
}

bool directory_current(struct slice *out, struct file_error *error) {
    DWORD room = MAX_PATH;
    for (;;) {
        wchar_t *path = allocate(room * sizeof *path);
        DWORD count = GetCurrentDirectoryW(room, path);
        if (!count)
            return windows_fail(GetLastError(), error);
        if (count < room)
            return windows_utf8(path, count, out, error);
        room = count;
    }
}

bool program_path(struct slice *out, struct file_error *error) {
    for (DWORD room = MAX_PATH;; room *= 2) {
        wchar_t *path = allocate(room * sizeof *path);
        DWORD count = GetModuleFileNameW(nullptr, path, room);
        if (!count)
            return windows_fail(GetLastError(), error);
        if (count < room)
            return windows_utf8(path, count, out, error);
    }
}

uint32_t process_id(void) {
    return GetCurrentProcessId();
}

int64_t clock_now(void) {
    FILETIME now;
    GetSystemTimePreciseAsFileTime(&now);
    // FILETIME counts 100 ns intervals since 1601.
    uint64_t ticks = ((uint64_t)now.dwHighDateTime << 32) | now.dwLowDateTime;
    return (int64_t)(ticks - UINT64_C(116444736000000000)) * 100;
}

int64_t clock_monotonic(void) {
    LARGE_INTEGER ticks, frequency;
    QueryPerformanceCounter(&ticks);
    QueryPerformanceFrequency(&frequency);
    return (int64_t)((__int128)ticks.QuadPart * 1000000000 / frequency.QuadPart);
}

void pause_for(int64_t nanoseconds) {
    if (nanoseconds <= 0)
        return;
    HANDLE timer = CreateWaitableTimerW(nullptr, TRUE, nullptr);
    if (timer) {
        LARGE_INTEGER due = {.QuadPart = -1 - (nanoseconds - 1) / 100};
        bool elapsed = SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)
                       && WaitForSingleObject(timer, INFINITE) == WAIT_OBJECT_0;
        CloseHandle(timer);
        if (elapsed)
            return;
    }
    int64_t ms = (nanoseconds - 1) / 1000000 + 1;
    while (ms > 0) {
        DWORD part = ms >= INFINITE ? INFINITE - 1 : (DWORD)ms;
        Sleep(part);
        ms -= part;
    }
}

uint64_t random_u64(void) {
    uint64_t value;
    struct file_error error;
    if (!random_fill(&value, sizeof value, &error))
        panic(error.text);
    return value;
}

// The console delivers UTF-16. Keep surrogate pairs together across reads.
static bool read_console(HANDLE input, bool line, struct slice *out, struct file_error *error) {
    ARRAY(wchar_t) text = {};
    CONSOLE_READCONSOLE_CONTROL control = {.nLength = sizeof control, .dwCtrlWakeupMask = 1u << 26};
    for (;;) {
        DWORD room = line ? 1 : 4096;
        if (text.count > UINT32_MAX - room)
            return windows_fail(ERROR_FILE_TOO_LARGE, error);
        if (text.count + room > text.room)
            array_reserve_bytes((void **)&text.at, &text.room, text.count + room, sizeof *text.at);
        DWORD count;
        SetLastError(ERROR_SUCCESS);
        if (!ReadConsoleW(input, text.at + text.count, room, &count, &control))
            return windows_fail(GetLastError(), error);
        if (count == 0 && GetLastError() == ERROR_OPERATION_ABORTED)
            continue;
        if (!count)
            break;
        text.count += count;
        if (text.at[text.count - 1] == 26) {
            text.count--;
            break;
        }
        if (line && text.at[text.count - 1] == '\n')
            break;
    }
    return windows_utf8(text.at, text.count, out, error);
}

static bool read_input(bool line, struct slice *out, struct file_error *error) {
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    if (!input) {
        *out = (struct slice){};
        return true;
    }
    DWORD mode;
    if (GetConsoleMode(input, &mode))
        return read_console(input, line, out, error);
    struct builder bytes = {};
    for (;;) {
        char buffer[8192];
        DWORD count;
        if (!ReadFile(input, buffer, line ? 1 : sizeof buffer, &count, nullptr)) {
            DWORD code = GetLastError();
            if (code == ERROR_BROKEN_PIPE || code == ERROR_HANDLE_EOF)
                break;
            return windows_fail(code, error);
        }
        if (!count)
            break;
        if (count >= UINT32_MAX - bytes.length)
            return windows_fail(ERROR_FILE_TOO_LARGE, error);
        put(&bytes, (struct slice){buffer, count});
        if (line && buffer[count - 1] == '\n')
            break;
    }
    *out = built(&bytes);
    return true;
}

bool input_read_all(struct slice *out, struct file_error *error) {
    return read_input(false, out, error);
}

bool input_read_line(struct slice *out, struct file_error *error) {
    return read_input(true, out, error);
}

// Resolve the application separately from the command line. Like Command, only search the working
// directory when a path in PATH names it.
static bool program_exists(struct slice path) {
    wchar_t *wide;
    return windows_wide(path, &wide, nullptr) && GetFileAttributesW(wide) != INVALID_FILE_ATTRIBUTES;
}

static struct slice system_directory(bool windows) {
    wchar_t buffer[MAX_PATH + 1];
    UINT count =
        windows ? GetWindowsDirectoryW(buffer, MAX_PATH + 1) : GetSystemDirectoryW(buffer, MAX_PATH + 1);
    struct slice path = {};
    if (count && count <= MAX_PATH)
        windows_utf8(buffer, count, &path, nullptr);
    return path;
}

static bool search_in(struct slice directory, struct slice name, struct slice *out) {
    if (!directory.length)
        return false;
    *out = path_join(directory, name);
    return program_exists(*out);
}

static bool resolve_program(struct slice name, struct slice *out, struct file_error *error) {
    if (!name.length || slice_ends(name, TEXT("\\")) || slice_ends(name, TEXT("/"))
        || slice_contains(name, TEXT("\"")) || memchr(name.at, 0, name.length))
        return windows_fail(ERROR_INVALID_PARAMETER, error);
    if (slice_contains(name, TEXT("/")) || slice_contains(name, TEXT("\\"))
        || slice_contains(name, TEXT(":"))) {
        if (!slice_ends(slice_ascii_lower(name), TEXT(".exe"))) {
            *out = format("{}.exe", name);
            if (program_exists(*out))
                return true;
        }
        *out = name;
        return true;
    }
    if (!slice_contains(name, TEXT(".")))
        name = format("{}.exe", name);
    struct slice exe;
    if (program_path(&exe, nullptr) && search_in(path_parent(exe).value, name, out))
        return true;
    if (search_in(system_directory(false), name, out) || search_in(system_directory(true), name, out))
        return true;
    struct slice path = environment(TEXT("PATH")).value;
    struct builder directory = {};
    bool quoted = false;
    for (uint32_t i = 0; i <= path.length; i++) {
        if (i == path.length || (path.at[i] == ';' && !quoted)) {
            if (search_in(built(&directory), name, out))
                return true;
            directory.length = 0;
        } else if (path.at[i] == '"') {
            quoted = !quoted;
        } else {
            put_byte(&directory, path.at[i]);
        }
    }
    if (error)
        *error = file_error_of(FILE_NOT_FOUND, TEXT("program not found"));
    return false;
}

static bool needs_quotes(struct slice word, bool batch) {
    if (!word.length || (batch && slice_ends(word, TEXT("\\"))))
        return true;
    for (uint32_t i = 0; i < word.length; i++) {
        unsigned char c = word.at[i];
        if (c == ' ' || c == '\t')
            return true;
        if (batch && c < 128
            && !(is_digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                 || strchr("#$*+-./:?@\\_", c)))
            return true;
    }
    return false;
}

static void command_byte(struct builder *line, char c, bool batch) {
    // An empty substring separates literal percent signs so cmd cannot expand a variable.
    if (batch && c == '%')
        put_text(line, "%%cd:~,");
    put_byte(line, c);
}

// The CRT halves runs of backslashes before a quote. Escape embedded quotes for the parser
// that reads them first, either the CRT or the command interpreter.
static void argument(struct builder *line, struct slice word, bool batch) {
    bool quote = needs_quotes(word, batch);
    if (quote)
        put_byte(line, '"');
    uint32_t slashes = 0;
    for (uint32_t i = 0; i < word.length; i++) {
        char c = word.at[i];
        if (c == '"') {
            put_bytes(line, '\\', slashes);
            put_byte(line, batch ? '"' : '\\');
        }
        command_byte(line, c, batch);
        slashes = c == '\\' ? slashes + 1 : 0;
    }
    if (quote) {
        put_bytes(line, '\\', slashes);
        put_byte(line, '"');
    }
}

// A trailing period or space can disappear in a Win32 path. Choose the argument parser using
// the name that the system will open.
static bool full_program_path(struct slice *program, struct file_error *error) {
    if (slice_starts(*program, TEXT("\\\\?\\")))
        return true;
    wchar_t *path;
    TRY(windows_wide(*program, &path, error));
    DWORD room = MAX_PATH;
    for (;;) {
        wchar_t *full = allocate(room * sizeof *full);
        DWORD count = GetFullPathNameW(path, room, full, nullptr);
        if (!count)
            return windows_fail(GetLastError(), error);
        if (count < room)
            return windows_utf8(full, count, program, error);
        room = count;
    }
}

static bool command_line(struct slice_list words, wchar_t **application, wchar_t **line,
                         struct file_error *error) {
    if (!words.count)
        return windows_fail(ERROR_FILE_NOT_FOUND, error);
    struct slice program;
    TRY(resolve_program(words.at[0], &program, error));
    TRY(full_program_path(&program, error));
    struct slice lower = slice_ascii_lower(program);
    bool batch = slice_ends(lower, TEXT(".bat")) || slice_ends(lower, TEXT(".cmd"));
    struct builder command = {};
    if (batch) {
        struct slice system = system_directory(false);
        if (!system.length || slice_contains(program, TEXT("\"")) || slice_contains(program, TEXT("\n"))
            || slice_contains(program, TEXT("\r")))
            return windows_fail(ERROR_INVALID_PARAMETER, error);
        put_text(&command, "cmd.exe /e:ON /v:OFF /d /c \"");
        put_byte(&command, '"');
        for (uint32_t i = 0; i < program.length; i++)
            command_byte(&command, program.at[i], true);
        put_byte(&command, '"');
        program = path_join(system, TEXT("cmd.exe"));
    } else {
        put_byte(&command, '"');
        put(&command, words.at[0]);
        put_byte(&command, '"');
    }
    for (uint32_t i = 1; i < words.count; i++) {
        struct slice word = words.at[i];
        if (batch && (slice_contains(word, TEXT("\r")) || slice_contains(word, TEXT("\n"))))
            return windows_fail(ERROR_INVALID_PARAMETER, error);
        // A Windows command line holds at most 32767 UTF-16 units including its terminator.
        if (word.length > 3 * 32767 || command.length > 3 * 32767)
            return windows_fail(ERROR_FILENAME_EXCED_RANGE, error);
        put_byte(&command, ' ');
        argument(&command, word, batch);
    }
    if (batch)
        put_byte(&command, '"');
    TRY(windows_wide(program, application, error));
    return windows_wide(built(&command), line, error);
}

struct stream {
    HANDLE child, parent, reader;
    struct u8_list bytes;
    DWORD failure;
};

static void close_stream(HANDLE *handle) {
    if (*handle && *handle != INVALID_HANDLE_VALUE)
        CloseHandle(*handle);
    *handle = nullptr;
}

// Read both output pipes while the calling thread supplies stdin. Each reader owns its buffer
// until the caller joins it, then the caller copies the bytes into its own arena.
static DWORD WINAPI capture(void *raw) {
    struct stream *stream = raw;
    struct u8_list *bytes = &stream->bytes;
    for (;;) {
        uint8_t chunk[16384];
        DWORD count;
        if (!ReadFile(stream->parent, chunk, sizeof chunk, &count, nullptr)) {
            DWORD code = GetLastError();
            if (code != ERROR_BROKEN_PIPE && code != ERROR_HANDLE_EOF)
                stream->failure = code;
            break;
        }
        if (!count)
            break;
        if (count > UINT32_MAX - bytes->count) {
            stream->failure = ERROR_FILE_TOO_LARGE;
            break;
        }
        array_reserve(bytes, bytes->count + count);
        memcpy(bytes->at + bytes->count, chunk, count);
        bytes->count += count;
    }
    close_stream(&stream->parent);
    return 0;
}

static bool open_stream(struct stream *stream, DWORD id, enum process_stream mode) {
    bool input = id == STD_INPUT_HANDLE;
    if (mode == PROCESS_SHARED) {
        HANDLE shared = GetStdHandle(id);
        if (shared && shared != INVALID_HANDLE_VALUE)
            return DuplicateHandle(GetCurrentProcess(), shared, GetCurrentProcess(), &stream->child, 0, TRUE,
                                   DUPLICATE_SAME_ACCESS);
        mode = PROCESS_DISCARDED;
    }
    if (mode == PROCESS_DISCARDED) {
        SECURITY_ATTRIBUTES inherit = {.nLength = sizeof inherit, .bInheritHandle = TRUE};
        stream->child = CreateFileW(L"NUL", input ? GENERIC_READ : GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);
        return stream->child != INVALID_HANDLE_VALUE;
    }
    HANDLE read, write;
    if (!CreatePipe(&read, &write, nullptr, 0))
        return false;
    stream->child = input ? read : write;
    stream->parent = input ? write : read;
    if (!SetHandleInformation(stream->child, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT))
        return false;
    if (!input) {
        stream->reader = CreateThread(nullptr, 0, capture, stream, 0, nullptr);
        if (!stream->reader)
            return false;
    }
    return true;
}

// Only the three selected handles may enter the child, even when another session is starting
// a process at the same time. Inheriting an unrelated writer would keep that pipe open.
static DWORD start_process(wchar_t *program, wchar_t *line, wchar_t *directory, struct stream streams[3],
                           PROCESS_INFORMATION *child) {
    HANDLE handles[] = {streams[0].child, streams[1].child, streams[2].child};
    STARTUPINFOEXW start = {.StartupInfo = {.cb = sizeof start,
                                            .dwFlags = STARTF_USESTDHANDLES,
                                            .hStdInput = handles[0],
                                            .hStdOutput = handles[1],
                                            .hStdError = handles[2]}};
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    if (!size)
        return GetLastError();
    start.lpAttributeList = allocate(size);
    if (!InitializeProcThreadAttributeList(start.lpAttributeList, 1, 0, &size))
        return GetLastError();
    DWORD result = ERROR_SUCCESS;
    if (!UpdateProcThreadAttribute(start.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles,
                                   sizeof handles, nullptr, nullptr)
        || !CreateProcessW(program, line, nullptr, nullptr, TRUE,
                           EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT, nullptr, directory,
                           &start.StartupInfo, child))
        result = GetLastError();
    DeleteProcThreadAttributeList(start.lpAttributeList);
    return result;
}

static DWORD send_input(HANDLE pipe, struct slice bytes) {
    while (bytes.length) {
        DWORD count;
        if (!WriteFile(pipe, bytes.at, min_u32(bytes.length, 65536), &count, nullptr)) {
            DWORD code = GetLastError();
            // The child may finish without consuming all its input.
            return code == ERROR_BROKEN_PIPE || code == ERROR_NO_DATA ? ERROR_SUCCESS : code;
        }
        if (!count)
            return ERROR_WRITE_FAULT;
        bytes = slice_from(bytes, count);
    }
    return ERROR_SUCCESS;
}

static void wait_for(HANDLE handle) {
    if (WaitForSingleObject(handle, INFINITE) != WAIT_OBJECT_0)
        panic(TEXT("cannot wait on the process or its output reader"));
}

bool process_run(const struct process *process, struct process_result *out, struct file_error *error) {
    *out = (struct process_result){};
    wchar_t *program, *line, *directory = nullptr;
    TRY(command_line(process->words, &program, &line, error));
    if (process->directory.length)
        TRY(windows_wide(process->directory, &directory, error));

    struct stream streams[3] = {};
    PROCESS_INFORMATION child = {};
    DWORD failure;
    if (!open_stream(&streams[0], STD_INPUT_HANDLE, process->input.some ? PROCESS_CAPTURED : PROCESS_SHARED)
        || !open_stream(&streams[1], STD_OUTPUT_HANDLE, process->output)
        || !open_stream(&streams[2], STD_ERROR_HANDLE, process->errors))
        failure = GetLastError();
    else
        failure = start_process(program, line, directory, streams, &child);

    for (int i = 0; i < 3; i++)
        close_stream(&streams[i].child);
    close_stream(&child.hThread);
    if (!failure && process->input.some)
        failure = send_input(streams[0].parent, process->input.value);
    close_stream(&streams[0].parent);

    if (child.hProcess) {
        wait_for(child.hProcess);
        DWORD code;
        if (!GetExitCodeProcess(child.hProcess, &code)) {
            if (!failure)
                failure = GetLastError();
        } else {
            out->code = (int32_t)code;
        }
        close_stream(&child.hProcess);
    }
    for (int i = 1; i <= 2; i++) {
        struct stream *stream = &streams[i];
        if (stream->reader) {
            wait_for(stream->reader);
            close_stream(&stream->reader);
        }
        close_stream(&stream->parent);
        if (!failure)
            failure = stream->failure;
    }
    if (!failure) {
        out->output = slice_copy(text_of_bytes(streams[1].bytes));
        out->errors = slice_copy(text_of_bytes(streams[2].bytes));
    }
    for (int i = 1; i <= 2; i++)
        array_free(&streams[i].bytes);
    return !failure || windows_fail(failure, error);
}
#endif
