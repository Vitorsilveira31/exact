#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "exact.h"
#ifdef EX_HTTP_HOST
#include "windows-http.h"
#endif
#ifdef EX_PERSIST_HOST
#include "windows-persist.h"
#endif
#ifdef EX_LOCAL_ONLY_HOST
#include <objbase.h>
#endif

#ifdef EX_TIMERS_HOST
typedef struct {
    int delay, token;
    ULONGLONG due;
} Deadline;
#endif

#if defined(EX_HTTP_HOST) || defined(EX_TIMERS_HOST) || defined(EX_LOCAL_ONLY_HOST) || defined(EX_PERSIST_HOST)
#define EX_WINDOW_TASKS
typedef struct {
    ULONGLONG epoch;
#ifdef EX_PERSIST_HOST
    WinSettings settings;
#endif
#ifdef EX_TIMERS_HOST
    Deadline *timers;
#endif
#ifdef EX_HTTP_HOST
    WinRequest **requests;
#endif
#ifdef EX_LOCAL_ONLY_HOST
    char identity[39];
#endif
} Tasks;

static Tasks *tasks(HWND window) {
    return (Tasks *)GetWindowLongPtr(window, GWLP_USERDATA);
}

static void mark_time(HWND window) {
    ex_set_time((double)(GetTickCount64() - tasks(window)->epoch));
}

static void stop_tasks(HWND window) {
    Tasks *state = tasks(window);
    if (!state) return;
    SetWindowLongPtr(window, GWLP_USERDATA, 0);
#ifdef EX_PERSIST_HOST
    close_settings(&state->settings);
#endif
#ifdef EX_HTTP_HOST
    for (int i = 0; i < ex_request_count(); ++i) end_request(&state->requests[i]);
    free(state->requests);
#endif
#ifdef EX_TIMERS_HOST
    for (int i = 0; i < ex_timer_count(); ++i) KillTimer(window, 1 + i);
    free(state->timers);
#endif
}
#endif

#ifdef EX_TIMERS_HOST
static void sync_timers(HWND window) {
    Deadline *timers = tasks(window)->timers;
    for (int i = 0; i < ex_timer_count(); ++i) {
        int delay = ex_timer_delay(i), token = ex_timer_token(i);
        Deadline *timer = &timers[i];
        if (timer->delay == delay && timer->token == token) continue;
        if (timer->delay > 0) KillTimer(window, 1 + i);
        *timer = (Deadline){0};
        if (delay <= 0) continue;
        ULONGLONG due = GetTickCount64() + delay;
        if (SetTimer(window, 1 + i, delay, NULL)) *timer = (Deadline){delay, token, due};
    }
}
#endif

#ifdef EX_LOCAL_ONLY_HOST
static void process_identity(Tasks *state) {
    for (int i = 0; i < ex_request_count(); ++i) {
        if (strcmp(ex_request_url(i), "local:processIdentity")) continue;
        if (!state->identity[0]) {
            GUID id;
            wchar_t wide[39];
            if (SUCCEEDED(CoCreateGuid(&id)) && StringFromGUID2(&id, wide, 39) == 39) {
                state->identity[0] = state->identity[37] = '"';
                for (int j = 1; j <= 36; ++j) state->identity[j] = (char)wide[j];
            }
        }
        ex_respond(i, ex_request_token(i), state->identity, (int)strlen(state->identity));
    }
}
#endif

// Containers own layout. Leaves are native child windows in document order.
typedef struct {
    HWND view;
    int first, next;
    int preferred, width, height;
} Node;

enum { FIRST_ID = 100, CAP = 1024 };
static Node *nodes;
static HFONT body, heading, title;
static int dpi, offset;
static bool rendering, laying_out;

static int px(int units) {
    return MulDiv(units, dpi, 96);
}

static HFONT node_font(int i) {
    return !ex_heading(i) ? body : ex_heading(i) == 1 ? title : heading;
}

static void utf16(const char *s, wchar_t out[CAP]) {
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, out, CAP))
        out[0] = 0;
}

