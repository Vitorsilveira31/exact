// cli/src/ops/dev/server.rs: HTTP serving, route resolution and reload injection for `exact dev`.
#include "dev-server.h"
#include "../base/file.h"
#include "../base/socket.h"
#include "../base/thread.h"
#include "../base/command.h"
#include "../base/outside.h"
#include "../location/location.h"
#include "../web/output.h"
#include "../web/publish.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum : uint32_t {
    DEV_MAX_HEADER_LINE = 8 * 1024,
    DEV_MAX_HEADER_BYTES = 32 * 1024,
    DEV_MAX_HEADERS = 64,
    DEV_MAX_CONNECTIONS = 64,
};

enum : int64_t {
    DEV_IO_TIMEOUT_NS = 2000000000LL,
};

struct dev_route {
    struct slice pattern;
    bool has_document;
    struct slice document;
    struct slice param_map;
    bool has_status;
    uint16_t status;
    bool has_redirect;
    struct slice redirect;
};

LIST(dev_route_list, struct dev_route);

struct dev_active {
    struct slice revision;
    struct slice_list retained;
    struct dev_route_list routes;
    bool has_error;
    struct slice error_html;
};

struct dev_publication {
    struct mutex *lock;
    struct condition *changed;
    struct dev_active *active;
    bool lan;
    uint32_t connections;
};

struct dev_server {
    struct slice app;
    struct slice run_id;
    struct slice run_root;
    uint16_t port;
    uint64_t generation;
    struct dev_publication *state;
    struct slice_list warnings;
    bool has_unshown;
    struct slice unshown;
    socket_descriptor listener;
    socket_descriptor stop[2];
    struct thread *worker;
};

struct dev_connection {
    socket_descriptor fd;
    uint16_t port;
    struct dev_publication *state;
};

static struct slice text_kind(void) {
    return TEXT("text/plain; charset=utf-8");
}

static struct slice html_kind(void) {
    return TEXT("text/html; charset=utf-8");
}

static struct slice javascript_kind(void) {
    return TEXT("text/javascript; charset=utf-8");
}

static bool equal_ci(struct slice a, struct slice b) {
    if (a.length != b.length)
        return false;
    for (uint32_t i = 0; i < a.length; i++) {
        char x = a.at[i], y = b.at[i];
        if (x >= 'A' && x <= 'Z')
            x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z')
            y = (char)(y + 32);
        if (x != y)
            return false;
    }
    return true;
}

static struct slice reason_phrase(uint16_t status) {
    switch (status) {
    case 200: return TEXT("OK");
    case 206: return TEXT("Partial Content");
    case 301: return TEXT("Moved Permanently");
    case 302: return TEXT("Found");
    case 307: return TEXT("Temporary Redirect");
    case 308: return TEXT("Permanent Redirect");
    case 400: return TEXT("Bad Request");
    case 403: return TEXT("Forbidden");
    case 404: return TEXT("Not Found");
    case 405: return TEXT("Method Not Allowed");
    case 408: return TEXT("Request Timeout");
    case 416: return TEXT("Range Not Satisfiable");
    case 431: return TEXT("Request Header Fields Too Large");
    case 500: return TEXT("Internal Server Error");
    case 503: return TEXT("Service Unavailable");
    default: return TEXT("OK");
    }
}

static struct slice reload_script(struct slice revision) {
    return format("<script>(async function watch(){{try{{"
                  "const hidden=document.hidden;"
                  "const r=await fetch(hidden?'/__exact_dev/version':'/__exact_dev/version?{}',"
                  "{{cache:'no-store'}});"
                  "if(r.ok && await r.text() !== '{}') return location.reload();"
                  "if(r.ok && !hidden) return void watch()"
                  "}}catch{{}}setTimeout(watch,400)}}}})()</script>",
                  revision, revision);
}

static struct slice render_error_page(struct slice diagnostics) {
    struct builder escaped = {};
    for (uint32_t i = 0; i < diagnostics.length; i++) {
        char c = diagnostics.at[i];
        if (c == '&')
            put(&escaped, TEXT("&amp;"));
        else if (c == '<')
            put(&escaped, TEXT("&lt;"));
        else if (c == '>')
            put(&escaped, TEXT("&gt;"));
        else
            put_byte(&escaped, c);
    }
    return format("<!doctype html><html><head><meta charset=\"utf-8\">"
                  "<title>Build failed</title>"
                  "<style>body{{font-family:ui-monospace,monospace;padding:24px;"
                  "background:#161618;color:#f5f5f7}}"
                  "h1{{color:#ff6961;font-size:18px}}"
                  "pre{{white-space:pre-wrap;line-height:1.45}}</style></head>"
                  "<body><h1>Exact dev: build failed</h1><pre>{}</pre></body></html>",
                  built(&escaped));
}

static struct slice content_type_for(struct slice path) {
    struct slice_option ext = path_extension(path);
    if (!ext.some)
        return TEXT("application/octet-stream");
    struct slice e = ext.value;
    if (equal_ci(e, TEXT("html"))) return html_kind();
    if (equal_ci(e, TEXT("js")) || equal_ci(e, TEXT("mjs"))) return javascript_kind();
    if (equal_ci(e, TEXT("css"))) return TEXT("text/css; charset=utf-8");
    if (equal_ci(e, TEXT("json"))) return TEXT("application/json; charset=utf-8");
    if (equal_ci(e, TEXT("svg"))) return TEXT("image/svg+xml");
    if (equal_ci(e, TEXT("png"))) return TEXT("image/png");
    if (equal_ci(e, TEXT("jpg")) || equal_ci(e, TEXT("jpeg"))) return TEXT("image/jpeg");
    if (equal_ci(e, TEXT("wasm"))) return TEXT("application/wasm");
    if (equal_ci(e, TEXT("woff2"))) return TEXT("font/woff2");
    if (equal_ci(e, TEXT("woff"))) return TEXT("font/woff");
    if (equal_ci(e, TEXT("ttf"))) return TEXT("font/ttf");
    if (equal_ci(e, TEXT("otf"))) return TEXT("font/otf");
    return TEXT("application/octet-stream");
}

