// The HTTP client of `exact`, over libcurl (Apple and Linux). It behaves as the ureq 3.5.2 agents do: no proxy,
// no redirect, no cookie, no decompression, HTTP/1.1, and a refusal only for a failed request, not for a status.
#ifndef _WIN32
// curl.h comes first: its printf attributes name `format`, which base.h defines as a macro.
#include <curl/curl.h>
#include "base.h"
#include "command.h"
#include <pthread.h>
#include <time.h>

// One option of a transfer; false when libcurl refuses it.
#define OPTION(curl, option, value) (curl_easy_setopt(curl, option, value) == CURLE_OK)

// ureq reads at most this many bytes of a reply's head (`max_response_header_size`) and parses at most this many
// header lines of one reply (`MAX_RESPONSE_HEADERS`).
#define MAX_HEAD_BYTES 65536
#define MAX_HEADER_LINES 128
// The longest address that the `http` crate accepts (`MAX_LEN`).
#define MAX_ADDRESS_LENGTH 65534

static pthread_once_t curl_once = PTHREAD_ONCE_INIT;

static void curl_start(void) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

// The state of a chunked body, as ureq-proto's Dechunker goes through it. A size line is at most 20 bytes before its
// CRLF; a chunk is followed by an empty CRLF; the last chunk is followed by trailer lines and an empty line.
// CHUNK_STUCK is a CRLF that ureq never finds: it reads no more of the body, and the body ends as truncated.
enum chunk_state : uint8_t { CHUNK_SIZE, CHUNK_DATA, CHUNK_CRLF, CHUNK_ENDING, CHUNK_ENDED, CHUNK_STUCK };
struct dechunker {
    enum chunk_state state;
    uint64_t left;          // of the data of the chunk
    uint32_t line_length;   // bytes of the size line, the CR included, counted without limit
    char line[21];          // the first of them
    uint32_t seen;          // bytes of the current CRLF or line
    uint8_t last;           // the byte before the current one
};

// What one transfer collects, and what its callbacks need to know.
struct transfer {
    struct u8_list *body;
    uint64_t limit_body, received, length, head_bytes;
    int64_t limit_reply_ns, sent_ns, head_ns;
    uint32_t head_lines;
    bool got_head, head_done, length_seen, bad_length, stopped, timed_out, refused;
    bool http10, chunked, body_broke, method_known, duplicate_host, head_request;
    enum request_failure refusal;    // what the reply's head broke
    enum request_failure body_failure; // what broke the body, when `body_broke`
    struct dechunker chunks;
    uint16_t status;
    struct slice_slice_pair_list *headers;
};

// An absolute http or https address, split as the `http` crate splits it: `scheme://[userinfo@]host[:port]target`.
struct address {
    struct slice userinfo, host, port, target;
    bool https;
    bool has_userinfo, has_port;
};

static int64_t monotonic_ns(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (int64_t)now.tv_sec * 1000000000 + now.tv_nsec;
}

// Nanoseconds as libcurl's milliseconds, rounded up.
static long milliseconds(int64_t ns) {
    return (long)(ns / 1000000 + (ns % 1000000 != 0));
}

