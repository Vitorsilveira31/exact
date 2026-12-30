// host/windows/src/win32.rs and win32/engine.rs. The UI thread only posts work.
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <ole2.h>
#include <stdatomic.h>
#undef TEXT
#include "display.h"
#include "../base/host.h"

enum { INITIAL_WIDTH = 640, INITIAL_HEIGHT = 480, QUEUE_SIZE = 256 };

struct window {
    HWND hwnd;
    const struct windows_program *program;
    struct windows_size initial;
    uint32_t dpi;
    HANDLE wake;
    atomic_bool stopped;
    atomic_uint head, tail;
    struct windows_input queue[QUEUE_SIZE];
    struct slice input_failure;
    struct slice failure;
};

// The engine retains the frame until the presenter finishes. Only the engine waits.
struct presenter {
    HWND hwnd;
    PTP_WORK work;
    const struct linux_frame *frame;
    struct windows_size pixels;
    struct slice failure;
};

static struct slice blit(HWND hwnd, const struct linux_frame *frame, struct windows_size pixels) {
    if (!frame->pixels || !frame->width || !frame->height || frame->width > UINT32_MAX / 4
        || frame->height > INT32_MAX)
        return TEXT("invalid source frame for StretchDIBits");
    if (!pixels.width || !pixels.height || pixels.width > INT32_MAX || pixels.height > INT32_MAX)
        return TEXT("invalid destination extent");

    // A negative height selects top-down rows. The desktop painter already supplies 0xFFRRGGBB.
    BITMAPINFO info = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
                                     .biWidth = (LONG)frame->width,
                                     .biHeight = -(LONG)frame->height,
                                     .biPlanes = 1,
                                     .biBitCount = 32}};
    HDC dc = GetDC(hwnd);
    if (!dc)
        return TEXT("GetDC failed");
    struct slice failure = {};
    int saved = SetStretchBltMode(dc, COLORONCOLOR);
    if (!saved) {
        failure = TEXT("SetStretchBltMode failed");
    } else {
        int rows = StretchDIBits(dc, 0, 0, (int)pixels.width, (int)pixels.height, 0, 0, (int)frame->width,
                                 (int)frame->height, frame->pixels, &info, DIB_RGB_COLORS, SRCCOPY);
        if (!SetStretchBltMode(dc, saved))
            failure = TEXT("could not restore stretch mode");
        else if (rows <= 0 && !IsIconic(hwnd) && IsWindowVisible(hwnd))
            failure = TEXT("could not display the window frame");
    }
    ReleaseDC(hwnd, dc);
    return failure;
}

static void CALLBACK present(PTP_CALLBACK_INSTANCE, void *context, PTP_WORK) {
    struct presenter *p = context;
    DPI_AWARENESS_CONTEXT old = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!old) {
        p->failure = TEXT("presenter could not set per-monitor DPI awareness");
        return;
    }
    p->failure = blit(p->hwnd, p->frame, p->pixels);
    SetThreadDpiAwarenessContext(old);
}

static bool show(void *context, const struct linux_frame *frame, struct windows_size pixels,
                 struct slice *error) {
    struct presenter *p = context;
    p->frame = frame;
    p->pixels = pixels;
    SubmitThreadpoolWork(p->work);
    WaitForThreadpoolWorkCallbacks(p->work, FALSE);
    p->frame = nullptr;
    if (!p->failure.length)
        return true;
    *error = p->failure;
    return false;
}

static void stop(struct window *w, struct slice reason) {
    if (!w->input_failure.length)
        w->input_failure = reason;
    atomic_store(&w->stopped, true);
    SetEvent(w->wake);
}

// The window writes each slot and releases its tail. The engine releases the slot after reading.
static void post(struct window *w, struct windows_input input) {
    if (atomic_load(&w->stopped))
        return;
    unsigned tail = atomic_load_explicit(&w->tail, memory_order_relaxed);
    if (tail - atomic_load_explicit(&w->head, memory_order_acquire) >= QUEUE_SIZE) {
        stop(w, TEXT("Windows input queue exceeded 256 messages"));
        return;
    }
    w->queue[tail % QUEUE_SIZE] = input;
    atomic_store_explicit(&w->tail, tail + 1, memory_order_release);
    if (!SetEvent(w->wake))
        stop(w, TEXT("Windows could not signal the input queue"));
}