static void send_all(socket_descriptor fd, struct slice bytes) {
    socket_write_all(fd, bytes, nullptr);
}

static void write_headers(socket_descriptor fd, uint16_t status, struct slice kind, uint64_t length,
                          struct slice extra) {
    struct slice header = format("HTTP/1.1 {} {}\r\nContent-Type: {}\r\n"
                                 "Content-Length: {}\r\nCache-Control: no-store\r\n"
                                 "Connection: close\r\n{}\r\n",
                                 (uint64_t)status, reason_phrase(status), kind, length, extra);
    send_all(fd, header);
}

static void write_text_response(socket_descriptor fd, uint16_t status, struct slice body, bool head) {
    write_headers(fd, status, text_kind(), body.length, (struct slice){});
    if (!head)
        send_all(fd, body);
}

static void finish_connection(socket_descriptor fd) {
    socket_shutdown(fd, false, nullptr);
    socket_timeout(fd, false, 100000000LL, nullptr);
    char discard[4096];
    size_t got = 0;
    while (socket_read(fd, discard, sizeof discard, &got, nullptr) && got)
        ;
    socket_close(fd);
}

static bool is_header_token(char c) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
        return true;
    switch (c) {
    case '!': case '#': case '$': case '%': case '&': case '\'': case '*':
    case '+': case '-': case '.': case '^': case '_': case '`': case '|': case '~':
        return true;
    default:
        return false;
    }
}

static bool read_line(socket_descriptor fd, uint32_t max_bytes, int64_t deadline,
                      struct slice *out, struct slice *error, uint16_t *status) {
    struct builder line = {};
    char byte = 0;
    for (;;) {
        if (clock_monotonic() >= deadline) {
            *error = TEXT("request timed out");
            *status = 408;
            return false;
        }
        size_t got = 0;
        struct file_error io = {};
        if (!socket_read(fd, &byte, 1, &got, &io)) {
            if (io.kind == FILE_WOULD_BLOCK || io.kind == FILE_INTERRUPTED) {
                *error = TEXT("request timed out");
                *status = 408;
            } else {
                *error = TEXT("read error");
                *status = 400;
            }
            return false;
        }
        if (!got) {
            *error = TEXT("truncated HTTP header");
            *status = 400;
            return false;
        }
        if (line.length >= max_bytes) {
            *error = TEXT("request header too large");
            *status = 431;
            return false;
        }
        put_byte(&line, byte);
        if (byte == '\n') {
            *out = built(&line);
            return true;
        }
    }
}

static struct slice trim_crlf(struct slice line) {
    if (line.length && line.at[line.length - 1] == '\n')
        line.length--;
    if (line.length && line.at[line.length - 1] == '\r')
        line.length--;
    return line;
}

static bool no_bare_cr(struct slice line) {
    for (uint32_t i = 0; i < line.length; i++)
        if (line.at[i] == '\r')
            return false;
    return true;
}

static bool loopback_address(struct ip_address ip) {
    if (ip.version == IP_V4)
        return ip.bytes[0] == 127;
    static const uint8_t last[16] = {[15] = 1};
    return memcmp(ip.bytes, last, 16) == 0;
}

static bool private_address(struct ip_address ip) {
    if (ip.version != IP_V4)
        return false;
    uint8_t a = ip.bytes[0], b = ip.bytes[1];
    return a == 10 || (a == 172 && b >= 16 && b <= 31) || (a == 169 && b == 254)
           || (a == 192 && b == 168);
}

static bool dev_host(uint32_t port, struct slice authority, bool lan, struct ip_address *out) {
    struct slice host = authority;
    struct slice suffix = format(":{}", (uint64_t)port);
    if (host.length >= suffix.length
        && memcmp(host.at + host.length - suffix.length, suffix.at, suffix.length) == 0) {
        host.length -= suffix.length;
    } else if (port != 80) {
        return false;
    }
    if (equal_ci(host, TEXT("localhost")) || slice_equal(host, TEXT("127.0.0.1"))
        || slice_equal(host, TEXT("[::1]"))) {
        *out = (struct ip_address){.version = IP_V4, .bytes = {127, 0, 0, 1}};
        return true;
    }
    struct ip_address parsed = {};
    if (!ip_address_parse(host, &parsed))
        return false;
    if (!lan && !loopback_address(parsed))
        return false;
    if (lan && !loopback_address(parsed) && !private_address(parsed))
        return false;
    *out = parsed;
    return true;
}

static bool origin_host(uint32_t port, struct slice origin, bool lan, struct ip_address *out) {
    if (origin.length < 7 || !equal_ci(slice_to(origin, 7), TEXT("http://")))
        return false;
    return dev_host(port, slice_from(origin, 7), lan, out);
}

static bool same_ip(struct ip_address a, struct ip_address b) {
    if (a.version != b.version)
        return false;
    return memcmp(a.bytes, b.bytes, a.version == IP_V4 ? 4 : 16) == 0;
}

struct dev_request {
    struct slice target;
    bool head;
    bool has_range;
    struct slice range;
};