// The value of a hex digit, or -1.
static int hex_value(uint8_t c) {
    if (is_ascii_digit(c)) return c - '0';
    c |= 0x20;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

// The size of a chunk from its size line, which holds the bytes before the CRLF: hex digits, optionally after a
// `+` sign, then any `;` extension. The line is trimmed of spaces and tabs, as ureq trims it.
static bool chunk_size(const char *line, uint32_t length, uint64_t *out) {
    uint32_t end = 0;
    while (end < length && line[end] != ';') end++;
    uint32_t start = 0;
    while (start < end && (line[start] == ' ' || line[start] == '\t')) start++;
    while (end > start && (line[end - 1] == ' ' || line[end - 1] == '\t')) end--;
    if (start < end && line[start] == '+') start++;
    if (start == end) return false;
    uint64_t value = 0;
    for (uint32_t i = start; i < end; i++) {
        int digit = hex_value((uint8_t)line[i]);
        if (digit < 0 || value > (UINT64_MAX - (uint64_t)digit) / 16) return false;
        value = value * 16 + (uint64_t)digit;
    }
    *out = value;
    return true;
}

// Ends the transfer after `used` bytes of the body: at its end, or where its framing breaks (`body_broke`). What came
// before is the body.
static size_t stop_body(struct transfer *t, size_t used) {
    t->stopped = true;
    return used;
}

// Feeds bytes of a chunked body to the dechunker, one at a time through its framing and in runs through its data.
// Returns how many bytes were used: fewer stops the transfer.
static size_t feed_chunks(struct transfer *t, const uint8_t *data, size_t n) {
    struct dechunker *d = &t->chunks;
    size_t i = 0;
    while (i < n) {
        if (d->state == CHUNK_DATA) {
            uint64_t room = t->limit_body - t->received;
            size_t take = n - i;
            if (take > d->left) take = (size_t)d->left;
            if (take > room) take = (size_t)room;
            EXTEND(t->body, ((struct u8_list){(uint8_t *)data + i, (uint32_t)take, (uint32_t)take}));
            i += take;
            t->received += take;
            d->left -= take;
            if (!d->left) {
                d->state = CHUNK_CRLF;
                d->seen = d->last = 0;
            }
            if (t->received == t->limit_body) return stop_body(t, i);
            continue;
        }
        uint8_t c = data[i++];
        bool lf = c == '\n' && d->last == '\r';
        if (d->state == CHUNK_SIZE) {
            if (lf) {
                uint64_t size = 0;
                bool long_line = d->line_length - 1 > 20;
                uint32_t text = d->line_length - 1 < 20 ? d->line_length - 1 : 20;
                if (long_line || !chunk_size(d->line, text, &size)) {
                    t->body_broke = true;
                    t->body_failure = REQUEST_PROTOCOL;
                    return stop_body(t, i);
                }
                d->line_length = 0;
                d->last = 0;
                d->state = size ? CHUNK_DATA : CHUNK_ENDING;
                d->left = size;
                d->seen = 0;
                continue;
            }
            if (d->line_length < 21) d->line[d->line_length] = (char)c;
            if (d->line_length < UINT32_MAX) d->line_length++;
            d->last = c;
        } else if (d->state == CHUNK_CRLF) {
            // ureq looks only at the first CR of the input. A CRLF at its start ends the chunk, a CRLF after other
            // bytes is a framing error, and a CR that is not followed by LF is never resolved.
            if (d->last == '\r') {
                if (c != '\n') {
                    d->state = CHUNK_STUCK;
                } else if (d->seen == 0) {
                    d->state = CHUNK_SIZE;
                    d->line_length = d->last = 0;
                } else {
                    t->body_broke = true;
                    t->body_failure = REQUEST_PROTOCOL;
                    return stop_body(t, i);
                }
            } else if (c == '\r') {
                d->last = c;
            } else {
                d->seen++;
            }
        } else if (d->state == CHUNK_ENDING) {
            if (lf && d->seen == 1) {
                d->state = CHUNK_ENDED;
                return stop_body(t, i);
            }
            d->seen = lf ? 0 : d->seen + 1;
            d->last = lf ? 0 : c;
        }
    }
    return n;
}

// The body is taken up to `limit_body`. Stopping there aborts the transfer, which is not an error.
static size_t on_body(char *data, size_t size, size_t count, void *user) {
    struct transfer *t = user;
    size_t n = size * count;
    if (t->chunked) return feed_chunks(t, (const uint8_t *)data, n);
    uint64_t room = t->limit_body - t->received;
    size_t take = n < room ? n : (size_t)room;
    EXTEND(t->body, ((struct u8_list){(uint8_t *)data, (uint32_t)take, (uint32_t)take}));
    t->received += take;
    if (take < n || t->received == t->limit_body) {
        t->stopped = true;
        return 0;
    }
    return n;
}

// The reply is refused: the transfer stops and the request fails with `failure`. The first refusal stays.
static void refuse(struct transfer *t, enum request_failure failure) {
    if (t->refused) return;
    t->refused = true;
    t->refusal = failure;
}

static bool all_digits(struct slice text) {
    if (!text.length) return false;
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_ascii_digit(text.at[i])) return false;
    return true;
}

