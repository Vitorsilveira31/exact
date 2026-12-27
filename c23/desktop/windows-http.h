#include <winhttp.h>
#include "native-http.h"

enum { HTTP_EVENT = WM_APP + 1 };

typedef struct {
    HttpReply reply;
    HWND window;
    HINTERNET session, connection, handle;
    bool registered;
    ULONGLONG deadline;
    LONG state;
    DWORD received;
    char chunk[8192];
    char body[];
} WinRequest;

// Only one operation is outstanding per handle. The callback publishes
// its result before waking the UI. A queued message contains no pointer.
static void CALLBACK http_event(HINTERNET handle, DWORD_PTR context, DWORD event,
                                void *info, DWORD length) {
    (void)handle;
    (void)info;
    WinRequest *r = (WinRequest *)context;
    if (!r) return;
    if (event == WINHTTP_CALLBACK_STATUS_HANDLE_CREATED) return;
    if (event == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
        free(r);
        return;
    }
    if (event == WINHTTP_CALLBACK_STATUS_READ_COMPLETE) r->received = length;
    InterlockedExchange(&r->state, (LONG)event);
    PostMessage(r->window, HTTP_EVENT, r->reply.source, r->reply.token);
}

static void end_request(WinRequest **slot) {
    WinRequest *r = *slot;
    if (!r) return;
    *slot = NULL;
    KillTimer(r->window, 1 + ex_timer_count() + r->reply.source);
    // Closing a registered request releases the buffer in HANDLE_CLOSING,
    // after the last callback. The session may still be draining here.
    HINTERNET connection = r->connection, session = r->session;
    bool registered = r->registered;
    if (r->handle) WinHttpCloseHandle(r->handle);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    if (!registered) free(r);
}

// The compiler restricts extension names and values to printable ASCII.
// WinHTTP copies the header synchronously before the asynchronous send.
static bool add_request_headers(WinRequest *r) {
    int i=r->reply.source;
    for (int j=0;;++j) {
        const char *name=ex_request_header(i,j,0);
        if (!*name) return true;
        const char *value=ex_request_header(i,j,1);
        wchar_t *line=calloc(strlen(name)+strlen(value)+5,sizeof *line);
        if (!line) return false;
        wchar_t *p=line;
        while (*name) *p++=(unsigned char)*name++;
        *p++=L':';
        *p++=L' ';
        while (*value) *p++=(unsigned char)*value++;
        *p++=L'\r';
        *p++=L'\n';
        bool ok=WinHttpAddRequestHeaders(r->handle,line,(DWORD)-1,WINHTTP_ADDREQ_FLAG_ADD);
        free(line);
        if (!ok) return false;
    }
}

static bool open_request(WinRequest *r, const char *url, const char *method) {
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, url, -1, NULL, 0);
    if (count <= 0) return false;
    wchar_t *wide = calloc(count, sizeof *wide);
    if (!wide) return false;
    wchar_t host[256];
    URL_COMPONENTS parts = {.dwStructSize = sizeof parts, .lpszHostName = host,
                            .dwHostNameLength = 256, .dwUrlPathLength = (DWORD)-1};
    int timeout = http_timeout(r->reply.route) * 1000;
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, url, -1, wide, count) &&
        WinHttpCrackUrl(wide, 0, 0, &parts) && parts.dwHostNameLength) {
        r->session = WinHttpOpen(L"ExactC23", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                 NULL, NULL, WINHTTP_FLAG_ASYNC);
        if (r->session && WinHttpSetTimeouts(r->session, 10000, 10000, 10000, timeout))
            r->connection = WinHttpConnect(r->session, host, parts.nPort, 0);
        if (r->connection) {
            const wchar_t *verb = !strcmp(method, "GET") ? L"GET" :
                                  !strcmp(method, "PATCH") ? L"PATCH" : L"POST";
            DWORD flags = WINHTTP_FLAG_REFRESH;
            if (parts.nScheme == INTERNET_SCHEME_HTTPS) flags |= WINHTTP_FLAG_SECURE;
            r->handle = WinHttpOpenRequest(r->connection, verb, parts.lpszUrlPath,
                                           NULL, NULL, NULL, flags);
        }
    }
    free(wide);
    DWORD disable = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_AUTHENTICATION;
    DWORD_PTR context = (DWORD_PTR)r;
    if (!r->handle || !WinHttpSetOption(r->handle, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof disable) ||
        !WinHttpSetOption(r->handle, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof context)) return false;
    if (!add_request_headers(r)) return false;
    DWORD events = WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES;
    if (WinHttpSetStatusCallback(r->handle, http_event, events, 0) == WINHTTP_INVALID_STATUS_CALLBACK)
        return false;
    r->registered = true;
    DWORD n = (DWORD)strlen(r->body);
    const wchar_t *headers = n ? L"Accept: application/json\r\nCache-Control: no-store\r\nContent-Type: application/json\r\n"
                               : L"Accept: application/json\r\nCache-Control: no-store\r\n";
    if (r->reply.route == HTTP_STREAM)
        headers = L"Accept: application/x-ndjson\r\nCache-Control: no-store\r\nContent-Type: application/json\r\n";
    return WinHttpSendRequest(r->handle, headers, (DWORD)-1, n ? r->body : NULL, n, n, context);
}