static bool parse_request(socket_descriptor fd, uint16_t port, bool lan, struct dev_request *out,
                          uint16_t *status, struct slice *error) {
    int64_t deadline = clock_monotonic() + DEV_IO_TIMEOUT_NS;
    socket_timeout(fd, false, DEV_IO_TIMEOUT_NS, nullptr);
    socket_timeout(fd, true, DEV_IO_TIMEOUT_NS, nullptr);
    struct slice line = {};
    if (!read_line(fd, DEV_MAX_HEADER_LINE, deadline, &line, error, status))
        return false;
    uint32_t total = line.length;
    line = trim_crlf(line);
    if (!no_bare_cr(line)) {
        *error = TEXT("bare CR in HTTP header line");
        *status = 400;
        return false;
    }
    for (uint32_t i = 0; i < line.length; i++) {
        unsigned char c = (unsigned char)line.at[i];
        if (c < 0x20 || c == 0x7f) {
            *error = TEXT("control character in request line");
            *status = 400;
            return false;
        }
    }
    struct slice_list parts = slice_split(line, TEXT(" "));
    if (!parts.count || !parts.at[0].length) {
        *error = TEXT("missing HTTP method");
        *status = 400;
        return false;
    }
    if (parts.count < 2 || !parts.at[1].length) {
        *error = TEXT("missing HTTP request target");
        *status = 400;
        return false;
    }
    if (parts.count < 3 || (!slice_equal(parts.at[2], TEXT("HTTP/1.0"))
                            && !slice_equal(parts.at[2], TEXT("HTTP/1.1")))) {
        *error = TEXT("unsupported HTTP version");
        *status = 400;
        return false;
    }
    if (parts.count != 3) {
        *error = TEXT("malformed HTTP request line");
        *status = 400;
        return false;
    }
    struct slice method = parts.at[0], target = parts.at[1];
    bool has_host = false, has_origin = false, has_fetch = false, allow_range = slice_equal(method, TEXT("GET"));
    struct slice host = {}, origin = {}, fetch_site = {}, range = {};
    bool has_range = false;
    uint32_t headers = 0;
    for (;;) {
        uint32_t remaining = total < DEV_MAX_HEADER_BYTES ? DEV_MAX_HEADER_BYTES - total : 0;
        uint32_t max = remaining < DEV_MAX_HEADER_LINE ? remaining : DEV_MAX_HEADER_LINE;
        struct slice header = {};
        if (!read_line(fd, max, deadline, &header, error, status))
            return false;
        total += header.length;
        header = trim_crlf(header);
        if (!no_bare_cr(header)) {
            *error = TEXT("bare CR in HTTP header line");
            *status = 400;
            return false;
        }
        if (!header.length)
            break;
        headers++;
        if (headers > DEV_MAX_HEADERS) {
            *error = TEXT("too many headers");
            *status = 431;
            return false;
        }
        uint32_t colon = slice_find(header, TEXT(":"), 0);
        if (colon == NONE || colon == 0) {
            *error = TEXT("malformed header");
            *status = 400;
            return false;
        }
        struct slice name = slice_to(header, colon), value = slice_from(header, colon + 1);
        for (uint32_t i = 0; i < name.length; i++)
            if (!is_header_token(name.at[i])) {
                *error = TEXT("malformed header name");
                *status = 400;
                return false;
            }
        for (uint32_t i = 0; i < value.length; i++) {
            unsigned char c = (unsigned char)value.at[i];
            if ((c < 0x20 && c != '\t') || c == 0x7f) {
                *error = TEXT("control character in header value");
                *status = 400;
                return false;
            }
        }
        while (value.length && (value.at[0] == ' ' || value.at[0] == '\t'))
            value = slice_from(value, 1);
        while (value.length && (value.at[value.length - 1] == ' ' || value.at[value.length - 1] == '\t'))
            value.length--;
        if (equal_ci(name, TEXT("host"))) {
            if (has_host) {
                *error = TEXT("duplicate Host header");
                *status = 400;
                return false;
            }
            host = value;
            has_host = true;
        } else if (equal_ci(name, TEXT("origin"))) {
            if (has_origin) {
                *error = TEXT("duplicate Origin header");
                *status = 403;
                return false;
            }
            origin = value;
            has_origin = true;
        } else if (equal_ci(name, TEXT("sec-fetch-site"))) {
            if (has_fetch) {
                *error = TEXT("duplicate Sec-Fetch-Site header");
                *status = 403;
                return false;
            }
            fetch_site = value;
            has_fetch = true;
        } else if (equal_ci(name, TEXT("range"))) {
            if (has_range)
                allow_range = false;
            range = value;
            has_range = true;
        } else if (equal_ci(name, TEXT("if-range"))) {
            allow_range = false;
        }
    }
    if (!has_host) {
        *error = TEXT("missing Host header");
        *status = 400;
        return false;
    }
    struct ip_address host_ip = {};
    if (!dev_host(port, host, lan, &host_ip)) {
        *error = TEXT("Host must name this dev server");
        *status = 403;
        return false;
    }
    if (has_origin) {
        struct ip_address origin_ip = {};
        if (!origin_host(port, origin, lan, &origin_ip) || !same_ip(host_ip, origin_ip)) {
            *error = TEXT("Origin must match this dev server");
            *status = 403;
            return false;
        }
    }
    if (has_fetch && !equal_ci(fetch_site, TEXT("same-origin"))
        && !equal_ci(fetch_site, TEXT("none"))) {
        *error = TEXT("cross-site dev server request refused");
        *status = 403;
        return false;
    }
    if (!slice_equal(method, TEXT("GET")) && !slice_equal(method, TEXT("HEAD"))) {
        *error = reason_phrase(405);
        *status = 405;
        return false;
    }
    *out = (struct dev_request){.target = target, .head = slice_equal(method, TEXT("HEAD")),
                                .has_range = has_range && allow_range, .range = range};
    return true;
}

struct dev_response {
    uint16_t status;
    struct slice kind;
    struct slice location;
    bool inline_body;
    struct slice body;
};