// Whether a Transfer-Encoding value names `chunked`: its comma-separated elements, trimmed, compared without case.
static bool names_chunked(struct slice value) {
    EACH (part, slice_split(value, TEXT(",")))
        if (slice_equal_ignore_case(slice_trim_of(*part, TEXT(" \t")), TEXT("chunked"))) return true;
    return false;
}

// Whether the headers frame the body as chunked, as ureq reads them: any Transfer-Encoding that names `chunked`.
static bool chunked_headers(struct slice_slice_pair_list headers) {
    EACH (pair, headers)
        if (slice_equal(pair->first, TEXT("transfer-encoding")) && names_chunked(pair->second)) return true;
    return false;
}

// The status line, as httparse reads it: `HTTP/1.0` or `HTTP/1.1`, a space, three digits from 100 to 999, then a
// space or the end. A new status line starts a new head, so the headers of an earlier 1xx are dropped.
static void on_status_line(struct transfer *t, struct slice line) {
    bool version = slice_starts(line, TEXT("HTTP/1.0 ")) || slice_starts(line, TEXT("HTTP/1.1 "));
    struct slice code = version ? slice_range(line, 9, line.length) : TEXT("");
    uint16_t status = 0;
    bool three = code.length >= 3 && all_digits(slice_to(code, 3));
    if (!three || (code.length > 3 && code.at[3] != ' ') || !slice_u16(slice_to(code, 3), &status)
        || status < 100) {
        refuse(t, REQUEST_PROTOCOL);
        return;
    }
    t->http10 = slice_starts(line, TEXT("HTTP/1.0 "));
    t->headers->count = 0;
    t->head_lines = 0;
    t->length_seen = t->bad_length = false;
    t->length = 0;
    if (status < 200) return;
    t->status = status;
    t->got_head = true;
    t->head_ns = monotonic_ns();
}

// The value of a Content-Length line, as ureq-proto reads it: a list of equal decimal numbers. Anything else refuses
// the reply before its body.
static void check_length(struct transfer *t, struct slice value) {
    EACH (part, slice_split(value, TEXT(","))) {
        struct slice digits = slice_trim_of(*part, TEXT(" \t"));
        uint64_t n = 0;
        if (!all_digits(digits) || !slice_u64(digits, &n)) {
            t->bad_length = true;
            return;
        }
        if (t->length_seen && n != t->length) {
            t->bad_length = true;
            return;
        }
        t->length_seen = true;
        t->length = n;
    }
}

static bool byte_in(uint8_t c, const char *set) {
    for (const char *p = set; *p; p++)
        if ((uint8_t)*p == c) return true;
    return false;
}

// A token, as RFC 9110 §5.6.2 gives it: the characters of a header name and of a method.
static bool is_token_char(uint8_t c) {
    return is_ascii_digit(c) || is_ascii_letter(c) || byte_in(c, "!#$%&'*+-.^_`|~");
}

static bool is_token(struct slice text) {
    if (!text.length) return false;
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_token_char((uint8_t)text.at[i])) return false;
    return true;
}

// A value of a reply, as httparse takes it: visible ASCII, spaces, tabs and the bytes above ASCII.
static bool reply_value_ok(struct slice value) {
    for (uint32_t i = 0; i < value.length; i++) {
        uint8_t c = (uint8_t)value.at[i];
        if (c < 0x20 && c != '\t') return false;
        if (c == 0x7f) return false;
    }
    return true;
}

// A value of a request, as `HeaderValue::from_str` takes it: visible ASCII, spaces and tabs.
static bool request_value_ok(struct slice value) {
    for (uint32_t i = 0; i < value.length; i++) {
        uint8_t c = (uint8_t)value.at[i];
        if (c != '\t' && (c < 0x20 || c > 0x7e)) return false;
    }
    return true;
}

static void on_header_field(struct transfer *t, struct slice line) {
    struct slice name, value;
    if (!slice_split_once(line, TEXT(":"), &name, &value) || !is_token(name)) {
        refuse(t, REQUEST_PROTOCOL);
        return;
    }
    value = slice_trim_of(value, TEXT(" \t"));
    if (!reply_value_ok(value)) {
        refuse(t, REQUEST_PROTOCOL);
        return;
    }
    name = slice_ascii_lower(name);
    if (slice_equal(name, TEXT("content-length"))) check_length(t, value);
    PUSH(t->headers, ((struct slice_slice_pair){slice_copy(name), slice_copy(value)}));
}

