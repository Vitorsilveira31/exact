// The HTTP client of `exact` on Windows, over WinHTTP. It keeps the rules of requests.c: no proxy, no redirect,
// no cookie, no decompression, and a status is no error. Custom certificate authorities are refused: WinHTTP
// takes its trust from the system store, and this client does not change that store.
#ifdef _WIN32
#include "base.h"
#include "command.h"
#include <stdio.h>
#include <wchar.h>
#pragma push_macro("TEXT")
#include <windows.h>
#pragma pop_macro("TEXT")
#include <winhttp.h>

#define REDIRECT_POLICY_NEVER 0
#define DISABLE_COOKIES 0x00000001
#define DISABLE_REDIRECTS 0x00000002

// A UTF-16 copy of UTF-8 text, for the wide API.
static wchar_t *wide_of(struct slice text) {
    int count = MultiByteToWideChar(CP_UTF8, 0, text.at, (int)text.length, nullptr, 0);
    wchar_t *out = allocate((size_t)(count + 1) * sizeof *out);
    MultiByteToWideChar(CP_UTF8, 0, text.at, (int)text.length, out, count);
    out[count] = 0;
    return out;
}

// The class of a WinHTTP failure, as the enum of command.h.
static enum request_failure failure_of(DWORD code) {
    switch (code) {
    case ERROR_WINHTTP_TIMEOUT:
    case ERROR_WINHTTP_OPERATION_CANCELLED: return REQUEST_TIMEOUT;
    case ERROR_WINHTTP_CANNOT_CONNECT: return REQUEST_CONNECTION_FAILED;
    case ERROR_WINHTTP_NAME_NOT_RESOLVED: return REQUEST_HOST_NOT_FOUND;
    case ERROR_WINHTTP_INVALID_URL:
    case ERROR_WINHTTP_UNRECOGNIZED_SCHEME: return REQUEST_BAD_ADDRESS;
    case ERROR_WINHTTP_SECURE_FAILURE:
    case ERROR_WINHTTP_SECURE_INVALID_CERT:
    case ERROR_WINHTTP_SECURE_CERT_REV_FAILED:
    case ERROR_WINHTTP_SECURE_INVALID_CA:
    case ERROR_WINHTTP_SECURE_CERT_CN_INVALID:
    case ERROR_WINHTTP_SECURE_CERT_DATE_INVALID:
    case ERROR_WINHTTP_SECURE_CERT_WRONG_USAGE: return REQUEST_TLS;
    case ERROR_WINHTTP_INVALID_SERVER_RESPONSE: return REQUEST_PROTOCOL;
    case ERROR_WINHTTP_CONNECTION_ERROR:
    case ERROR_WINHTTP_RESPONSE_DRAIN_OVERFLOW: return REQUEST_INTERRUPTED;
    default: return REQUEST_OTHER;
    }
}

static struct request_error error_of(DWORD code) {
    char text[64];
    snprintf(text, sizeof text, "WinHTTP error %lu", (unsigned long)code);
    return (struct request_error){failure_of(code), slice_copy(slice_of(text))};
}

// The header block of the reply: lines of `name: value` after the status line, names in lower case.
static void read_headers(HINTERNET request, struct reply *out) {
    DWORD size = 0;
    WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &size,
                        WINHTTP_NO_HEADER_INDEX);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) return;
    wchar_t *raw = allocate(size + sizeof(wchar_t));
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, raw,
                             &size, WINHTTP_NO_HEADER_INDEX))
        return;
    int count = WideCharToMultiByte(CP_UTF8, 0, raw, (int)(size / sizeof *raw), nullptr, 0, nullptr, nullptr);
    char *text = allocate((size_t)count + 1);
    WideCharToMultiByte(CP_UTF8, 0, raw, (int)(size / sizeof *raw), text, count, nullptr, nullptr);
    struct slice_list lines = slice_lines((struct slice){text, (uint32_t)count});
    for (uint32_t i = 1; i < lines.count; i++) {
        struct slice name, value;
        if (!slice_split_once(lines.at[i], TEXT(":"), &name, &value)) continue;
        name = slice_ascii_lower(slice_trim_of(name, TEXT(" \t")));
        value = slice_trim_of(value, TEXT(" \t"));
        PUSH(&out->headers, ((struct slice_slice_pair){slice_copy(name), slice_copy(value)}));
    }
}