static bool open_confined(struct slice base, struct slice relative, struct slice *bytes,
                          struct slice *error) {
    if (slice_contains(relative, TEXT("\\")) || memchr(relative.at, 0, relative.length)) {
        *error = TEXT("not found");
        return false;
    }
    struct slice canon_base = {};
    struct file_error io = {};
    if (!path_canonical(base, &canon_base, &io)) {
        *error = io.text;
        return false;
    }
    struct slice joined = canon_base;
    struct path_component_list components = path_components(relative);
    bool has_segment = false;
    EACH (component, components) {
        if (component->kind == PATH_CURRENT)
            continue;
        if (component->kind != PATH_NORMAL) {
            *error = TEXT("not found");
            return false;
        }
        joined = path_join(joined, component->text);
        struct file_information info = {};
        if (!file_link_status(joined, &info, nullptr)) {
            *error = TEXT("not found");
            return false;
        }
        if (info.kind == FILE_LINK) {
            *error = TEXT("not found");
            return false;
        }
        has_segment = true;
    }
    if (!has_segment) {
        *error = TEXT("not found");
        return false;
    }
    struct slice canon_target = {};
    if (!path_canonical(joined, &canon_target, &io)) {
        *error = io.text;
        return false;
    }
    if (!path_starts_with(canon_target, canon_base)) {
        *error = TEXT("not found");
        return false;
    }
    struct u8_list content = {};
    if (!file_read(canon_target, &content, &io)) {
        *error = io.text;
        return false;
    }
    *bytes = text_of_bytes(content);
    return true;
}

static bool retained_script(const struct dev_active *active, uint32_t count, struct slice raw_path,
                            struct dev_response *out) {
    struct slice hash = {};
    if (!slice_strip_prefix(raw_path, TEXT("/regions/"), &hash))
        return false;
    if (!slice_strip_suffix(hash, TEXT(".js"), &hash) || hash.length != 43)
        return false;
    for (uint32_t i = 0; i < hash.length; i++) {
        char c = hash.at[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
              || c == '-' || c == '_'))
            return false;
    }
    for (uint32_t i = count; i > 0; i--) {
        struct slice dir = active->retained.at[i - 1];
        struct slice bytes = {};
        struct slice error = {};
        if (!open_confined(dir, slice_from(raw_path, 1), &bytes, &error))
            continue;
        struct u8_x32 digest = sha256(bytes);
        struct slice encoded = base64_text((struct slice){(const char *)digest.at, sizeof digest.at},
                                           BASE64_WEB_BARE);
        if (!slice_equal(encoded, hash))
            continue;
        *out = (struct dev_response){.status = 200, .kind = javascript_kind(),
                                     .inline_body = true, .body = bytes};
        return true;
    }
    return false;
}

static bool match_pattern_route(const struct dev_route_list *routes, struct slice path,
                                struct dev_route *matching) {
    struct slice_list path_parts = {};
    EACH (part, slice_split(path, TEXT("/")))
        if (part->length)
            PUSH(&path_parts, *part);
    EACH (route, *routes) {
        if (!slice_contains(route->pattern, TEXT(":")))
            continue;
        struct slice_list expected = {};
        EACH (part, slice_split(route->pattern, TEXT("/")))
            if (part->length)
                PUSH(&expected, *part);
        if (expected.count != path_parts.count)
            continue;
        bool ok = true;
        for (uint32_t i = 0; i < expected.count && ok; i++) {
            if (slice_starts(expected.at[i], TEXT(":")))
                continue;
            ok = slice_equal(expected.at[i], path_parts.at[i]);
        }
        if (ok) {
            *matching = *route;
            return true;
        }
    }
    return false;
}

static bool fixed_target(void *context, struct slice name, struct slice *out,
                         struct model_refusal *error) {
    (void)name;
    (void)error;
    *out = *(struct slice *)context;
    return true;
}

static struct slice redirect_location(const struct dev_route *route, struct slice raw_target,
                                      struct slice target) {
    struct redirect_redirect_list rules = {};
    struct redirect_redirect rule = {.from_pattern = route->pattern, .to_route = target,
                                     .status = route->status};
    EACH (pair, slice_split(route->param_map, TEXT(","))) {
        uint32_t eq = slice_find(*pair, TEXT("="), 0);
        if (eq == NONE)
            continue;
        PUSH(&rule.param_map,
             ((struct slice_slice_pair){slice_to(*pair, eq), slice_from(*pair, eq + 1)}));
    }
    PUSH(&rules, rule);
    struct slice_u16_option_pair result = {};
    struct model_refusal refusal = {};
    if (!redirect_table_rewrite(rules, raw_target, fixed_target, &target, &result, &refusal))
        return (struct slice){};
    return result.first;
}

static bool serve_row(const struct dev_route *route, const struct dev_active *active,
                      struct slice raw_target, struct dev_response *out, struct slice *error) {
    if (route->has_redirect) {
        struct slice location = redirect_location(route, raw_target, route->redirect);
        if (!location.length) {
            *error = TEXT("not found");
            return false;
        }
        *out = (struct dev_response){.status = route->has_status ? route->status : 308,
                                     .location = location};
        return true;
    }
    if (!route->has_document || !active->retained.count) {
        *error = TEXT("not found");
        return false;
    }
    struct slice dir = active->retained.at[active->retained.count - 1];
    struct slice bytes = {};
    if (!open_confined(dir, route->document, &bytes, error))
        return false;
    *out = (struct dev_response){.status = route->has_status ? route->status : 200,
                                 .kind = content_type_for(route->document),
                                 .inline_body = true, .body = bytes};
    return true;
}

static bool serve_file(const struct dev_active *active, struct slice name, uint16_t status,
                       struct dev_response *out, struct slice *error) {
    if (!active->retained.count) {
        *error = TEXT("not found");
        return false;
    }
    struct slice dir = active->retained.at[active->retained.count - 1];
    struct slice bytes = {};
    if (!open_confined(dir, name, &bytes, error))
        return false;
    *out = (struct dev_response){.status = status, .kind = content_type_for(name),
                                 .inline_body = true, .body = bytes};
    return true;
}

