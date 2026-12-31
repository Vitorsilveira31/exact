// cli/src/ops/feedback/redact.rs
#include "cli-feedback.h"

struct redactor {
    struct slice input;
    struct builder out;
    bool active;
    uint32_t emitted;
    size_t matches;
};

struct redact_pass {
    struct slice text;
    size_t matches;
    bool changed;
};

static void redactor_replace(struct redactor *r, uint32_t start, uint32_t end, struct slice with) {
    if (!r->active) {
        r->active = true;
        r->out = (struct builder){};
    }
    put(&r->out, slice_range(r->input, r->emitted, start));
    put(&r->out, with);
    r->emitted = end;
    r->matches++;
}

static struct redact_pass redactor_finish(struct redactor *r) {
    if (!r->active)
        return (struct redact_pass){r->input, 0, false};
    put(&r->out, slice_from(r->input, r->emitted));
    return (struct redact_pass){built(&r->out), r->matches, true};
}

static bool ascii_whitespace(uint8_t b) {
    return is_ascii_space(b);
}

static bool in_bytes(uint8_t b, const char *set, size_t count) {
    for (size_t i = 0; i < count; i++)
        if ((uint8_t)set[i] == b)
            return true;
    return false;
}

static bool starts_with_ascii_ci(const char *haystack, uint32_t length, const char *needle,
                                 uint32_t needle_length) {
    if (length < needle_length)
        return false;
    for (uint32_t i = 0; i < needle_length; i++)
        if (ascii_lower((unsigned char)haystack[i]) != ascii_lower((unsigned char)needle[i]))
            return false;
    return true;
}

static uint32_t find_ascii_ci(struct slice haystack, uint32_t from, struct slice needle) {
    if (haystack.length < needle.length || needle.length == 0 || from > haystack.length - needle.length)
        return NONE;
    uint32_t end = haystack.length - needle.length;
    uint8_t lo = (uint8_t)needle.at[0];
    uint8_t hi = (uint8_t)ascii_upper(lo);
    for (uint32_t i = from; i <= end; i++) {
        uint8_t b = (uint8_t)haystack.at[i];
        if ((b == lo || b == hi)
            && starts_with_ascii_ci(haystack.at + i, needle.length, needle.at, needle.length))
            return i;
    }
    return NONE;
}

static void scan_value_with_quote(struct slice bytes, uint32_t *start, uint32_t *end, uint32_t j,
                                  uint8_t quote, const char *stop, size_t stop_count, bool stop_cr) {
    uint32_t s = j;
    while (j < bytes.length) {
        uint8_t b = (uint8_t)bytes.at[j];
        bool done = quote ? (b == quote || b == '\n' || (stop_cr && b == '\r'))
                          : (ascii_whitespace(b) || in_bytes(b, stop, stop_count));
        if (done)
            break;
        j++;
    }
    *start = s;
    *end = j;
}

static void scan_value(struct slice bytes, uint32_t j, const char *stop, size_t stop_count,
                       bool stop_cr, uint32_t *start, uint32_t *end) {
    uint8_t quote = 0;
    if (j < bytes.length && (bytes.at[j] == '"' || bytes.at[j] == '\'')) {
        quote = (uint8_t)bytes.at[j];
        j++;
    }
    scan_value_with_quote(bytes, start, end, j, quote, stop, stop_count, stop_cr);
}

static bool has_private_pem_word(struct slice label) {
    static const char *const WORDS[] = {"private key", "rsa private", "ec private"};
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS; i++) {
        struct slice word = slice_of(WORDS[i]);
        if (find_ascii_ci(label, 0, word) != NONE)
            return true;
    }
    return false;
}

static bool find_pem_tag(struct slice input, uint32_t from, struct slice prefix, uint32_t *start,
                         struct slice *label, uint32_t *header_end) {
    uint32_t search = from;
    while (search <= input.length) {
        uint32_t offset = slice_find(input, prefix, search);
        if (offset == NONE)
            return false;
        uint32_t after = offset + prefix.length;
        uint32_t line_end = after;
        while (line_end < input.length && input.at[line_end] != '\n' && input.at[line_end] != '\r')
            line_end++;
        struct slice line = slice_range(input, after, line_end);
        uint32_t dash = slice_find(line, TEXT("-----"), 0);
        if (dash != NONE) {
            *start = offset;
            *label = slice_to(line, dash);
            *header_end = after + dash + 5;
            return true;
        }
        search = offset + prefix.length;
    }
    return false;
}