static void update_control(int i, HDC dc) {
    HWND view = nodes[i].view;
    int kind = ex_kind(i);
    wchar_t text[CAP], buffer[2 * CAP];
    utf16(kind == EX_TOGGLE ? ex_label(i) : ex_text(i), text);
    if (kind == EX_INPUT) {
        GetWindowText(view, buffer, CAP);
        if (wcscmp(buffer, text)) SetWindowText(view, text);
        utf16(ex_placeholder(i), buffer);
        SendMessage(view, EM_SETCUEBANNER, TRUE, (LPARAM)buffer);
    } else if (kind == EX_TEXT) {
        SetWindowText(view, text);
    } else {
        // The button class consumes single ampersands as access keys.
        int n = 0;
        for (int j = 0; text[j]; ++j) {
            if (text[j] == L'&') buffer[n++] = L'&';
            buffer[n++] = text[j];
        }
        buffer[n] = 0;
        SetWindowText(view, buffer);
        if (kind == EX_TOGGLE)
            SendMessage(view, BM_SETCHECK, ex_checked(i) ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    EnableWindow(view, !ex_disabled(i));
    ShowWindow(view, ex_visible(i) ? SW_SHOWNA : SW_HIDE);

    SIZE size = {0};
    HFONT previous = SelectObject(dc, node_font(i));
    GetTextExtentPoint32(dc, text, (int)wcslen(text), &size);
    SelectObject(dc, previous);
    nodes[i].preferred = kind == EX_INPUT ? px(160) :
                         kind == EX_TEXT ? size.cx : max(px(72), size.cx + px(28));
}

static void natural_width(int i) {
    Node *node = &nodes[i];
    bool row = ex_kind(i) == EX_ROW;
    int width = 0, count = 0;
    for (int c = node->first; c; c = nodes[c].next) {
        if (!ex_visible(c)) continue;
        if (row) {
            if (count++) width += px(ex_gap(i));
            width += nodes[c].preferred;
        } else {
            width = max(width, nodes[c].preferred);
        }
    }
    node->preferred = width + 2 * px(ex_padding(i));
}

// Share surplus space by flex weight. Narrow rows shrink proportionally.
static int share(int *available, int *weights, int weight) {
    if (!weight) return 0;
    int part = MulDiv(*available, weight, *weights);
    *available -= part;
    *weights -= weight;
    return part;
}

static int measure(HDC dc, int i, int width) {
    Node *node = &nodes[i];
    node->width = max(width, 1);
    if (node->view) {
        if (ex_kind(i) == EX_TEXT) {
            wchar_t text[CAP];
            GetWindowText(node->view, text, CAP);
            HFONT previous = SelectObject(dc, node_font(i));
            RECT rect = {0, 0, node->width, 0};
            DrawText(dc, text, -1, &rect, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
            SelectObject(dc, previous);
            node->height = max(px(20), rect.bottom);
        } else {
            node->height = px(32);
        }
        return node->height;
    }
    int padding = px(ex_padding(i)), gap = px(ex_gap(i));
    int inner = max(0, width - padding * 2);
    int weights = 0, total = 0, count = 0;
    for (int c = node->first; c; c = nodes[c].next) {
        if (!ex_visible(c)) continue;
        weights += ex_flex(c);
        total += nodes[c].preferred;
        ++count;
    }
    int spaces = max(0, count - 1) * gap;
    int available = max(0, inner - spaces);
    bool row = ex_kind(i) == EX_ROW, shrink = available < total;
    int surplus = max(0, available - total);
    int height = row ? 0 : spaces;
    for (int c = node->first; c; c = nodes[c].next) {
        if (!ex_visible(c)) continue;
        int w = inner;
        if (row) {
            int preferred = nodes[c].preferred;
            w = shrink ? share(&available, &total, preferred)
                       : preferred + share(&surplus, &weights, ex_flex(c));
        }
        int h = measure(dc, c, w);
        height = row ? max(height, h) : height + h;
    }
    node->height = height + 2 * padding;
    return node->height;
}

static void arrange(int i, int x, int y, int height) {
    Node *node = &nodes[i];
    if (node->view) {
        MoveWindow(node->view, x, y, node->width, height, TRUE);
        return;
    }
    bool row = ex_kind(i) == EX_ROW;
    int padding = px(ex_padding(i)), gap = px(ex_gap(i)), weights = 0;
    int extra = max(0, height - node->height);
    x += padding;
    y += padding;
    for (int c = node->first; c; c = nodes[c].next)
        if (ex_visible(c)) weights += ex_flex(c);
    for (int c = node->first; c; c = nodes[c].next) {
        if (!ex_visible(c)) continue;
        int h = row ? height - 2 * padding
                    : nodes[c].height + share(&extra, &weights, ex_flex(c));
        arrange(c, x, y, h);
        if (row) x += nodes[c].width + gap;
        else y += h + gap;
    }
}

static void layout(HWND window) {
    if (!nodes || laying_out) return;
    laying_out = true;
    RECT rect;
    GetClientRect(window, &rect);
    HDC dc = GetDC(window);
    int height = measure(dc, 0, rect.right);
    ReleaseDC(window, dc);
    offset = min(offset, max(0, height - rect.bottom));
    SCROLLINFO scroll = {.cbSize = sizeof scroll,
                         .fMask = SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL,
                         .nMax = max(0, height - 1), .nPage = rect.bottom, .nPos = offset};
    SetScrollInfo(window, SB_VERT, &scroll, TRUE);
    arrange(0, 0, -offset, max(rect.bottom, height));
    laying_out = false;
}

static void refresh(HWND window) {
    rendering = true;
#ifdef EX_LOCAL_ONLY_HOST
    process_identity(tasks(window));
#endif
#ifdef EX_PERSIST_HOST
    save_settings(&tasks(window)->settings);
#endif
    HDC dc = GetDC(window);
    for (int i = ex_count() - 1; i >= 0; --i) {
        if (nodes[i].view) update_control(i, dc);
        else natural_width(i);
    }
    ReleaseDC(window, dc);
    layout(window);
    rendering = false;
#ifdef EX_HTTP_HOST
    sync_requests(window, tasks(window)->requests);
#endif
#ifdef EX_TIMERS_HOST
    sync_timers(window);
#endif
}

static void command(HWND window, HWND view, int i, int event) {
    if (rendering || !view || i < 0 || i >= ex_count() || nodes[i].view != view)
        return;
#ifdef EX_WINDOW_TASKS
    if (!tasks(window)) return;
    mark_time(window);
#endif
    int kind = ex_kind(i);
    if (kind == EX_INPUT && event == EN_CHANGE) {
        wchar_t text[CAP];
        char utf8[CAP];
        GetWindowText(view, text, CAP);
        if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, utf8, CAP, NULL, NULL))
            ex_input(i, utf8);
    } else if ((kind == EX_BUTTON || kind == EX_TOGGLE) && event == BN_CLICKED) {
        ex_press(i);
    } else return;
    refresh(window);
}

static LRESULT CALLBACK window_proc(HWND window, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
#ifdef EX_HTTP_HOST
    case HTTP_EVENT:
        if (tasks(window)) {
            mark_time(window);
            if (advance_request(tasks(window)->requests, w, (int)l)) refresh(window);
        }
        return 0;
#endif
#if defined(EX_TIMERS_HOST) || defined(EX_HTTP_HOST)
    case WM_TIMER:
        if (!tasks(window) || !w) return 0;
        mark_time(window);
#ifdef EX_TIMERS_HOST
        if (w <= (UINT_PTR)ex_timer_count()) {
            int i = (int)w - 1;
            Deadline *timer = &tasks(window)->timers[i];
            // KillTimer leaves messages already in the queue. Ignore a
            // previous key's wakeup until the new deadline is due.
            if (timer->delay <= 0) return 0;
            ULONGLONG now = GetTickCount64();
            if (now < timer->due) {
                SetTimer(window, w, (UINT)(timer->due - now), NULL);
                return 0;
            }
            KillTimer(window, w);
            timer->delay = 0;
            if (timer->token == ex_timer_token(i) && ex_timer_fire(i)) refresh(window);
            else sync_timers(window);
            return 0;
        }
#endif
#ifdef EX_HTTP_HOST
        if (advance_request(tasks(window)->requests, w - 1 - ex_timer_count(), 0)) refresh(window);
#endif
        return 0;
#endif
    case WM_COMMAND:
        command(window, (HWND)l, LOWORD(w) - FIRST_ID, HIWORD(w));
        return 0;
    case WM_SIZE:
        if (w != SIZE_MINIMIZED && !rendering) layout(window);
        return 0;
    case WM_MOUSEWHEEL:
        offset = max(0, offset - MulDiv(GET_WHEEL_DELTA_WPARAM(w), px(60), WHEEL_DELTA));
        layout(window);
        return 0;
    case WM_VSCROLL: {
        SCROLLINFO info = {.cbSize = sizeof info, .fMask = SIF_ALL};
        GetScrollInfo(window, SB_VERT, &info);
        switch (LOWORD(w)) {
        case SB_LINEUP: offset -= px(20); break;
        case SB_LINEDOWN: offset += px(20); break;
        case SB_PAGEUP: offset -= (int)info.nPage; break;
        case SB_PAGEDOWN: offset += (int)info.nPage; break;
        case SB_THUMBTRACK: case SB_THUMBPOSITION: offset = info.nTrackPos; break;
        }
        offset = max(0, offset);
        layout(window);
        return 0;
    }
    case WM_DESTROY:
#ifdef EX_WINDOW_TASKS
        stop_tasks(window);
#endif
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(window, msg, w, l);
}

static bool create_views(HWND window, HINSTANCE instance) {
    nodes = calloc(ex_count(), sizeof *nodes);
    if (!nodes) return false;
    for (int i = ex_count() - 1; i > 0; --i) {
        Node *parent = &nodes[ex_parent(i)];
        nodes[i].next = parent->first;
        parent->first = i;
    }
    for (int i = 0; i < ex_count(); ++i) {
        int kind = ex_kind(i);
        if (kind == EX_ROW || kind == EX_COLUMN) continue;
        LPCWSTR type = L"BUTTON";
        DWORD style = WS_CHILD | WS_TABSTOP;
        if (kind == EX_TEXT) {
            type = L"STATIC";
            style = WS_CHILD | SS_NOPREFIX;
        } else if (kind == EX_INPUT) {
            type = L"EDIT";
            style |= ES_AUTOHSCROLL;
        } else if (kind == EX_TOGGLE) {
            style |= BS_CHECKBOX;
        }
        HWND view = CreateWindowEx(kind == EX_INPUT ? WS_EX_CLIENTEDGE : 0, type, L"",
                                   style, 0, 0, 0, 0, window,
                                   (HMENU)(INT_PTR)(FIRST_ID + i), instance, NULL);
        if (!view) return false;
        nodes[i].view = view;
        if (kind == EX_INPUT) SendMessage(view, EM_SETLIMITTEXT, CAP - 1, 0);
        SendMessage(view, WM_SETFONT, (WPARAM)node_font(i), FALSE);
    }
    return true;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show) {
    (void)previous;
    (void)args;
    ex_init();
    SetProcessDPIAware();
    InitCommonControls();
    WNDCLASS wc = {.lpfnWndProc = window_proc, .hInstance = instance,
                   .hCursor = LoadCursor(NULL, IDC_ARROW),
                   .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1), .lpszClassName = L"ExactC23"};
    if (!RegisterClass(&wc)) return 1;
    NONCLIENTMETRICS metrics = {.cbSize = sizeof metrics};
    if (!SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof metrics, &metrics, 0)) return 1;
    HDC dc = GetDC(NULL);
    dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(NULL, dc);
    LOGFONT font = metrics.lfMessageFont;
    body = CreateFontIndirect(&font);
    font.lfWeight = FW_BOLD;
    font.lfHeight = MulDiv(metrics.lfMessageFont.lfHeight, 5, 4);
    heading = CreateFontIndirect(&font);
    font.lfHeight = 2 * metrics.lfMessageFont.lfHeight;
    title = CreateFontIndirect(&font);
    HWND window = CreateWindow(wc.lpszClassName, L"Exact",
                               WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_CLIPCHILDREN,
                               CW_USEDEFAULT, CW_USEDEFAULT, px(480), px(560),
                               NULL, NULL, instance, NULL);
    if (!window || !create_views(window, instance)) return 1;
#ifdef EX_WINDOW_TASKS
    Tasks state = {.epoch = GetTickCount64()};
#ifdef EX_HTTP_HOST
    state.requests = calloc(ex_request_count(), sizeof *state.requests);
    if (!state.requests) return 1;
#endif
#ifdef EX_TIMERS_HOST
    state.timers = calloc(ex_timer_count(), sizeof *state.timers);
    if (!state.timers) return 1;
#endif
#ifdef EX_PERSIST_HOST
    open_settings(&state.settings);
#endif
    SetWindowLongPtr(window, GWLP_USERDATA, (LONG_PTR)&state);
#endif
    refresh(window);
    ShowWindow(window, show);
    MSG message;
    BOOL status;
    while ((status = GetMessage(&message, NULL, 0, 0)) > 0) {
        if (IsDialogMessage(window, &message)) continue;
        TranslateMessage(&message);
        DispatchMessage(&message);
    }
    free(nodes);
    DeleteObject(body);
    DeleteObject(heading);
    DeleteObject(title);
    return status < 0;
}