static bool resolve_request(const struct dev_active *active, struct slice raw_target,
                            struct dev_response *out, struct slice *error) {
    if (retained_script(active, active->retained.count, raw_target, out))
        return true;
    if (active->has_error) {
        *out = (struct dev_response){.status = 500, .kind = html_kind(),
                                     .inline_body = true, .body = active->error_html};
        return true;
    }
    if (!active->retained.count) {
        *out = (struct dev_response){.status = 503, .kind = text_kind(),
                                     .inline_body = true, .body = TEXT("Building...")};
        return true;
    }
    uint32_t q = slice_find(raw_target, TEXT("?"), 0);
    struct slice raw_path = q == NONE ? raw_target : slice_to(raw_target, q);
    EACH (route, active->routes) {
        if (slice_equal(route->pattern, raw_path)
            && serve_row(route, active, raw_target, out, error))
            return true;
    }
    struct slice start = raw_path;
    if (start.length && start.at[0] == '/')
        start = slice_from(start, 1);
    struct slice decoded = url_decode_url(start, false);
    struct slice rel = decoded.length ? decoded : TEXT("index.html");
    struct slice_option ext = path_extension(rel);
    bool html = ext.some && (equal_ci(ext.value, TEXT("html")) || equal_ci(ext.value, TEXT("htm")));
    bool escaped_slash = slice_contains(raw_path, TEXT("%2F"))
                         || slice_contains(raw_path, TEXT("%2f"));
    struct slice scratch = {};
    struct dev_route matching = {};
    bool has_pattern = match_pattern_route(&active->routes, raw_path, &matching);
    uint32_t previous_count = active->retained.count > 1 ? active->retained.count - 1 : 0;
    bool direct_ok = serve_file(active, rel, 200, out, &scratch)
                     || retained_script(active, previous_count, raw_path, out);
    struct dev_response pattern_response = {};
    bool pattern_ok = has_pattern
                      && serve_row(&matching, active, raw_target, &pattern_response, &scratch);
    bool chosen = false;
    if (html || escaped_slash) {
        if (pattern_ok) {
            *out = pattern_response;
            chosen = true;
        } else if (direct_ok) {
            chosen = true;
        }
    } else {
        if (direct_ok) {
            chosen = true;
        } else if (pattern_ok) {
            *out = pattern_response;
            chosen = true;
        }
    }
    if (chosen)
        return true;
    struct slice trimmed = rel;
    while (trimmed.length && trimmed.at[trimmed.length - 1] == '/')
        trimmed.length--;
    if (serve_file(active, format("{}/index.html", trimmed), 200, out, error))
        return true;
    if (serve_file(active, TEXT("404.html"), 404, out, error))
        return true;
    *out = (struct dev_response){
        .status = 404, .kind = html_kind(), .inline_body = true,
        .body = TEXT("<!doctype html><html><body><h1>404 Not Found</h1></body></html>")};
    return true;
}

static bool parse_decimal(struct slice text, uint64_t *out) {
    if (!text.length)
        return false;
    uint64_t value = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        char c = text.at[i];
        if (c < '0' || c > '9')
            return false;
        uint64_t digit = (uint64_t)(c - '0');
        if (value > (UINT64_MAX - digit) / 10) {
            value = UINT64_MAX;
            continue;
        }
        value = value * 10 + digit;
    }
    *out = value;
    return true;
}

// Ignores malformed and multipart ranges. An empty span is unsatisfiable.
static bool byte_range(struct slice value, uint64_t size, uint64_t *start, uint64_t *end,
                       bool *empty) {
    uint32_t eq = slice_find(value, TEXT("="), 0);
    if (eq == NONE || !equal_ci(slice_to(value, eq), TEXT("bytes")))
        return false;
    struct slice bounds = slice_from(value, eq + 1);
    uint32_t dash = slice_find(bounds, TEXT("-"), 0);
    if (dash == NONE)
        return false;
    struct slice first = slice_to(bounds, dash), last = slice_from(bounds, dash + 1);
    if (slice_contains(last, TEXT("-")))
        return false;
    if (!first.length && !last.length)
        return false;
    uint64_t a = 0, b = 0;
    if (!first.length) {
        if (!parse_decimal(last, &b))
            return false;
        *start = b >= size ? 0 : size - b;
        *end = size;
    } else {
        if (!parse_decimal(first, &a))
            return false;
        *start = a;
        if (!last.length) {
            *end = size;
        } else {
            if (!parse_decimal(last, &b))
                return false;
            uint64_t one_past = b == UINT64_MAX ? UINT64_MAX : b + 1;
            *end = one_past < size ? one_past : size;
        }
    }
    *empty = *start >= size || *end <= *start;
    if (*end < *start)
        *end = *start;
    return true;
}

static struct slice inject_reload_body(struct slice body, struct slice script) {
    struct slice tag = TEXT("</body>");
    uint32_t at = body.length;
    for (uint32_t i = body.length; i >= tag.length; i--) {
        uint32_t start = i - tag.length;
        if (memcmp(body.at + start, tag.at, tag.length) == 0) {
            at = start;
            break;
        }
    }
    struct builder out = {};
    put(&out, slice_range(body, 0, at));
    put(&out, script);
    put(&out, slice_from(body, at));
    return built(&out);
}