// Adds the request headers, as ureq sends them: the caller's, with the defaults where the caller gave none.
static void add_headers(HINTERNET request, const struct request *in) {
    struct builder all = {};
    EACH (pair, in->headers) {
        put(&all, pair->first);
        put_text(&all, ": ");
        put(&all, pair->second);
        put_text(&all, "\r\n");
    }
    if (all.length)
        WinHttpAddRequestHeaders(request, wide_of(built(&all)), (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD);
    builder_free(&all);
}

static void set_limits(HINTERNET session, const struct request *request) {
    int all = request->limit_all ? (int)(request->limit_all / 1000000) : 0;
    int connect = request->limit_connect ? (int)(request->limit_connect / 1000000) : 0;
    int reply = request->limit_reply ? (int)(request->limit_reply / 1000000) : 0;
    // WinHTTP has no limit on the whole request: the smallest of the given limits stands for it.
    int receive = reply && (!all || reply < all) ? reply : all;
    WinHttpSetTimeouts(session, 0, connect, receive, receive);
}

// Closes the handles of one request, and gives `ok` back.
static bool finish(HINTERNET session, HINTERNET connection, HINTERNET handle, bool ok) {
    if (handle) WinHttpCloseHandle(handle);
    if (connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return ok;
}

bool request_run(const struct request *request, struct reply *out, struct request_error *error) {
    *out = (struct reply){};
    if (request->authorities.length) {
        *error = (struct request_error){REQUEST_TLS,
                                        TEXT("custom certificate authorities are not supported here")};
        return false;
    }
    HINTERNET session = WinHttpOpen(L"ureq/3.5.2", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME,
                                    WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        *error = error_of(GetLastError());
        return false;
    }
    set_limits(session, request);
    URL_COMPONENTS parts = {.dwStructSize = sizeof parts};
    wchar_t *address = wide_of(request->address);
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = (DWORD)-1;
    if (!WinHttpCrackUrl(address, 0, 0, &parts)) {
        *error = error_of(GetLastError());
        return finish(session, nullptr, nullptr, false);
    }
    wchar_t *host = allocate((parts.dwHostNameLength + 1) * sizeof(wchar_t));
    wcsncpy(host, parts.lpszHostName, parts.dwHostNameLength);
    wchar_t *path = allocate((parts.dwUrlPathLength + parts.dwExtraInfoLength + 1) * sizeof(wchar_t));
    wcsncpy(path, parts.lpszUrlPath, parts.dwUrlPathLength + parts.dwExtraInfoLength);
    bool secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
    HINTERNET connection = WinHttpConnect(session, host, parts.nPort, 0);
    wchar_t *verb = request->method.length ? wide_of(request->method) : L"GET";
    HINTERNET handle =
        connection ? WinHttpOpenRequest(connection, verb, path, nullptr, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0)
                   : nullptr;
    DWORD never_redirect = REDIRECT_POLICY_NEVER, disabled = DISABLE_COOKIES | DISABLE_REDIRECTS;
    if (handle) {
        WinHttpSetOption(handle, WINHTTP_OPTION_REDIRECT_POLICY, &never_redirect, sizeof never_redirect);
        WinHttpSetOption(handle, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof disabled);
        add_headers(handle, request);
    }
    bool sent = handle
                && WinHttpSendRequest(handle, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                      request->has_body ? (void *)request->body.at : nullptr,
                                      request->has_body ? request->body.count : 0,
                                      request->has_body ? request->body.count : 0, 0);
    if (!sent || !WinHttpReceiveResponse(handle, nullptr)) {
        *error = error_of(GetLastError());
        return finish(session, connection, handle, false);
    }
    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders(handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    out->status = (uint16_t)status;
    read_headers(handle, out);
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(handle, &available)) {
            out->body_failed = true;
            out->body_error = error_of(GetLastError());
            break;
        }
        if (!available || out->body.count >= request->limit_body) break;
        uint8_t chunk[8192];
        DWORD want = available < sizeof chunk ? available : sizeof chunk;
        uint64_t room = request->limit_body - out->body.count;
        if (want > room) want = (DWORD)room;
        DWORD got = 0;
        if (!WinHttpReadData(handle, chunk, want, &got)) {
            out->body_failed = true;
            out->body_error = error_of(GetLastError());
            break;
        }
        if (!got) break;
        EXTEND(&out->body, ((struct u8_list){chunk, got, got}));
    }
    return finish(session, connection, handle, true);
}
#endif
