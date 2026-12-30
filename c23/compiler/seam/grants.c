// data/seam/src/grants.rs
#include "seam.h"

static bool grants_own_non_process(struct slice line);

// The first word of `line`, or empty text when it has none.
static struct slice grants_first_word(struct slice line) {
    struct slice_list words = slice_split_whitespace(line);
    return words.count ? words.at[0] : (struct slice){};
}

// The identity resolution: a prefix is compared as written.
static struct slice grants_as_written(void *context, struct slice path) {
    (void)context;
    return path;
}

// grants.rs:15-17
struct slice_list grants_lines(const struct grants *self) {
    return self->lines;
}

// grants.rs:21-28
struct slice_list grants_secrets(const struct grants *self) {
    struct slice_list out = {};
    EACH (line, self->lines) {
        struct slice_list words = slice_split_whitespace(*line);
        if (words.count > 1 && slice_is(words.at[0], "secret.keep"))
            PUSH(&out, words.at[1]);
    }
    return out;
}

// grants.rs:74-76
bool grants_validate(struct slice line, struct slice *error) {
    struct grant_set set = {};
    return grant_set_parse(line, &set, error);
}

// grants.rs:80-82
bool grants_parse(struct slice spec, struct grants *out, struct slice_list *error) {
    return grants_parse_with(spec, grants_validate, out, error);
}

// grants.rs:86-129
bool grants_parse_with(struct slice spec, bool (*link)(struct slice, struct slice *error), struct grants *out,
                       struct slice_list *error) {
    struct slice_list lines = {}, errors = {};
    struct slice_list spec_lines = slice_lines(spec);
    for (uint32_t index = 0; index < spec_lines.count; index++) {
        struct slice line = slice_trim(spec_lines.at[index]);
        if (!line.length || slice_starts(line, TEXT("#")))
            continue;
        bool is_process = process_is_process_line(line);
        bool is_own = is_process || grants_own_non_process(line);
        struct slice_option why = {};
        if (is_own) {
            why = grants_listen_refusal(line);
            if (!why.some)
                why = grants_launch_refusal(line);
        }
        struct slice text = {};
        if (why.some) {
            PUSH(&errors, format("line {}: {}", index + 1, why.value));
        } else if (is_process) {
            if (process_validate(line, &text))
                PUSH(&lines, line);
            else
                PUSH(&errors, format("line {}: {}", index + 1, text));
        } else if (is_own) {
            PUSH(&lines, line);
        } else if (!link) {
            PUSH(&errors, format("line {}: `{}` is I/O, which this archive does not link", index + 1, line));
        } else if (link(line, &text)) {
            PUSH(&lines, line);
        } else {
            struct slice message = text;
            slice_strip_prefix(text, TEXT("line 1: "), &message);
            PUSH(&errors, format("line {}: {}", index + 1, message));
        }
    }
    struct slice_option twice = process_named_twice(spec);
    if (twice.some)
        PUSH(&errors, twice.value);
    if (errors.count) {
        *error = errors;
        return false;
    }
    *out = (struct grants){lines};
    return true;
}

// grants.rs:136-174
struct slice_option grants_admitting(struct slice spec, struct slice_option scope, struct slice url) {
    struct slice_list errors = {};
    struct grants parsed_spec = {}, parsed_scope = {};
    if (!grants_parse(spec, &parsed_spec, &errors))
        return (struct slice_option){};
    if (scope.some) {
        if (!grants_parse(scope.value, &parsed_scope, &errors))
            return (struct slice_option){};
        EACH (line, parsed_scope.lines)
            if (!slice_list_has(parsed_spec.lines, *line))
                return (struct slice_option){};
    }
    // A listener's line, by its path as written (LLP 1133.005 D11).
    struct slice path = {}, refusal = {};
    if (listen_unix_path(url, &path, &refusal))
        return listen_admitting(spec, scope, path, grants_as_written, nullptr);
    struct grants_origin origin = {};
    if (!grants_origin_of(url, &origin, &refusal))
        return (struct slice_option){};
    struct grants_operation operation =
        slice_in(origin.scheme, "ws", "wss")
            ? (struct grants_operation){GRANTS_OPERATION_WEB_SOCKET, .web_socket = {origin}}
            : (struct grants_operation){GRANTS_OPERATION_FETCH, .fetch = {origin}};
    struct slice_list candidates = scope.some ? parsed_scope.lines : parsed_spec.lines;
    EACH (line, candidates) {
        if (!slice_in(grants_first_word(*line), "net.fetch", "net.websocket"))
            continue;
        struct grant_set set = {};
        if (grant_set_parse(*line, &set, &refusal) && grant_set_permits(&set, &operation))
            return (struct slice_option){true, *line};
    }
    return (struct slice_option){};
}

// grants.rs:246-262
static bool grants_own_non_process(struct slice line) {
    struct slice trimmed = slice_trim_start(line);
    struct slice word = grants_first_word(trimmed);
    return slice_is(line, "doc.keep") || slice_is(line, "browser.automation")
           || slice_is(line, "payment.google-pay") || slice_starts(line, TEXT("net.dns-sd "))
           || slice_starts(line, TEXT("payment.apple-pay ")) || slice_starts(line, TEXT("surface.read "))
           || slice_starts(line, TEXT("surface.write ")) || slice_starts(line, TEXT("auth."))
           || slice_starts(trimmed, TEXT("device.")) || slice_starts(trimmed, TEXT("runtime."))
           || slice_is(word, "net.listen") || slice_equal(word, GRANTS_LAUNCH);
}

// grants.rs:283-297
struct slice_option grants_launch_refusal(struct slice line) {
    struct slice_list words = slice_split_whitespace(line);
    if (!words.count || !slice_equal(words.at[0], GRANTS_LAUNCH))
        return (struct slice_option){};
    struct slice name = words.count > 1 ? words.at[1] : (struct slice){};
    bool setting = name.length > 0 && name.at[0] >= 'A' && name.at[0] <= 'Z';
    for (uint32_t i = 0; setting && i < name.length; i++) {
        char c = name.at[i];
        setting = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    }
    setting = setting && !slice_starts(name, TEXT("EXACT_"));
    if (setting && words.count <= 2)
        return (struct slice_option){};
    return (struct slice_option){
        true, format("`{}`: `{}` takes one setting's name, `[A-Z][A-Z0-9_]*` and not `EXACT_…`", line,
                     GRANTS_LAUNCH)};
}

// grants.rs:300-304
struct slice_option grants_listen_refusal(struct slice line) {
    if (!slice_is(grants_first_word(line), "net.listen"))
        return (struct slice_option){};
    return listen_grant_refusal(line);
}