static void serve_connection(struct dev_connection *connection) {
    socket_descriptor fd = connection->fd;
    uint16_t port = connection->port;
    struct dev_publication *publication = connection->state;
    uint16_t status = 0;
    struct slice error = {};
    struct dev_request request = {};
    if (!parse_request(fd, port, publication->lan, &request, &status, &error)) {
        write_text_response(fd, status, error, false);
        finish_connection(fd);
        return;
    }
    struct slice raw_target = request.target;
    uint32_t q = slice_find(raw_target, TEXT("?"), 0);
    struct slice path = q == NONE ? raw_target : slice_to(raw_target, q);
    struct slice previous = q == NONE ? (struct slice){} : slice_from(raw_target, q + 1);
    bool version = slice_equal(path, TEXT("/__exact_dev/version"));
    struct dev_active *active = nullptr;
    mutex_lock(publication->lock);
    if (version && !request.head) {
        int64_t deadline = clock_monotonic() + 400000000LL;
        while (slice_equal(publication->active->revision, previous)) {
            int64_t now = clock_monotonic();
            if (now >= deadline)
                break;
            condition_wait_for(publication->changed, publication->lock, deadline - now);
        }
    }
    active = publication->active;
    mutex_unlock(publication->lock);
    if (version) {
        write_text_response(fd, 200, active->revision, request.head);
        finish_connection(fd);
        return;
    }
    struct dev_response response = {};
    struct slice resolve_error = {};
    resolve_request(active, raw_target, &response, &resolve_error);
    if (response.location.length) {
        bool invalid = false;
        for (uint32_t i = 0; i < response.location.length; i++) {
            unsigned char c = (unsigned char)response.location.at[i];
            if (c < 0x20 || c == 0x7f)
                invalid = true;
        }
        if (invalid) {
            write_text_response(fd, 500, TEXT("Invalid redirect location"), request.head);
            finish_connection(fd);
            return;
        }
        struct slice extra = format("Location: {}\r\n", response.location);
        write_headers(fd, response.status, text_kind(), 0, extra);
        finish_connection(fd);
        return;
    }
    struct slice body = response.inline_body ? response.body : (struct slice){};
    if (slice_equal(response.kind, html_kind())) {
        struct slice script = reload_script(active->revision);
        struct slice injected = inject_reload_body(body, script);
        write_headers(fd, response.status, response.kind, injected.length, (struct slice){});
        if (!request.head)
            send_all(fd, injected);
        finish_connection(fd);
        return;
    }
    uint64_t size = body.length;
    uint64_t start = 0, end = size;
    bool empty = false;
    bool ranged = request.has_range && response.status == 200
                  && byte_range(request.range, size, &start, &end, &empty);
    struct slice accept = response.status == 200 ? TEXT("Accept-Ranges: bytes\r\n")
                                                 : (struct slice){};
    if (ranged && empty) {
        struct slice extra = format("{}Content-Range: bytes */{}\r\n", accept, size);
        write_headers(fd, 416, response.kind, 0, extra);
        finish_connection(fd);
        return;
    }
    uint16_t out_status = response.status;
    uint64_t length = size;
    struct slice extra = accept;
    if (ranged) {
        length = end - start;
        out_status = 206;
        extra = format("{}Content-Range: bytes {}-{}/{}\r\n", accept, start, end - 1, size);
    }
    write_headers(fd, out_status, response.kind, length, extra);
    if (!request.head)
        send_all(fd, slice_range(body, (uint32_t)start, (uint32_t)end));
    finish_connection(fd);
}

static void *connection_thread(void *raw) {
    struct dev_connection *connection = raw;
    struct arena *arena = arena_begin();
    serve_connection(connection);
    mutex_lock(connection->state->lock);
    connection->state->connections--;
    condition_broadcast(connection->state->changed);
    mutex_unlock(connection->state->lock);
    arena_end(arena);
    return nullptr;
}

static void *server_thread(void *raw) {
    struct dev_server *server = raw;
    for (;;) {
        enum socket_ready ready = SOCKET_TIMED_OUT;
        struct file_error io = {};
        if (!socket_wait(server->listener, false, server->stop[0], -1, &ready, &io))
            break;
        if (ready == SOCKET_STOPPED)
            break;
        if (ready != SOCKET_READY)
            continue;
        socket_descriptor fd = SOCKET_NONE;
        struct socket_address peer = {};
        if (!tcp_accept(server->listener, &fd, &peer, &io))
            continue;
        mutex_lock(server->state->lock);
        if (server->state->connections >= DEV_MAX_CONNECTIONS) {
            mutex_unlock(server->state->lock);
            socket_close(fd);
            continue;
        }
        server->state->connections++;
        mutex_unlock(server->state->lock);
        socket_nonblocking(fd, false, nullptr);
        struct dev_connection *connection = NEW(struct dev_connection);
        *connection = (struct dev_connection){.fd = fd, .port = server->port,
                                              .state = server->state};
        struct thread *thread = nullptr;
        if (!thread_spawn(TEXT("exact-dev-connection"), 0, connection_thread, connection, &thread,
                          &io)) {
            socket_close(fd);
            mutex_lock(server->state->lock);
            server->state->connections--;
            condition_broadcast(server->state->changed);
            mutex_unlock(server->state->lock);
            continue;
        }
        thread_detach(thread);
    }
    return nullptr;
}

static bool same_tree(struct slice a, struct slice b) {
    struct file_information info_a = {}, info_b = {};
    bool is_a = file_status(a, &info_a, nullptr), is_b = file_status(b, &info_b, nullptr);
    if (!is_a || !is_b)
        return false;
    if (info_a.kind == FILE_DIRECTORY && info_b.kind == FILE_DIRECTORY) {
        struct directory_entry_list left = {}, right = {};
        if (!directory_entries(a, &left, nullptr) || !directory_entries(b, &right, nullptr))
            return false;
        if (left.count != right.count)
            return false;
        for (uint32_t i = 0; i < left.count; i++) {
            bool found = false;
            for (uint32_t j = 0; j < right.count; j++)
                if (slice_equal(left.at[i].name, right.at[j].name))
                    found = true;
            if (!found || !same_tree(left.at[i].path, path_join(b, left.at[i].name)))
                return false;
        }
        return true;
    }
    if (info_a.kind != FILE_REGULAR || info_b.kind != FILE_REGULAR)
        return info_a.kind == info_b.kind;
    struct u8_list left = {}, right = {};
    if (!file_read(a, &left, nullptr) || !file_read(b, &right, nullptr))
        return false;
    return left.count == right.count && (!left.count || memcmp(left.at, right.at, left.count) == 0);
}