static bool body_allowed(const struct transfer *t) {
    return !t->head_request && t->status != 204 && t->status != 304;
}

static size_t on_header(char *data, size_t size, size_t count, void *user) {
    struct transfer *t = user;
    size_t n = size * count;
    t->head_bytes += n;
    if (t->head_bytes > MAX_HEAD_BYTES) {
        refuse(t, REQUEST_OTHER);
        return 0;
    }
    if (t->head_done) return n; // trailers of a chunked body are not headers of the reply
    struct slice line = slice_trim_of((struct slice){data, (uint32_t)n}, TEXT("\r\n"));
    if (slice_starts(line, TEXT("HTTP/")))
        on_status_line(t, line);
    else if (!line.length) {
        t->head_done = t->got_head; // the blank line that ends the head of a final reply
        if (t->head_done) t->chunked = !t->http10 && chunked_headers(*t->headers);
        // ureq reads no body when the limit is zero, or for a HEAD request, a 204 or a 304: returning 0 at the end of
        // the head then ends the transfer as complete.
        if (t->head_done && (!t->limit_body || !body_allowed(t))) {
            t->stopped = true;
            return 0;
        }
    } else if (++t->head_lines > MAX_HEADER_LINES) {
        refuse(t, REQUEST_PROTOCOL);
    } else
        on_header_field(t, line);
    if (t->refused) return 0;
    return n;
}

// The limit on the reply: time from the request to its head, then from the head to the end of the body.
static int on_progress(void *user, curl_off_t dl_total, curl_off_t dl_now, curl_off_t ul_total,
                       curl_off_t ul_now) {
    (void)dl_total, (void)dl_now, (void)ul_total, (void)ul_now;
    struct transfer *t = user;
    int64_t since = t->got_head ? t->head_ns : t->sent_ns;
    if (monotonic_ns() - since <= t->limit_reply_ns) return 0;
    t->timed_out = true;
    return 1;
}

// How many headers the caller gave with this name, in any letter case.
static uint32_t header_count(const struct request *request, struct slice name) {
    uint32_t count = 0;
    EACH (pair, request->headers)
        if (slice_equal_ignore_case(pair->first, name)) count++;
    return count;
}

static bool has_header(const struct request *request, struct slice name) {
    return header_count(request, name) > 0;
}

// One header with its name in lower case. libcurl sends an empty value as `name;`, which is `name:`.
static void add_header(struct curl_slist **list, struct slice name, struct slice value) {
    struct builder line = {};
    put(&line, slice_ascii_lower(name));
    if (value.length)
        put_text(&line, ": ");
    else
        put_text(&line, ";");
    put(&line, value);
    *list = curl_slist_append(*list, slice_c(built(&line)));
    builder_free(&line);
}

// A header that libcurl adds by itself and that ureq does not send: `name:` with no value removes it.
static void drop_header(struct curl_slist **list, const char *name) {
    struct builder line = {};
    put_text(&line, name);
    put_text(&line, ":");
    *list = curl_slist_append(*list, slice_c(built(&line)));
    builder_free(&line);
}

// A request needs one of the methods' tokens; the empty method is GET.
static bool method_ok(struct slice method) {
    return !method.length || is_token(method);
}

// The methods that ureq sends over HTTP/1.1 (`verify_version`). ureq refuses any other as a protocol error. CONNECT
// is not among them: it is sent with an authority as its target, which this client does not write.
static bool method_known(struct slice method) {
    return !method.length || slice_in(method, "GET", "HEAD", "POST", "PUT", "DELETE", "OPTIONS", "TRACE", "PATCH");
}

static bool headers_ok(const struct request *request) {
    EACH (pair, request->headers)
        if (!is_token(pair->first) || !request_value_ok(pair->second)) return false;
    return true;
}

// The bytes of an authority: the `http` crate's URI table, less the bytes that end one (`/`, `?` and `#`).
static bool authority_byte(uint8_t c) {
    return is_ascii_digit(c) || is_ascii_letter(c) || byte_in(c, "!$&'()*+,-.:;=@[]_~");
}