static struct redact_pass redact_private_pem_blocks(struct slice input) {
    if (slice_find(input, TEXT("-----BEGIN "), 0) == NONE)
        return (struct redact_pass){input, 0, false};
    struct redactor r = {.input = input};
    uint32_t cursor = 0, start, header_end;
    struct slice label;
    while (find_pem_tag(input, cursor, TEXT("-----BEGIN "), &start, &label, &header_end)) {
        if (!has_private_pem_word(label)) {
            cursor = header_end;
            continue;
        }
        struct slice exact_end = format("-----END {}-----", label);
        uint32_t found = slice_find(input, exact_end, header_end);
        if (found != NONE) {
            cursor = found + exact_end.length;
        } else {
            uint32_t search = header_end;
            cursor = input.length;
            uint32_t end_start, next;
            struct slice end_label;
            while (find_pem_tag(input, search, TEXT("-----END "), &end_start, &end_label, &next)) {
                search = next;
                if (has_private_pem_word(end_label)) {
                    cursor = next;
                    break;
                }
            }
        }
        redactor_replace(&r, start, cursor, TEXT("[redacted]"));
    }
    return redactor_finish(&r);
}

static struct redact_pass redact_auth_headers(struct slice input) {
    struct slice bytes = input;
    struct redactor r = {.input = input};
    uint32_t pos = 0;
    while (true) {
        uint32_t i = find_ascii_ci(bytes, pos, TEXT("authorization"));
        if (i == NONE)
            break;
        uint32_t j = i + 13;
        if (j < bytes.length && (bytes.at[j] == '"' || bytes.at[j] == '\''))
            j++;
        while (j < bytes.length && ascii_whitespace((uint8_t)bytes.at[j]))
            j++;
        if (j < bytes.length && (bytes.at[j] == ':' || bytes.at[j] == '=')) {
            j++;
            while (j < bytes.length && ascii_whitespace((uint8_t)bytes.at[j]))
                j++;
            uint8_t quote = 0;
            if (j < bytes.length && (bytes.at[j] == '"' || bytes.at[j] == '\'')) {
                quote = (uint8_t)bytes.at[j];
                j++;
            }
            static const char *const PREFIXES[] = {"bearer ", "basic ", "token "};
            uint32_t length = 0;
            for (size_t k = 0; k < sizeof PREFIXES / sizeof *PREFIXES; k++) {
                uint32_t l = (uint32_t)strlen(PREFIXES[k]);
                if (starts_with_ascii_ci(bytes.at + j, bytes.length - j, PREFIXES[k], l)) {
                    length = l;
                    break;
                }
            }
            if (length) {
                uint32_t vs = j + length;
                while (vs < bytes.length && bytes.at[vs] == ' ')
                    vs++;
                uint32_t start, ve;
                scan_value_with_quote(bytes, &start, &ve, vs, quote, "\"',})", 5, true);
                if (ve > vs && !slice_equal(slice_range(input, vs, ve), TEXT("[redacted]"))) {
                    redactor_replace(&r, vs, ve, TEXT("[redacted]"));
                    pos = ve;
                    continue;
                }
            }
        }
        pos = i + 1;
    }
    return redactor_finish(&r);
}

static bool url_auth_end(uint32_t code) {
    return is_whitespace(code) || code == '/' || code == '?' || code == '#' || code == '"'
           || code == '\'' || code == ')';
}

static struct redact_pass redact_url_userinfo(struct slice input) {
    if (slice_find(input, TEXT("://"), 0) == NONE)
        return (struct redact_pass){input, 0, false};
    struct redactor r = {.input = input};
    uint32_t i = 0;
    while (i < input.length) {
        uint32_t rel = slice_find(input, TEXT("://"), i);
        if (rel == NONE)
            break;
        uint32_t scheme_end = rel + 3;
        struct slice rest = slice_from(input, scheme_end);
        uint32_t auth_end = rest.length;
        for (uint32_t at = 0; at < rest.length;) {
            uint32_t before = at;
            uint32_t code = next_code_point(rest, &at);
            if (url_auth_end(code)) {
                auth_end = before;
                break;
            }
        }
        struct slice authority = slice_to(rest, auth_end);
        uint32_t at_pos = slice_rfind(authority, TEXT("@"));
        if (at_pos != NONE) {
            struct slice userinfo = slice_to(authority, at_pos);
            if (userinfo.length && !slice_equal(userinfo, TEXT("[redacted]"))) {
                redactor_replace(&r, scheme_end, scheme_end + at_pos, TEXT("[redacted]"));
                i = scheme_end + auth_end;
                continue;
            }
        }
        i = scheme_end;
    }
    return redactor_finish(&r);
}