// The caller's arena outlives the thread. Copy a diagnostic before the worker drops its own storage.
static void report(struct window *w, struct slice error) {
    if (!error.length)
        error = TEXT("Windows engine failed without a diagnostic");
    char *copy = heap_allocate(error.length);
    memcpy(copy, error.at, error.length);
    w->failure = (struct slice){copy, error.length};
}

static bool receive(struct window *w, struct windows_input *out) {
    unsigned head = atomic_load_explicit(&w->head, memory_order_relaxed);
    while (!atomic_load(&w->stopped)) {
        if (head != atomic_load_explicit(&w->tail, memory_order_acquire)) {
            *out = w->queue[head % QUEUE_SIZE];
            atomic_store_explicit(&w->head, head + 1, memory_order_release);
            return true;
        }
        if (WaitForSingleObject(w->wake, INFINITE) != WAIT_OBJECT_0) {
            report(w, TEXT("waiting for Windows input failed"));
            return false;
        }
    }
    return false;
}

static bool turn(struct window *w, struct windows_display *display, struct windows_input input,
                 struct presenter *p) {
    HOST_CALL;
    struct slice error = {};
    if (!display->host && !windows_boot(w->program, w->initial, w->dpi, display, &error)) {
        report(w, error);
        return false;
    }
    bool running;
    if (!windows_deliver(display, input, show, p, &running, &error)) {
        report(w, error);
        return false;
    }
    return running;
}

static DWORD WINAPI engine(void *context) {
    struct window *w = context;
    struct presenter p = {.hwnd = w->hwnd};
    p.work = CreateThreadpoolWork(present, &p, nullptr);
    if (!p.work) {
        report(w, TEXT("could not start the Windows presenter"));
        return 1;
    }
#if !EXACT_COLLECTED
    struct arena *arena = arena_begin();
#endif
    struct windows_display display = {};
    struct windows_input input = {.kind = WINDOWS_TICK};
    do {
        if (!turn(w, &display, input, &p))
            break;
    } while (receive(w, &input));
    {
        HOST_CALL;
        windows_close(&display);
        collect_soon();
    }
#if !EXACT_COLLECTED
    arena_end(arena);
#endif
    CloseThreadpoolWork(p.work);
    return w->failure.length != 0;
}

static bool position(HWND hwnd, RECT rect, UINT flags) {
    return SetWindowPos(hwnd, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                        flags | SWP_NOZORDER | SWP_NOACTIVATE)
           != 0;
}

static bool extent(HWND hwnd, struct windows_size *out, uint32_t *dpi) {
    RECT rect;
    *dpi = GetDpiForWindow(hwnd);
    if (!*dpi || !GetClientRect(hwnd, &rect))
        return false;
    *out = (struct windows_size){(uint32_t)rect.right, (uint32_t)rect.bottom};
    return true;
}

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM word, LPARAM value) {
    struct window *w = (struct window *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!w)
        return DefWindowProcW(hwnd, message, word, value);
    switch (message) {
    case WM_QUERYENDSESSION:
        return TRUE;
    case WM_ENDSESSION:
        if (!word)
            break;
        [[fallthrough]];
    case WM_CLOSE:
        post(w, (struct windows_input){.kind = WINDOWS_CLOSE});
        break;
    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return DefWindowProcW(hwnd, message, word, value);
    case WM_PAINT: {
        PAINTSTRUCT paint;
        BeginPaint(hwnd, &paint);
        EndPaint(hwnd, &paint);
        post(w, (struct windows_input){.kind = WINDOWS_EXPOSE});
        break;
    }
    case WM_SIZE:
    case WM_DPICHANGED: {
        if (message == WM_SIZE && word == SIZE_MINIMIZED) {
            post(w, (struct windows_input){.kind = WINDOWS_SIZE});
            break;
        }
        struct windows_input resize = {.kind = WINDOWS_RESIZE};
        if ((message == WM_DPICHANGED && !position(hwnd, *(const RECT *)value, 0))
            || !extent(hwnd, &resize.pixels, &resize.dpi))
            stop(w, TEXT("Windows could not update the client extent"));
        else
            post(w, resize);
        break;
    }
    default:
        return DefWindowProcW(hwnd, message, word, value);
    }
    return 0;
}