// The bytes of a path (`PATH_MAP`), where `?` and `#` begin the query and the fragment.
static bool path_byte(uint8_t c) {
    return c == 0x21 || (c >= 0x24 && c <= 0x3b) || c == 0x3d || (c >= 0x40 && c <= 0x5f)
        || (c >= 0x61 && c <= 0x7a) || c == 0x7c || c == 0x7e || c == '"' || c == '{' || c == '}' || c >= 0x80;
}

// The bytes of a query (`QUERY_MAP`), which the fragment takes as well.
static bool query_byte(uint8_t c) {
    return c == 0x21 || (c >= 0x24 && c <= 0x3b) || c == 0x3d || (c >= 0x3f && c <= 0x7e) || c >= 0x80;
}

// Whether the text is the name, ignoring ASCII case, as the `http` crate reads a scheme.
static bool name_is(struct slice text, const char *name) {
    uint32_t n = 0;
    while (name[n]) n++;
    if (text.length != n) return false;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t c = (uint8_t)text.at[i];
        if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + 32);
        if (c != (uint8_t)name[i]) return false;
    }
    return true;
}

// Splits an address as the `http` crate does, and refuses what it refuses. Only http and https are schemes that
// ureq knows. The bytes above ASCII are taken as the valid UTF-8 that a `&str` address holds.
static bool parse_address(struct slice text, struct address *out) {
    if (text.length > MAX_ADDRESS_LENGTH) return false;
    uint32_t split = slice_find(text, TEXT("://"), 0);
    if (split == NONE) return false;
    struct slice scheme = slice_to(text, split);
    if (name_is(scheme, "https")) {
        out->https = true;
    } else if (!name_is(scheme, "http")) {
        return false;
    }
    struct slice rest = slice_range(text, split + 3, text.length);
    uint32_t end = 0;
    while (end < rest.length && !byte_in((uint8_t)rest.at[end], "/?#")) end++;
    struct slice authority = slice_to(rest, end);
    if (!authority.length) return false;
    for (uint32_t i = 0; i < authority.length; i++)
        if (!authority_byte((uint8_t)authority.at[i])) return false;
    struct slice tail = slice_range(rest, end, rest.length);
    int state = 0; // 0 in the path, 1 in the query, 2 in the fragment
    for (uint32_t i = 0; i < tail.length; i++) {
        uint8_t c = (uint8_t)tail.at[i];
        if (c == '#')
            state = 2;
        else if (c == '?' && state == 0)
            state = 1;
        else if (state == 0 ? !path_byte(c) : !query_byte(c))
            return false;
    }
    // The request target is the path and the query: a fragment is not sent, and an empty path is `/`.
    uint32_t hash = slice_find(tail, TEXT("#"), 0);
    out->target = hash == NONE ? tail : slice_to(tail, hash);
    if (!out->target.length) out->target = TEXT("/");
    if (out->target.at[0] == '?') {
        struct builder line = {};
        put_text(&line, "/");
        put(&line, out->target);
        out->target = slice_copy(built(&line));
        builder_free(&line);
    }
    uint32_t at = slice_rfind(authority, TEXT("@"));
    struct slice host_port = authority;
    if (at != NONE) {
        out->has_userinfo = true;
        out->userinfo = slice_to(authority, at);
        host_port = slice_range(authority, at + 1, authority.length);
    }
    if (host_port.length && host_port.at[0] == '[') {
        uint32_t close = slice_find(host_port, TEXT("]"), 0);
        if (close == NONE) return false;
        out->host = slice_to(host_port, close + 1);
        struct slice after = slice_range(host_port, close + 1, host_port.length);
        if (after.length && after.at[0] != ':') return false;
        if (after.length) {
            out->has_port = true;
            out->port = slice_range(after, 1, after.length);
        }
    } else {
        uint32_t colon = slice_rfind(host_port, TEXT(":"));
        out->host = colon == NONE ? host_port : slice_to(host_port, colon);
        if (colon != NONE) {
            out->has_port = true;
            out->port = slice_range(host_port, colon + 1, host_port.length);
        }
        if (slice_contains(out->host, TEXT(":"))) return false;
    }
    if (!out->host.length) return false;
    return true;
}