static bool arm_timeout(WinRequest *r) {
    int ms = http_timeout(r->reply.route) * 1000;
    r->deadline = GetTickCount64() + ms;
    return SetTimer(r->window, 1 + ex_timer_count() + r->reply.source, ms, NULL) != 0;
}

static void sync_requests(HWND window, WinRequest **requests) {
    int held = 0, control = 0;
    for (int i = 0; i < ex_request_count(); ++i) {
        if (!requests[i]) continue;
        if (requests[i]->reply.token != ex_request_token(i)) {
            end_request(&requests[i]);
            continue;
        }
        held += requests[i]->reply.route == HTTP_HELD;
        control += requests[i]->reply.route == HTTP_CONTROL;
    }
    for (int i = 0; i < ex_request_count(); ++i) {
        int token = ex_request_token(i);
        if (requests[i] || token <= 0) continue;
        const char *url = ex_request_url(i), *method = ex_request_method(i), *body = ex_request_body(i);
        HttpRoute route = http_route(i, url, method, body);
        if (route == HTTP_HELD && held++ >= 2) continue;
        if (route == HTTP_CONTROL && control++) continue;
        size_t n = route == HTTP_DENY ? 0 : strlen(body);
        WinRequest *r = calloc(1, sizeof *r + n + 1);
        if (!r) {
            PostMessage(window, HTTP_EVENT, i, token);
            continue;
        }
        requests[i] = r;
        r->window = window;
        r->reply.source = i;
        r->reply.token = token;
        r->reply.route = route;
        memcpy(r->body, body, n);
        if (route == HTTP_DENY || !arm_timeout(r) || !open_request(r, url, method))
            http_event(NULL, (DWORD_PTR)r, WINHTTP_CALLBACK_STATUS_REQUEST_ERROR, NULL, 0);
    }
}

// All runtime calls, including streaming chunks, run on the window thread.
static bool advance_request(WinRequest **requests, UINT_PTR i, int token) {
    if (i >= (UINT_PTR)ex_request_count()) return false;
    WinRequest *r = requests[i];
    if (!r) return token > 0 && ex_respond_status((int)i, token, 0, NULL, 0);
    HttpReply *reply = &r->reply;
    if (token && token != reply->token) return false;
    bool repaint = false;
    if (token) {
        DWORD size = sizeof(DWORD), status;
        switch (InterlockedExchange(&r->state, 0)) {
        case 0: return false;
        case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
            if (WinHttpReceiveResponse(r->handle, NULL)) return false;
            break;
        case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
            if (!WinHttpQueryHeaders(r->handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                     NULL, &status, &size, NULL)) break;
            reply->status = (int)status;
            if (WinHttpReadData(r->handle, r->chunk, sizeof r->chunk, NULL)) return false;
            break;
        case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
            if (!r->received) goto complete;
            if (http_streaming(reply)) {
                repaint = ex_chat_feed((int)i, token, r->chunk, (int)r->received, 0);
                if (token != ex_request_token((int)i)) goto complete;
                if (!repaint || !arm_timeout(r)) break;
            } else if (!http_append(reply, r->chunk, r->received)) goto complete;
            if (WinHttpReadData(r->handle, r->chunk, sizeof r->chunk, NULL)) return repaint;
            break;
        }
    } else {
        ULONGLONG now = GetTickCount64();
        if (now < r->deadline &&
            SetTimer(r->window, 1 + ex_timer_count() + i, (UINT)(r->deadline - now), NULL)) return false;
    }
    reply->status = 0;
complete:
    http_finish(reply);
    end_request(&requests[i]);
    return true;
}