static bool system_failure(const char *name, struct slice *error) {
    DWORD code = GetLastError();
    *error = format("{} failed (Windows error {})", slice_of(name), (uint32_t)code);
    return false;
}

// Keep servicing the window while a close request drains. The thread handle signals even if
// the native message queue is too full for a final notification.
static bool pump(struct window *w, struct slice *error) {
    SetLastError(0);
    SetWindowLongPtrW(w->hwnd, GWLP_USERDATA, (LONG_PTR)w);
    if (GetLastError())
        return system_failure("SetWindowLongPtrW", error);
    ShowWindow(w->hwnd, SW_SHOWNORMAL);
    HANDLE worker = CreateThread(nullptr, 8 << 20, engine, w, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!worker)
        return system_failure("CreateThread", error);

    bool ok = true;
    for (;;) {
        DWORD ready = MsgWaitForMultipleObjectsEx(1, &worker, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (ready == WAIT_OBJECT_0)
            break;
        if (ready != WAIT_OBJECT_0 + 1) {
            ok = system_failure("MsgWaitForMultipleObjectsEx", error);
            stop(w, *error);
            WaitForSingleObject(worker, INFINITE);
            break;
        }
        MSG msg;
        if (!PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            continue;
        if (msg.message == WM_QUIT) {
            stop(w, msg.wParam ? TEXT("window procedure failed") : (struct slice){});
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CloseHandle(worker);
    if (w->input_failure.length) {
        ok = false;
        *error = w->input_failure;
    }
    if (w->failure.length) {
        if (ok)
            *error = slice_copy(w->failure);
        heap_release((void *)w->failure.at);
        return false;
    }
    return ok;
}

static bool run_window(HWND hwnd, const struct windows_program *program, struct slice *error) {
    struct window w = {.hwnd = hwnd, .program = program};
    UINT dpi = GetDpiForWindow(hwnd);
    if (!dpi) {
        *error = TEXT("GetDpiForWindow returned no DPI");
        return false;
    }
    RECT rect = {.right = (LONG)((INITIAL_WIDTH * dpi + 48) / 96),
                 .bottom = (LONG)((INITIAL_HEIGHT * dpi + 48) / 96)};
    if (!AdjustWindowRectExForDpi(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi))
        return system_failure("AdjustWindowRectExForDpi", error);
    if (!position(hwnd, rect, SWP_NOMOVE))
        return system_failure("SetWindowPos", error);
    if (!extent(hwnd, &w.initial, &w.dpi))
        return system_failure("reading the client extent", error);
    w.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!w.wake)
        return system_failure("CreateEventW", error);
    bool ok = pump(&w, error);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
    CloseHandle(w.wake);
    return ok;
}

static bool open_window(const struct windows_program *program, struct slice *error) {
    WNDCLASSW cls = {.lpfnWndProc = procedure,
                     .hInstance = GetModuleHandleW(nullptr),
                     .hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)),
                     .lpszClassName = L"ExactWindow"};
    if (!RegisterClassW(&cls))
        return system_failure("RegisterClassW", error);
    HWND hwnd = CreateWindowExW(0, cls.lpszClassName, L"Exact", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                CW_USEDEFAULT, CW_USEDEFAULT, INITIAL_WIDTH, INITIAL_HEIGHT, nullptr, nullptr,
                                cls.hInstance, nullptr);
    bool ok = hwnd ? run_window(hwnd, program, error) : system_failure("CreateWindowExW", error);
    if (hwnd && IsWindow(hwnd))
        DestroyWindow(hwnd);
    UnregisterClassW(cls.lpszClassName, cls.hInstance);
    return ok;
}

bool windows_run(const struct windows_program *program, struct slice *error) {
    HRESULT result = OleInitialize(nullptr);
    if (FAILED(result)) {
        *error = format("OleInitialize failed ({:#x})", (uint32_t)result);
        return false;
    }
    DPI_AWARENESS_CONTEXT old = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bool ok = old ? open_window(program, error) : system_failure("SetThreadDpiAwarenessContext", error);
    if (old)
        SetThreadDpiAwarenessContext(old);
    OleUninitialize();
    return ok;
}
#endif