// The port of the address as a number, when it is one up to 65535. ureq does not refuse another port: it connects to
// the scheme's default port, as `Uri::port_u16` gives none.
static bool port_number(const struct address *address, uint64_t *out) {
    if (!address->has_port || !address->port.length || !all_digits(address->port)) return false;
    return slice_u64(address->port, out) && *out <= 65535;
}

static uint64_t default_port(const struct address *address) {
    return address->https ? 443 : 80;
}

// The origin of the address for libcurl: scheme, host and port as written, without the userinfo, which is sent as
// the Authorization header.
static char *origin_of(const struct address *address) {
    struct builder line = {};
    put_text(&line, address->https ? "https://" : "http://");
    put(&line, address->host);
    uint64_t port = 0;
    if (port_number(address, &port)) {
        put_text(&line, ":");
        put_unsigned(&line, port);
    }
    char *origin = slice_c(built(&line));
    builder_free(&line);
    return origin;
}

// The Host header that ureq writes when the caller gives none: the host, and the port when it is not the scheme's.
// A port that is not a number is written as it is.
static struct slice host_header_of(const struct address *address) {
    struct builder line = {};
    put(&line, address->host);
    uint64_t port = 0;
    if (port_number(address, &port)) {
        if (port != default_port(address)) {
            put_text(&line, ":");
            put_unsigned(&line, port);
        }
    } else if (address->has_port && address->port.length) {
        put_text(&line, ":");
        put(&line, address->port);
    }
    struct slice value = slice_copy(built(&line));
    builder_free(&line);
    return value;
}

// The Basic credentials of the userinfo, as ureq writes them: `user:password`, the password empty when absent.
static struct slice basic_credentials(struct slice userinfo) {
    uint32_t colon = slice_find(userinfo, TEXT(":"), 0);
    struct slice user = colon == NONE ? userinfo : slice_to(userinfo, colon);
    struct slice password = colon == NONE ? TEXT("") : slice_range(userinfo, colon + 1, userinfo.length);
    struct builder pair = {};
    put(&pair, user);
    put_text(&pair, ":");
    put(&pair, password);
    struct slice encoded = base64_text(built(&pair), BASE64_STANDARD);
    builder_free(&pair);
    struct builder line = {};
    put_text(&line, "Basic ");
    put(&line, encoded);
    struct slice value = slice_copy(built(&line));
    builder_free(&line);
    return value;
}

// ureq sends a method that may have a body, without a body, as an empty chunked body: `transfer-encoding:
// chunked` and the last chunk. libcurl then sends the same when it is given an empty upload.
static bool sends_empty_chunked(const struct request *request) {
    return !request->has_body && slice_in(request->method, "POST", "PUT", "PATCH");
}

// The request's headers as ureq sends them: the caller's, then the defaults ureq adds where the caller gave none.
// libcurl adds its own headers in other letter cases and some ureq does not send; they are replaced or removed.
static struct curl_slist *header_list(const struct request *request, const struct address *address) {
    struct curl_slist *list = nullptr;
    EACH (pair, request->headers)
        add_header(&list, pair->first, pair->second);
    if (!has_header(request, TEXT("user-agent"))) add_header(&list, TEXT("user-agent"), TEXT("ureq/3.5.2"));
    if (!has_header(request, TEXT("accept"))) add_header(&list, TEXT("accept"), TEXT("*/*"));
    if (!has_header(request, TEXT("host"))) add_header(&list, TEXT("host"), host_header_of(address));
    if (address->has_userinfo && !has_header(request, TEXT("authorization")))
        add_header(&list, TEXT("authorization"), basic_credentials(address->userinfo));
    if (request->has_body && !has_header(request, TEXT("content-length"))) {
        struct builder length = {};
        put_unsigned(&length, request->body.count);
        add_header(&list, TEXT("content-length"), slice_copy(built(&length)));
        builder_free(&length);
    } else if (sends_empty_chunked(request)) {
        add_header(&list, TEXT("transfer-encoding"), TEXT("chunked"));
    }
    // libcurl sends a form type with any body it is given, and ureq sends none.
    if (!has_header(request, TEXT("content-type"))) drop_header(&list, "content-type");
    if (!has_header(request, TEXT("expect"))) drop_header(&list, "expect");
    return list;
}

