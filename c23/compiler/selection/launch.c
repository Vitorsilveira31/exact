// EXLS v1 launch asset (LLP 1240.002 D3).
#include "assets.h"
#include "launch.h"
#include "../base/file.h"

struct u32_option launch_resource_id(const struct plan *plan, struct slice name);
struct api_work_unit_option launch_resolve_with(const struct plan *plan, const struct launch_row_slice *row,
                                                const struct route_entry *entry, struct slice_list params,
                                                struct size_option route_idx);

static bool literal(const struct launch_set_launch *term) {
    switch (term->kind) {
    case LAUNCH_SET_LAUNCH_LITERAL:
        return true;
    case LAUNCH_SET_LAUNCH_OPT_SOME:
        return literal(term->opt_some);
    case LAUNCH_SET_LAUNCH_RECORD:
        EACH (field, term->record)
            if (!literal(&field->second))
                return false;
        return true;
    default:
        return false;
    }
}

static bool safe_before_url(const struct plan *plan, const struct launch_row_slice *row) {
    if (row->gate.kind != LAUNCH_SET_LAUNCH_LITERAL || row->gate.literal.kind != PLAN_VALUE_BOOL
        || !row->gate.literal.bool_)
        return false;
    EACH (arg, row->args)
        if (!literal(&arg->second))
            return false;
    if (!plan->route_guards.count)
        return true;
    struct u32_option resource = launch_resource_id(plan, row->resource);
    if (!resource.some)
        return false;
    // Each guarded route must allow the resource in at least one of its guards.
    bool *allowed = allocate(plan->routes.count * sizeof(*allowed));
    EACH (guard, plan->route_guards) {
        if (guard->route >= plan->routes.count)
            return false;
        if (allowed[guard->route])
            continue;
        EACH (id, plan_route_guard_resource_ids(plan, guard)) {
            if (*id == resource.value) {
                allowed[guard->route] = true;
                break;
            }
        }
    }
    EACH (guard, plan->route_guards)
        if (!allowed[guard->route])
            return false;
    return true;
}

static bool streamed(struct slice_list streams, struct slice resource) {
    EACH (line, streams) {
        uint32_t end = slice_find(*line, TEXT(" "), 0);
        if (slice_equal(resource, end == NONE ? *line : slice_to(*line, end)))
            return true;
    }
    return false;
}

static bool valid_port(struct slice port) {
    uint32_t value = 0;
    for (uint32_t i = 0; i < port.length; i++) {
        if (!is_ascii_digit(port.at[i]))
            return false;
        value = value * 10 + (port.at[i] - '0');
        if (value > UINT16_MAX)
            return false;
    }
    return port.length != 0;
}

// The encoder admits cleartext HTTP. Each host applies its cleartext policy on decode.
static bool allowed_url(struct slice url, bool allow_cleartext) {
    for (uint32_t i = 0; i < url.length; i++) {
        uint8_t byte = (uint8_t)url.at[i];
        if (byte <= ' ' || byte == 127 || byte == '\\')
            return false;
    }
    struct slice scheme, rest;
    if (!slice_split_once(url, TEXT("://"), &scheme, &rest)
        || !(slice_is_ignore_case(scheme, "https") || slice_is_ignore_case(scheme, "http")))
        return false;
    uint32_t end = 0;
    while (end < rest.length && rest.at[end] != '/' && rest.at[end] != '?' && rest.at[end] != '#')
        end++;
    struct slice authority = slice_to(rest, end);
    if (!authority.length || slice_contains(authority, TEXT("@")))
        return false;
    struct slice host, port;
    if (authority.at[0] == '[') {
        struct slice suffix;
        if (!slice_split_once(slice_from(authority, 1), TEXT("]"), &host, &suffix) || !host.length)
            return false;
        if (suffix.length && (!slice_strip_prefix(suffix, TEXT(":"), &port) || !valid_port(port)))
            return false;
    } else {
        if (slice_contains(authority, TEXT("[")) || slice_contains(authority, TEXT("]")))
            return false;
        if (!slice_split_once(authority, TEXT(":"), &host, &port))
            host = authority;
        else if (!host.length || !valid_port(port))
            return false;
    }
    if (allow_cleartext || slice_is_ignore_case(scheme, "https"))
        return true;
    host = slice_trim_end_of(host, TEXT("."));
    return slice_is_ignore_case(host, "localhost") || slice_in(host, "127.0.0.1", "::1");
}

static bool forbidden_header(struct slice name) {
    struct slice lower = slice_ascii_lower(name);
    return slice_starts(lower, TEXT("proxy-")) || slice_starts(lower, TEXT("sec-"))
           || slice_in(lower, "connection", "content-length", "cookie", "host", "keep-alive", "origin",
                       "referer", "set-cookie", "te", "trailer", "transfer-encoding", "upgrade", "via");
}

