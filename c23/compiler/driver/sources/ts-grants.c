// js/admit/src/grants.rs and contract/cli/src/grants.rs
#include "ts-source.h"
#if CONTRACT_TS_IMPORTS

struct grant_reader {
    struct ts_tokens tokens;
    struct slice_slice_map constants;
    bool in_place;
};

static bool constant(const struct grant_reader *reader, uint32_t *at, unsigned depth, struct slice *out);

static bool joined(const struct grant_reader *reader, uint32_t *at, unsigned depth, struct slice *out) {
    struct ts_tokens t = reader->tokens;
    uint32_t end = t.at[*at].mate;
    struct slice_list parts = {};
    ++*at;
    while (*at < end) {
        struct slice part;
        TRY(constant(reader, at, depth, &part));
        PUSH(&parts, part);
        if (*at != end && !ts_is(t, (*at)++, ","))
            return false;
    }
    if (!ts_is(t, end + 1, ".") || !ts_is(t, end + 2, "join") || !ts_is(t, end + 3, "("))
        return false;
    *at = end + 4;
    struct slice separator = TEXT(",");
    if (!ts_is(t, *at, ")"))
        TRY(constant(reader, at, depth, &separator));
    if (!ts_is(t, (*at)++, ")"))
        return false;
    *out = slice_join(parts, separator);
    return true;
}

static bool constant(const struct grant_reader *reader, uint32_t *at, unsigned depth, struct slice *out) {
    if (depth > 128)
        return false;
    struct ts_tokens t = reader->tokens;
    struct builder parts = {};
    for (;;) {
        if (*at >= t.count)
            return false;
        const struct ts_token token = t.at[*at];
        struct slice value = {};
        if (token.kind == TS_STRING || token.kind == TS_TEMPLATE) {
            value = token.text;
            ++*at;
        } else if (token.kind == TS_WORD) {
            struct slice *previous = slice_slice_map_get(reader->constants, token.text);
            if (!previous)
                return false;
            value = *previous;
            ++*at;
        } else if (ts_is(t, *at, "(")) {
            ++*at;
            TRY(constant(reader, at, depth + 1, &value));
            if (!ts_is(t, (*at)++, ")"))
                return false;
        } else if (ts_is(t, *at, "`")) {
            ++*at;
            while (*at < token.mate) {
                if (t.at[*at].kind == TS_QUASI) {
                    put(&parts, t.at[(*at)++].text);
                    continue;
                }
                if (!ts_is(t, (*at)++, "{"))
                    return false;
                struct slice substitution;
                TRY(constant(reader, at, depth + 1, &substitution));
                if (!ts_is(t, (*at)++, "}"))
                    return false;
                put(&parts, substitution);
            }
            ++*at;
        } else if (reader->in_place && ts_is(t, *at, "[")) {
            TRY(joined(reader, at, depth + 1, &value));
        } else {
            return false;
        }
        put(&parts, value);
        if (ts_is(t, *at, "as") && ts_is(t, *at + 1, "const"))
            *at += 2;
        if (!ts_is(t, *at, "+"))
            break;
        ++*at;
    }
    *out = built(&parts);
    return true;
}

bool ts_constant_grants(struct ts_tokens tokens, uint32_t start, uint32_t end,
                        struct slice_slice_map constants, bool in_place, struct slice *literal) {
    struct grant_reader reader = {.tokens = tokens, .constants = constants, .in_place = in_place};
    return constant(&reader, &start, 0, literal) && start == end;
}

bool ts_grant_export(const struct ts_module *file, struct syntax_span *span, struct slice *value) {
    struct ts_tokens t = file->tokens;
    bool exported = false;
    for (uint32_t i = 0; i + 2 < t.count; i = ts_next(t, i)) {
        if (ts_is(t, i, "export") && ts_is(t, i + 1, "const") && ts_is(t, i + 2, "grants")) {
            exported = true;
            break;
        }
    }
    if (!exported)
        return false;
    struct grant_reader reader = {.tokens = t};
    for (uint32_t i = 0; i + 3 < t.count; i = ts_next(t, i)) {
        if (!ts_is(t, i, "const") || t.at[i + 1].kind != TS_WORD)
            continue;
        struct slice name = t.at[i + 1].text;
        reader.in_place = i && ts_is(t, i - 1, "export") && slice_is(name, "grants");
        uint32_t at = i + 2;
        if (ts_is(t, at, ":") && ts_is(t, at + 1, "string"))
            at += 2;
        if (!ts_is(t, at, "="))
            continue;
        ++at;
        struct slice literal;
        if (!constant(&reader, &at, 0, &literal))
            continue;
        bool ended = at == t.count || ts_is(t, at, ";");
        if (!ended && !ts_is(t, at, ",")) {
            struct slice gap = slice_range(file->text, t.at[at - 1].end, t.at[at].start);
            ended = slice_contains(gap, TEXT("\n")) || slice_contains(gap, TEXT("\r"));
        }
        if (!ended)
            continue;
        if (!reader.in_place) {
            slice_slice_map_put(&reader.constants, name, literal);
            continue;
        }
        uint32_t end = t.at[ts_is(t, at, ";") ? at : at - 1].end;
        *span = ts_span(file->text, t.at[i - 1].start, end);
        *value = literal;
        return true;
    }
    return false;
}

void ts_read_grants(const struct ts_module *file, struct fetch_grants *grants, struct slice_list *secrets) {
    struct syntax_span span;
    struct slice literal;
    if (!ts_grant_export(file, &span, &literal))
        return;
    struct slice_list fetch = {};
    EACH (raw, slice_lines(literal)) {
        struct slice line = slice_trim(*raw);
        struct slice_list words = slice_split_whitespace(line);
        if (!words.count)
            continue;
        if (slice_is(line, "timers") || slice_is(words.at[0], "sqlite.open")) {
            *secrets = (struct slice_list){};
            return;
        }
        if (slice_is(words.at[0], "net.fetch"))
            PUSH(&fetch, line);
        if (slice_in(words.at[0], "secret.keep", "secret.hold"))
            PUSH(secrets, line);
    }
    *grants = (struct fetch_grants){span, fetch};
}
#endif