// The class of a libcurl failure, as the enum of command.h. A reply limit that stopped the transfer is a timeout.
// A scheme that is not HTTP is refused before connecting; a reply that is not HTTP comes after it.
static enum request_failure failure_of(CURLcode code, bool timed_out, bool connected) {
    if (timed_out) return REQUEST_TIMEOUT;
    switch (code) {
    case CURLE_UNSUPPORTED_PROTOCOL: return connected ? REQUEST_PROTOCOL : REQUEST_BAD_ADDRESS;
    case CURLE_URL_MALFORMAT: return REQUEST_BAD_ADDRESS;
    case CURLE_COULDNT_RESOLVE_HOST:
        // ureq reports a failed lookup as an I/O error, which map_error_ref refuses as a truncated origin.
        return REQUEST_INTERRUPTED;
    case CURLE_COULDNT_CONNECT: return REQUEST_CONNECTION_FAILED;
    case CURLE_OPERATION_TIMEDOUT: return REQUEST_TIMEOUT;
    case CURLE_SSL_CONNECT_ERROR:
    case CURLE_PEER_FAILED_VERIFICATION:
    case CURLE_SSL_CACERT_BADFILE: return REQUEST_TLS;
    case CURLE_WEIRD_SERVER_REPLY: return REQUEST_PROTOCOL;
    case CURLE_GOT_NOTHING:
    case CURLE_RECV_ERROR:
    case CURLE_PARTIAL_FILE: return REQUEST_INTERRUPTED;
    default: return REQUEST_OTHER;
    }
}

// libcurl asks before the request is sent, once connected. Two `host` headers are refused there, as ureq refuses
// them; one replaces the header that ureq would write.
// ureq checks these once it has connected: a method that it does not send over HTTP/1.1, and two host headers.
static int on_prereq(void *user, char *primary_ip, char *local_ip, int primary_port, int local_port) {
    struct transfer *t = user;
    (void)primary_ip, (void)local_ip, (void)primary_port, (void)local_port;
    if (!t->method_known) refuse(t, REQUEST_PROTOCOL);
    if (t->duplicate_host) refuse(t, REQUEST_PROTOCOL);
    return t->refused ? CURL_PREREQFUNC_ABORT : CURL_PREREQFUNC_OK;
}

static bool configure(CURL *curl, const struct request *request, const struct address *address, char *origin,
                      struct transfer *t, struct curl_slist *headers) {
    bool ok = OPTION(curl, CURLOPT_PREREQFUNCTION, on_prereq) && OPTION(curl, CURLOPT_PREREQDATA, t);
    if (sends_empty_chunked(request)) {
        ok &= OPTION(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)0);
        ok &= OPTION(curl, CURLOPT_POSTFIELDS, "");
    }
    ok &= OPTION(curl, CURLOPT_URL, origin);
    // The request line is the path and query as written, with no decoding or dot-segment removal.
    ok &= OPTION(curl, CURLOPT_REQUEST_TARGET, slice_c(address->target));
    ok &= OPTION(curl, CURLOPT_PATH_AS_IS, 1L);
    if (request->method.length) ok &= OPTION(curl, CURLOPT_CUSTOMREQUEST, slice_c(request->method));
    ok &= OPTION(curl, CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_1);
    // libcurl decodes only a chunked body whose Transfer-Encoding is `chunked` alone; the dechunker reads them all.
    ok &= OPTION(curl, CURLOPT_HTTP_TRANSFER_DECODING, 0L);
    ok &= OPTION(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    ok &= OPTION(curl, CURLOPT_FOLLOWLOCATION, 0L);
    ok &= OPTION(curl, CURLOPT_PROXY, "");
    ok &= OPTION(curl, CURLOPT_NOPROXY, "*");
    ok &= OPTION(curl, CURLOPT_NOSIGNAL, 1L);
    ok &= OPTION(curl, CURLOPT_EXPECT_100_TIMEOUT_MS, 1000L);
    ok &= OPTION(curl, CURLOPT_HTTPHEADER, headers);
    ok &= OPTION(curl, CURLOPT_WRITEFUNCTION, on_body);
    ok &= OPTION(curl, CURLOPT_WRITEDATA, t);
    ok &= OPTION(curl, CURLOPT_HEADERFUNCTION, on_header);
    ok &= OPTION(curl, CURLOPT_HEADERDATA, t);
    if (request->limit_all) ok &= OPTION(curl, CURLOPT_TIMEOUT_MS, milliseconds(request->limit_all));
    if (request->limit_connect)
        ok &= OPTION(curl, CURLOPT_CONNECTTIMEOUT_MS, milliseconds(request->limit_connect));
    if (request->limit_reply) {
        ok &= OPTION(curl, CURLOPT_NOPROGRESS, 0L);
        ok &= OPTION(curl, CURLOPT_XFERINFOFUNCTION, on_progress);
        ok &= OPTION(curl, CURLOPT_XFERINFODATA, t);
    }
    if (request->authorities.length) {
        struct curl_blob blob = {(void *)request->authorities.at, request->authorities.length, CURL_BLOB_COPY};
        ok &= OPTION(curl, CURLOPT_CAINFO_BLOB, &blob);
    }
    if (request->has_body) {
        ok &= OPTION(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)request->body.count);
        ok &= OPTION(curl, CURLOPT_POSTFIELDS, (const void *)request->body.at);
    }
    return ok;
}