static struct redact_pass redact_cli_secret_flags(struct slice input) {
    static const char *const FLAGS[] = {
        "--service-token", "--auth-mail-token", "--metrics-token", "--studio-token",
        "--dev-token",     "--worker-token",    "--api-key",       "--password",
        "--secret",        "--token",
    };
    struct slice bytes = input;
    struct redactor r = {.input = input};
    uint32_t pos = 0;
    while (pos < bytes.length) {
        uint32_t i = slice_find(bytes, TEXT("--"), pos);
        if (i == NONE)
            break;
        uint32_t flag_length = 0;
        for (size_t k = 0; k < sizeof FLAGS / sizeof *FLAGS; k++) {
            uint32_t length = (uint32_t)strlen(FLAGS[k]);
            if (!starts_with_ascii_ci(bytes.at + i, bytes.length - i, FLAGS[k], length))
                continue;
            uint32_t after = i + length;
            if (after < bytes.length
                && (bytes.at[after] == '=' || ascii_whitespace((uint8_t)bytes.at[after]))) {
                flag_length = length;
                break;
            }
        }
        if (flag_length) {
            uint32_t j = i + flag_length;
            if (j < bytes.length && bytes.at[j] == '=') {
                j++;
            } else {
                while (j < bytes.length && ascii_whitespace((uint8_t)bytes.at[j]))
                    j++;
            }
            uint32_t vs, ve;
            scan_value(bytes, j, "\"'),;", 5, false, &vs, &ve);
            if (ve > vs && !slice_equal(slice_range(input, vs, ve), TEXT("[redacted]"))) {
                redactor_replace(&r, vs, ve, TEXT("[redacted]"));
                pos = ve;
                continue;
            }
        }
        pos = i + 1;
    }
    return redactor_finish(&r);
}

static bool is_ident_byte(uint8_t b) {
    return is_ascii_alphanumeric(b) || b == '_' || b == '-';
}

static bool is_secret_key_name(struct slice key) {
    static const char *const WORDS[] = {"apikey", "secret", "password", "passwd", "pwd", "token"};
    uint32_t last_delim = NONE;
    for (uint32_t i = key.length; i-- > 0;) {
        if (key.at[i] == '_' || key.at[i] == '-') {
            last_delim = i;
            break;
        }
    }
    struct slice last = last_delim == NONE ? key : slice_from(key, last_delim + 1);
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS; i++)
        if (slice_equal_ignore_case(last, slice_of(WORDS[i])))
            return true;
    if (!slice_is_ignore_case(last, "key") || last_delim == NONE)
        return false;
    uint32_t prev_delim = NONE;
    for (uint32_t i = last_delim; i-- > 0;) {
        if (key.at[i] == '_' || key.at[i] == '-') {
            prev_delim = i;
            break;
        }
    }
    struct slice previous = prev_delim == NONE ? slice_to(key, last_delim)
                                               : slice_range(key, prev_delim + 1, last_delim);
    return slice_is_ignore_case(previous, "api") || slice_is_ignore_case(previous, "private")
           || slice_is_ignore_case(previous, "access");
}

static bool is_ignored_kv_word(struct slice value) {
    static const char *const WORDS[] = {"true",  "false", "null",    "none",
                                        "redacted", "required", "optional", "string"};
    if (value.length < 4 || value.length > 8)
        return false;
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS; i++)
        if (slice_equal_ignore_case(value, slice_of(WORDS[i])))
            return true;
    return false;
}