static bool read_routes(struct slice dir, struct dev_route_list *out) {
    struct slice text = {};
    if (!file_read_text(path_join(dir, TEXT("routes.json")), &text, nullptr))
        return false;
    struct json value = {};
    struct slice parse_error = {};
    if (!json_parse(text, &value, &parse_error))
        return false;
    if (value.kind == JSON_ARRAY) {
        EACH (item, value.array) {
            if (item->kind != JSON_OBJECT)
                continue;
            const struct json *pattern = json_get(item, TEXT("pattern"));
            if (!pattern)
                pattern = json_get(item, TEXT("url"));
            if (!pattern || pattern->kind != JSON_STRING)
                continue;
            const struct json *document = json_get(item, TEXT("document"));
            const struct json *redirect = json_get(item, TEXT("redirect"));
            bool has_doc = document && document->kind == JSON_STRING;
            bool has_red = redirect && redirect->kind == JSON_STRING;
            if (!has_doc && !has_red)
                continue;
            struct dev_route route = {.pattern = pattern->string};
            if (has_doc) {
                route.has_document = true;
                route.document = document->string;
            }
            if (has_red) {
                route.has_redirect = true;
                route.redirect = redirect->string;
            }
            const struct json *map = json_get(item, TEXT("param_map"));
            if (map && map->kind == JSON_STRING)
                route.param_map = map->string;
            const struct json *status = json_get(item, TEXT("status"));
            if (status && status->kind == JSON_UNSIGNED) {
                route.has_status = true;
                route.status = (uint16_t)status->whole;
            } else if (status && status->kind == JSON_SIGNED && status->negative >= 0) {
                route.has_status = true;
                route.status = (uint16_t)status->negative;
            }
            PUSH(out, route);
        }
        return true;
    }
    if (value.kind == JSON_OBJECT) {
        EACH (entry, value.object) {
            if (entry->value.kind != JSON_STRING)
                continue;
            PUSH(out, ((struct dev_route){.pattern = entry->key, .has_document = true,
                                          .document = entry->value.string}));
        }
        return true;
    }
    return false;
}

static bool slice_list_same(const struct slice_list *a, const struct slice_list *b) {
    if (a->count != b->count)
        return false;
    for (uint32_t i = 0; i < a->count; i++)
        if (!slice_equal(a->at[i], b->at[i]))
            return false;
    return true;
}

static struct slice summary_text(const struct web_build *build, struct slice error) {
    if (!build->findings.count)
        return error.length ? error : TEXT("web build failed");
    struct builder text = {};
    EACH (finding, build->findings) {
        if (text.length)
            put(&text, TEXT("\n\n"));
        put(&text, cli_render_diagnostic(finding, 0));
    }
    return built(&text);
}

static struct dev_build_outcome publish(struct dev_server *server, bool force) {
    server->generation++;
    uint64_t generation = server->generation;
    struct slice revision = format("{}-{}", server->run_id, generation);
    struct slice out = path_join(server->run_root, format("gen-{}", generation));
    struct web_recording recording = {.development = true};
    struct web_build build = {.recording = &recording};
    struct slice error = {};
    bool compiled = web_compile_site(path_join(server->app, TEXT("app.contract")), &build, &error);
    bool passed = compiled && !build.environment_error;
    struct slice summary = {};
    struct slice_list warnings = {};
    if (!passed) {
        summary = summary_text(&build, error);
        directory_remove_all(out, nullptr);
    } else if (!web_publish_new(out, build.files, &error)) {
        passed = false;
        summary = error;
    } else {
        EACH (warning, build.layout_warnings)
            PUSH(&warnings, format("warning: {}", *warning));
    }
    struct slice_list source_paths = {};
    EACH (input, recording.inputs) {
        if (!input->key.length || input->key.at[0] == '\0')
            continue;
        struct slice path = path_is_absolute(input->key) ? input->key
                                                         : path_join(server->app, input->key);
        if (path_is_file(path))
            PUSH(&source_paths, path);
    }
    struct dev_publication *state = server->state;
    mutex_lock(state->lock);
    struct dev_active *active = state->active;
    struct dev_active *next = NEW(struct dev_active);
    *next = (struct dev_active){.revision = revision, .retained = active->retained};
    bool same = false;
    if (passed) {
        same = active->retained.count && !active->has_error
               && same_tree(active->retained.at[active->retained.count - 1], out);
    } else {
        next->has_error = true;
        next->error_html = render_error_page(summary);
        same = active->has_error && slice_equal(next->error_html, active->error_html);
    }
    bool repeated = same && !force && slice_list_same(&warnings, &server->warnings);
    server->warnings = warnings;
    if (passed) {
        if (same && !force) {
            if (server->has_unshown)
                directory_remove_all(server->unshown, nullptr);
            server->unshown = out;
            server->has_unshown = true;
        } else if (server->has_unshown) {
            directory_remove_all(server->unshown, nullptr);
            server->has_unshown = false;
        }
    }
    struct slice expired = {};
    bool has_expired = false;
    if (same && !force) {
        next->revision = active->revision;
    } else {
        if (passed) {
            read_routes(out, &next->routes);
            PUSH(&next->retained, out);
            if (next->retained.count > 2) {
                expired = next->retained.at[0];
                has_expired = true;
                memmove(next->retained.at, next->retained.at + 1,
                        (next->retained.count - 1) * sizeof *next->retained.at);
                next->retained.count--;
            }
        }
        state->active = next;
        condition_broadcast(state->changed);
    }
    mutex_unlock(state->lock);
    if (has_expired)
        directory_remove_all(expired, nullptr);
    return (struct dev_build_outcome){.source_paths = source_paths,
                                      .passed = passed, .revision = revision,
                                      .summary = summary, .warnings = warnings,
                                      .repeated = repeated};
}