static struct request_error failure_with(enum request_failure failure, CURLcode code) {
    return (struct request_error){failure, slice_copy(slice_of(curl_easy_strerror(code)))};
}

static struct request_error refusal_with(enum request_failure failure, const char *text) {
    return (struct request_error){failure, slice_of(text)};
}

bool request_run(const struct request *request, struct reply *out, struct request_error *error) {
    pthread_once(&curl_once, curl_start);
    struct address address = {};
    if (!method_ok(request->method) || !headers_ok(request) || !parse_address(request->address, &address)) {
        *error = refusal_with(REQUEST_BAD_ADDRESS, "the request has an address, method or header that ureq refuses");
        return false;
    }
    CURL *curl = curl_easy_init();
    if (!curl) {
        *error = refusal_with(REQUEST_OTHER, "libcurl cannot start a transfer");
        return false;
    }
    *out = (struct reply){};
    struct transfer t = {
        .body = &out->body,
        .limit_body = request->limit_body,
        .limit_reply_ns = request->limit_reply,
        .sent_ns = monotonic_ns(),
        .headers = &out->headers,
        .method_known = method_known(request->method),
        .head_request = slice_equal(request->method, TEXT("HEAD")),
        .duplicate_host = header_count(request, TEXT("host")) > 1,
    };
    struct curl_slist *headers = header_list(request, &address);
    char *origin = origin_of(&address);
    CURLcode code = configure(curl, request, &address, origin, &t, headers) ? curl_easy_perform(curl)
                                                                             : CURLE_FAILED_INIT;
    long port = 0;
    curl_easy_getinfo(curl, CURLINFO_PRIMARY_PORT, &port);
    bool connected = port != 0;
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (t.stopped) code = CURLE_OK;
    if (t.refused) {
        *error = failure_with(t.refusal, code);
        return false;
    }
    if (t.got_head && t.bad_length) {
        *error = failure_with(REQUEST_PROTOCOL, code);
        return false;
    }
    if (!t.head_done) {
        *error = failure_with(
            code == CURLE_OK ? REQUEST_INTERRUPTED : failure_of(code, t.timed_out, connected), code);
        return false;
    }
    out->status = t.status;
    if (t.body_broke) {
        out->body_failed = true;
        out->body_error = refusal_with(t.body_failure, "the chunked body is malformed");
        return true;
    }
    // The body is whole when ureq reads no body, when its length or its last chunk is reached, when the limit is
    // reached, or when a close ends a body that has no length. What libcurl reports after that is not the body's.
    bool ended_chunks = t.chunked && (t.chunks.state == CHUNK_ENDING || t.chunks.state == CHUNK_ENDED);
    bool whole = !body_allowed(&t) || t.received == t.limit_body || ended_chunks
        || (!t.chunked && t.length_seen && t.received == t.length)
        || (code == CURLE_OK && !t.chunked && !t.length_seen);
    if (whole) return true;
    enum request_failure failure = code == CURLE_OK ? REQUEST_INTERRUPTED : failure_of(code, t.timed_out, connected);
    out->body_failed = true;
    out->body_error = failure_with(failure, code == CURLE_OK ? CURLE_PARTIAL_FILE : code);
    return true;
}
#endif
