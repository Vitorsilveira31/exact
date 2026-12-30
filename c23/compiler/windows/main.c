// host/windows/src/main.rs
#ifdef _WIN32
#include "../base/windows-text.h"
#include "display.h"

static bool launch(int argc, wchar_t **argv, struct slice *error) {
    bool check = argc > 1 && wcscmp(argv[1], L"--check") == 0;
    if (argc != 3 && (argc != 2 || check)) {
        *error = TEXT("usage: exact-windows <app.plan> [url] or --check <app.plan>");
        return false;
    }
    const wchar_t *name = argv[check ? 2 : 1];
    struct slice path, url = TEXT("/");
    struct file_error why;
    if (!windows_utf8(name, wcslen(name), &path, &why)) {
        *error = why.text;
        return false;
    }
    if (!check && argc == 3 && !windows_utf8(argv[2], wcslen(argv[2]), &url, &why)) {
        *error = TEXT("expected a Unicode URL");
        return false;
    }
    struct u8_list bytes;
    if (!file_read(path, &bytes, &why)) {
        *error = format("cannot read {:?}: {}", path, why.text);
        return false;
    }
    struct windows_program *program;
    if (!windows_decode(bytes, url, &program, error) || (!check && !windows_run(program, error))) {
        *error = format("{:?}: {}", path, *error);
        return false;
    }
    return true;
}

int wmain(int argc, wchar_t **argv) {
    struct arena *arena = arena_begin();
    struct slice error = {};
    bool ok = launch(argc, argv, &error);
    if (!ok) {
        print_error(error);
        print_error(TEXT("\n"));
    }
    arena_end(arena);
    return ok ? 0 : 1;
}
#endif