static struct redact_pass redact_kv_secrets(struct slice input) {
    struct slice bytes = input;
    struct redactor r = {.input = input};
    uint32_t i = 0;
    while (i < bytes.length) {
        if (!is_ident_byte((uint8_t)bytes.at[i])) {
            i++;
            continue;
        }
        uint32_t ks = i;
        while (i < bytes.length && is_ident_byte((uint8_t)bytes.at[i]))
            i++;
        if (!is_secret_key_name(slice_range(input, ks, i)))
            continue;
        uint32_t j = i;
        if (j < bytes.length && (bytes.at[j] == '"' || bytes.at[j] == '\''))
            j++;
        while (j < bytes.length && (bytes.at[j] == ' ' || bytes.at[j] == '\t'))
            j++;
        if (j < bytes.length && (bytes.at[j] == '=' || bytes.at[j] == ':')) {
            j++;
            while (j < bytes.length && (bytes.at[j] == ' ' || bytes.at[j] == '\t'))
                j++;
            static const char *const STOP = ")]},;\"'";
            uint32_t vs, ve;
            scan_value(bytes, j, STOP, 8, true, &vs, &ve);
            if (slice_equal(slice_range(input, vs, ve), TEXT("[redacted"))
                && ve < bytes.length && bytes.at[ve] == ']') {
                uint32_t after_start, after_end;
                scan_value_with_quote(bytes, &after_start, &after_end, ve + 1, 0, STOP, 8, true);
                ve = after_end;
            }
            struct slice value = slice_range(input, vs, ve);
            if (value.length >= 4 && !slice_equal(value, TEXT("[redacted]"))
                && !is_ignored_kv_word(value)) {
                redactor_replace(&r, vs, ve, TEXT("[redacted]"));
                i = ve;
            }
        }
    }
    return redactor_finish(&r);
}

static bool is_token_char(uint8_t b) {
    return is_ascii_alphanumeric(b) || b == '_' || b == '-' || b == '.';
}

static bool has_prefix(struct slice tok, const char *prefix) {
    return slice_starts(tok, slice_of(prefix));
}

static bool looks_like_known_secret_token(struct slice tok) {
    if (has_prefix(tok, "eyJ")) {
        uint32_t dots = 0;
        uint32_t first = 0, second = 0, third = 0;
        for (uint32_t i = 0; i < tok.length; i++) {
            if (tok.at[i] != '.')
                continue;
            dots++;
            if (dots == 1)
                first = i;
            else if (dots == 2)
                second = i;
            else if (dots == 3)
                third = i;
        }
        if (dots == 2 && second > 0) {
            uint32_t a = first;
            uint32_t b = second - first - 1;
            uint32_t c = tok.length - second - 1;
            (void)third;
            if (a >= 10 && b >= 10 && c >= 8)
                return true;
        }
    }
    if ((has_prefix(tok, "AKIA") || has_prefix(tok, "ASIA")) && tok.length == 20) {
        bool ok = true;
        for (uint32_t i = 4; i < tok.length; i++) {
            uint8_t b = (uint8_t)tok.at[i];
            if (!(is_ascii_upper(b) || is_ascii_digit(b))) {
                ok = false;
                break;
            }
        }
        if (ok)
            return true;
    }
    static const char *const LONG16[] = {"sk_live_", "sk_test_", "pk_live_",
                                         "pk_test_", "sb6_live_", "sb6_svc_"};
    if (tok.length >= 16)
        for (size_t i = 0; i < sizeof LONG16 / sizeof *LONG16; i++)
            if (has_prefix(tok, LONG16[i]))
                return true;
    static const char *const LONG20[] = {"ghp_",     "gho_",    "ghu_",    "ghs_",    "ghr_",
                                         "sk-proj-", "sk-ant-", "xoxb-",   "xoxp-",   "xoxa-",
                                         "xoxr-",    "npm_",    "expo_"};
    if (tok.length >= 20)
        for (size_t i = 0; i < sizeof LONG20 / sizeof *LONG20; i++)
            if (has_prefix(tok, LONG20[i]))
                return true;
    static const char *const LONG24[] = {"github_pat_", "sk-"};
    if (tok.length >= 24)
        for (size_t i = 0; i < sizeof LONG24 / sizeof *LONG24; i++)
            if (has_prefix(tok, LONG24[i]))
                return true;
    return false;
}

static struct redact_pass redact_known_tokens(struct slice input) {
    struct slice bytes = input;
    struct redactor r = {.input = input};
    uint32_t i = 0;
    while (i < bytes.length) {
        if (is_token_char((uint8_t)bytes.at[i])) {
            uint32_t start = i;
            while (i < bytes.length && is_token_char((uint8_t)bytes.at[i]))
                i++;
            struct slice tok = slice_range(input, start, i);
            while (tok.length && tok.at[tok.length - 1] == '.')
                tok.length--;
            if (tok.length >= 16 && looks_like_known_secret_token(tok))
                redactor_replace(&r, start, start + tok.length, TEXT("[redacted]"));
        } else {
            i++;
        }
    }
    return redactor_finish(&r);
}