static struct slice dev_cache(struct slice app, struct slice host) {
    EACH (ancestor, path_ancestors(app)) {
        struct slice_option name = path_file_name(*ancestor);
        if (!name.some || !slice_equal(name.value, TEXT("apps")))
            continue;
        struct slice_option root_option = path_parent(*ancestor);
        if (!root_option.some)
            continue;
        struct slice root = root_option.value;
        if (!path_is_file(path_join(root, TEXT("loop/tables/units.toml")))
            || !path_is_file(path_join(root, TEXT("cli/tables/operations.toml"))))
            continue;
        struct slice_option relative = path_strip_prefix(app, root);
        if (relative.some)
            return path_join(path_join(path_join(root, TEXT("target")), host),
                             path_join(relative.value, TEXT("host")));
    }
    return path_join(path_join(app, TEXT(".exact")), host);
}

static struct slice run_id(void) {
    int64_t now_ms = clock_now() / 1000000;
    return format("{}-{}", (uint64_t)process_id(), (int64_t)now_ms);
}

static void prune_stale_runs(struct slice root) {
    struct directory_entry_list entries = {};
    if (!directory_entries(root, &entries, nullptr))
        return;
    uint32_t own = process_id();
    for (uint32_t i = 0; i < entries.count; i++) {
        struct slice name = entries.at[i].name, rest = {};
        if (!slice_strip_prefix(name, TEXT("run-"), &rest))
            continue;
        uint32_t dash = slice_find(rest, TEXT("-"), 0);
        if (dash == NONE)
            continue;
        int64_t pid = 0;
        if (!slice_i64(slice_to(rest, dash), &pid) || pid <= 0 || (uint32_t)pid == own)
            continue;
        struct file_information st = {};
        if (entries.at[i].kind == FILE_DIRECTORY && file_status(entries.at[i].path, &st, nullptr)
            && clock_now() - st.modified > 3600000000000LL)
            directory_remove_all(entries.at[i].path, nullptr);
    }
}

struct dev_server *dev_server_bind(struct slice app, int64_t port, bool has_port, bool lan,
                                   struct slice *error) {
    struct ip_address address = {.version = IP_V4, .bytes = {lan ? 0 : 127, 0, 0, lan ? 0 : 1}};
    socket_descriptor listener = SOCKET_NONE;
    struct socket_address bound_address = {};
    struct file_error io = {};
    if (has_port) {
        if (!tcp_listen(socket_address_new(address, (uint16_t)port), &listener, &io)) {
            *error = format("cannot bind {}:{}: {}", lan ? TEXT("0.0.0.0") : TEXT("127.0.0.1"),
                            (uint64_t)port, io.text);
            return nullptr;
        }
    } else {
        bool found = false;
        for (uint32_t candidate = 8765; candidate <= 8864; candidate++)
            if (tcp_listen(socket_address_new(address, (uint16_t)candidate), &listener, &io)) {
                found = true;
                break;
            }
        if (!found) {
            *error = format("no free port on {} in 8765..=8864: {}",
                            lan ? TEXT("0.0.0.0") : TEXT("127.0.0.1"), io.text);
            return nullptr;
        }
    }
    socket_nonblocking(listener, true, nullptr);
    if (!socket_local_address(listener, &bound_address, &io)) {
        *error = format("read bound address: {}", io.text);
        socket_close(listener);
        return nullptr;
    }
    socket_descriptor stop[2] = {SOCKET_NONE, SOCKET_NONE};
    if (!socket_pair(stop, &io)) {
        *error = format("create shutdown pair: {}", io.text);
        socket_close(listener);
        return nullptr;
    }
    struct dev_server *server = NEW(struct dev_server);
    struct slice id = run_id();
    struct slice web_root = dev_cache(app, TEXT("dev-web"));
    prune_stale_runs(web_root);
    struct slice run_root = path_join(web_root, format("run-{}", id));
    if (!directory_make_all(run_root, &io)) {
        *error = format("create {}: {}", run_root, io.text);
        socket_close(listener);
        socket_close(stop[0]);
        socket_close(stop[1]);
        return nullptr;
    }
    struct dev_publication *state = NEW(struct dev_publication);
    state->lock = mutex_new();
    state->changed = condition_new();
    state->lan = lan;
    state->active = NEW(struct dev_active);
    state->active->revision = format("{}-0", id);
    *server = (struct dev_server){.app = app, .run_id = id, .run_root = run_root,
                                  .port = bound_address.port, .state = state,
                                  .listener = listener, .stop = {stop[0], stop[1]}};
    struct thread *worker = nullptr;
    if (!thread_spawn(TEXT("exact-dev-server"), 0, server_thread, server, &worker, &io)) {
        *error = format("start dev server: {}", io.text);
        socket_close(listener);
        socket_close(stop[0]);
        socket_close(stop[1]);
        return nullptr;
    }
    server->worker = worker;
    return server;
}

struct slice dev_server_url(const struct dev_server *server) {
    return format("http://127.0.0.1:{}/", (uint64_t)server->port);
}

uint16_t dev_server_port(const struct dev_server *server) {
    return server->port;
}

uint64_t dev_server_rebuilds(const struct dev_server *server) {
    return server->generation;
}

struct dev_build_outcome dev_server_rebuild(struct dev_server *server) {
    return publish(server, true);
}

struct dev_build_outcome dev_server_refresh(struct dev_server *server) {
    return publish(server, false);
}

void dev_server_shutdown(struct dev_server *server) {
    if (!server)
        return;
    socket_close(server->stop[1]);
    server->stop[1] = SOCKET_NONE;
    if (server->worker) {
        thread_join(server->worker);
        server->worker = nullptr;
    }
    mutex_lock(server->state->lock);
    while (server->state->connections)
        condition_wait(server->state->changed, server->state->lock);
    mutex_unlock(server->state->lock);
    if (server->listener != SOCKET_NONE) {
        socket_close(server->listener);
        server->listener = SOCKET_NONE;
    }
    if (server->stop[0] != SOCKET_NONE) {
        socket_close(server->stop[0]);
        server->stop[0] = SOCKET_NONE;
    }
    if (server->has_unshown) {
        directory_remove_all(server->unshown, nullptr);
        server->has_unshown = false;
    }
    if (server->run_root.length)
        directory_remove_all(server->run_root, nullptr);
}