bool exls_validate_request(const struct api_work_unit *request, bool allow_cleartext, struct slice *error) {
    if (!slice_in(request->method, "GET", "POST")) {
        *error = format("exls.method: unsupported method {:?}", request->method);
        return false;
    }
    if (!allowed_url(request->url, allow_cleartext)) {
        *error = format("exls.url: refused url {:?}", request->url);
        return false;
    }
    if (request->headers.count > EXLS_MAX_HEADERS) {
        *error = format("exls.headers: {} exceeds cap {}", request->headers.count, EXLS_MAX_HEADERS);
        return false;
    }
    EACH (header, request->headers) {
        struct slice name = header->first, value = header->second;
        if (!fetches_token(name)) {
            *error = format("exls.header-name: invalid token {:?}", name);
            return false;
        }
        if (slice_contains(value, TEXT("\0")) || slice_contains(value, TEXT("\r")) || slice_contains(value, TEXT("\n"))) {
            *error = format("exls.header-value: CR/LF/NUL refused in header {:?}", name);
            return false;
        }
        if (forbidden_header(name)) {
            *error = format("exls.header-forbidden: {:?}", name);
            return false;
        }
    }
    if (request->body.count > EXLS_MAX_BODY) {
        *error = format("exls.body: {} bytes exceeds cap {}", request->body.count, EXLS_MAX_BODY);
        return false;
    }
    return true;
}

static void write16(struct builder *out, uint16_t value) {
    put_byte(out, (char)value);
    put_byte(out, (char)(value >> 8));
}

static void write32(struct builder *out, uint32_t value) {
    write16(out, (uint16_t)value);
    write16(out, (uint16_t)(value >> 16));
}

static void write_text(struct builder *out, struct slice text) {
    write16(out, (uint16_t)text.length);
    put(out, text);
}

static struct u8_list encode(struct u8_list bytes, uint16_t flags, struct api_work_unit_u32_pair_list rows) {
    uint64_t size = EXLS_HEADER_BYTES;
    EACH (row, rows) {
        const struct api_work_unit *request = &row->first;
        size += 9ull + request->method.length + request->url.length + request->body.count;
        if (flags & EXLS_HAS_LIMITS)
            size += 4;
        EACH (header, request->headers)
            size += 4ull + header->first.length + header->second.length;
    }
    // If the whole set cannot fit, defer every request to resolution at the launch URL.
    if (size > EXLS_MAX_BYTES || rows.count > LAUNCH_ROWS) {
        rows.count = 0;
        flags |= EXLS_HAS_ROUTE_DEPENDENT;
    }
    struct builder out = {};
    put(&out, TEXT("EXLS"));
    write16(&out, EXLS_VERSION);
    write16(&out, flags);
    struct u8_x32 digest = exls_sha256_bytes(bytes);
    put(&out, (struct slice){(const char *)digest.at, 8});
    put_byte(&out, (char)rows.count);
    EACH (row, rows) {
        const struct api_work_unit *request = &row->first;
        write_text(&out, request->method);
        write_text(&out, request->url);
        put_byte(&out, (char)request->headers.count);
        EACH (header, request->headers) {
            write_text(&out, header->first);
            write_text(&out, header->second);
        }
        write32(&out, request->body.count);
        put(&out, text_of_bytes(request->body));
        if (flags & EXLS_HAS_LIMITS)
            write32(&out, row->second);
    }
    return bytes_of_text(built(&out));
}

struct u8_list selected_launch(const struct plan *plan, struct u8_list bytes, struct slice streams) {
    struct launch_set_slice set = launch_set_slice_derive(plan);
    if (!set.rows.count)
        return (struct u8_list){};
    uint16_t flags = plan->route_guards.count ? EXLS_HAS_ROUTE_GUARDS : 0;
    struct api_work_unit_u32_pair_list rows = {};
    struct route_entry_option_slice_list_size_option_triple_option top = launch_top(plan, TEXT("/"));
    if (top.some) {
        struct slice_list lines = slice_lines(streams);
        const struct route_entry *entry = top.value.first.some ? &top.value.first.value : nullptr;
        EACH (row, set.rows) {
            if (streamed(lines, row->resource) || !safe_before_url(plan, row))
                continue;
            struct api_work_unit_option request =
                launch_resolve_with(plan, row, entry, top.value.second, top.value.third);
            struct slice error;
            if (!request.some || !exls_validate_request(&request.value, true, &error))
                continue;
            struct u32_option timeout = plan_timeout_named(plan, row->source);
            uint32_t limit = timeout.some ? timeout.value : 0;
            if (limit)
                flags |= EXLS_HAS_LIMITS;
            PUSH(&rows, (struct api_work_unit_u32_pair){request.value, limit});
        }
    }
    if (rows.count != set.rows.count)
        flags |= EXLS_HAS_ROUTE_DEPENDENT;
    return encode(bytes, flags, rows);
}