size_t cli_feedback_count_high_entropy_tokens(struct slice input) {
    size_t count = 0;
    uint32_t i = 0;
    struct slice bytes = input;
    while (i < bytes.length) {
        uint8_t b = (uint8_t)bytes.at[i];
        bool he = is_ascii_alphanumeric(b) || b == '_' || b == '-' || b == '+' || b == '/';
        if (!he) {
            i++;
            continue;
        }
        uint32_t start = i;
        while (i < bytes.length) {
            uint8_t c = (uint8_t)bytes.at[i];
            if (!(is_ascii_alphanumeric(c) || c == '_' || c == '-' || c == '+' || c == '/'))
                break;
            i++;
        }
        struct slice tok = slice_range(input, start, i);
        if (tok.length >= 32 && slice_find(tok, TEXT("/"), 0) == NONE
            && !slice_starts(tok, TEXT("SB6-"))) {
            bool hex = true, upper = false, lower = false, digit = false;
            for (uint32_t k = 0; k < tok.length; k++) {
                uint8_t c = (uint8_t)tok.at[k];
                if (!is_ascii_hex(c))
                    hex = false;
                if (is_ascii_upper(c))
                    upper = true;
                if (is_ascii_lower(c))
                    lower = true;
                if (is_ascii_digit(c))
                    digit = true;
            }
            if (!hex && upper && lower && digit) {
                bool seen[128] = {};
                size_t uniq = 0, transitions = 0;
                for (uint32_t k = 0; k < tok.length; k++) {
                    uint8_t c = (uint8_t)tok.at[k];
                    if (c < 128 && !seen[c]) {
                        seen[c] = true;
                        uniq++;
                    }
                    if (k > 0) {
                        uint8_t p = (uint8_t)tok.at[k - 1];
                        uint8_t c1 = p >= 'A' && p <= 'Z' ? 1 : p >= 'a' && p <= 'z' ? 2
                                     : p >= '0' && p <= '9' ? 3 : 4;
                        uint8_t c2 = c >= 'A' && c <= 'Z' ? 1 : c >= 'a' && c <= 'z' ? 2
                                     : c >= '0' && c <= '9' ? 3 : 4;
                        if (c1 != c2)
                            transitions++;
                    }
                }
                if (uniq >= 16 && transitions >= 6)
                    count++;
            }
        }
    }
    return count;
}

struct cli_feedback_redact_report cli_feedback_redact_text(struct slice input) {
    struct redact_pass first = redact_private_pem_blocks(input);
    struct slice text = first.text;
    size_t matches = first.matches;
    typedef struct redact_pass (*pass_fn)(struct slice);
    const pass_fn passes[] = {redact_auth_headers, redact_url_userinfo, redact_cli_secret_flags,
                              redact_kv_secrets, redact_known_tokens};
    for (size_t i = 0; i < sizeof passes / sizeof *passes; i++) {
        struct redact_pass next = passes[i](text);
        if (next.changed) {
            text = next.text;
            matches += next.matches;
        }
    }
    return (struct cli_feedback_redact_report){
        .redacted = text,
        .secret_matches = matches,
        .high_entropy_hits = cli_feedback_count_high_entropy_tokens(text),
    };
}

bool cli_feedback_sanitize_repro_url(struct slice raw, struct slice *out) {
    struct slice trimmed = slice_trim(raw);
    struct slice rest;
    if (!slice_strip_prefix(trimmed, TEXT("https://"), &rest))
        return false;
    if (!rest.length)
        return false;
    for (uint32_t at = 0; at < rest.length;) {
        uint32_t code = next_code_point(rest, &at);
        if (is_whitespace(code))
            return false;
    }
    uint32_t end = rest.length;
    for (uint32_t at = 0; at < rest.length;) {
        uint32_t before = at;
        uint32_t code = next_code_point(rest, &at);
        if (code == '?' || code == '#') {
            end = before;
            break;
        }
    }
    struct slice base = slice_trim_end_of(slice_to(rest, end), TEXT("/"));
    uint32_t slash = slice_find(base, TEXT("/"), 0);
    struct slice auth = slash == NONE ? base : slice_to(base, slash);
    struct slice path = slash == NONE ? (struct slice){} : slice_from(base, slash);
    struct slice before, after, host = auth;
    if (slice_rsplit_once(auth, TEXT("@"), &before, &after))
        host = after;
    if (!base.length || !host.length || slice_find(host, TEXT("."), 0) == NONE)
        return false;
    *out = format("https://{}{}", host, path);
    return true;
}
