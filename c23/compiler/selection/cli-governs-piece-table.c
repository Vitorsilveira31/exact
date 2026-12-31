// piece-table/src/lib.rs, revision.rs and source.rs
#include "cli-governs-internal.h"

// ---- piece-table/src/lib.rs ---------------------------------------------------------

bool piece_table_under(struct slice path, struct slice prefix) {
    if (!prefix.length)
        return true;
    if (!slice_starts(path, prefix))
        return false;
    return path.length == prefix.length || path.at[prefix.length] == '/';
}

static struct slice piece_error(struct slice path, struct slice reason) {
    return format("pieces.toml#piece[{}]: {}", path, reason);
}

static bool growth_list_equal(struct piece_table_growth_list a, struct piece_table_growth_list b) {
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (a.at[i].count != b.at[i].count || !slice_equal(a.at[i].reason, b.at[i].reason))
            return false;
    return true;
}

static bool parse_row(const struct json *table, struct piece_table_row *out, struct slice *error) {
    const struct slice invalid = TEXT("state a nonnegative base and distinct [integer, reason] growths");
    struct piece_table_row row = {};
    struct json metadata = json_clone(*table);
    if (metadata.kind != JSON_OBJECT) {
        *error = invalid;
        return false;
    }
    struct json value = {};
    if (slice_json_map_remove(&metadata.object, TEXT("ceiling"), &value)) {
        int64_t base;
        if (!governs_json_integer(&value, &base) || base < 0) {
            *error = invalid;
            return false;
        }
        row.has_base = true;
        row.base = base;
    }
    if (slice_json_map_remove(&metadata.object, TEXT("grow"), &value)) {
        row.has_growth = true;
        if (value.kind != JSON_ARRAY) {
            *error = invalid;
            return false;
        }
        EACH (item, value.array) {
            if (item->kind != JSON_ARRAY || item->array.count != 2) {
                *error = invalid;
                return false;
            }
            int64_t count;
            if (!governs_json_integer(&item->array.at[0], &count) || item->array.at[1].kind != JSON_STRING) {
                *error = invalid;
                return false;
            }
            PUSH(&row.growth, ((struct piece_table_growth){count, item->array.at[1].string}));
        }
    }
    if ((row.has_growth && !row.has_base)) {
        *error = invalid;
        return false;
    }
    EACH (entry, row.growth)
        if (!slice_trim(entry->reason).length) {
            *error = invalid;
            return false;
        }
    if (row.growth.count > 1) {
        for (uint32_t i = 0; i < row.growth.count; i++)
            for (uint32_t j = 0; j < i; j++)
                if (row.growth.at[i].count == row.growth.at[j].count
                    && slice_equal(row.growth.at[i].reason, row.growth.at[j].reason)) {
                    *error = invalid;
                    return false;
                }
    }
    if (row.has_base) {
        __int128 sum = row.base;
        EACH (entry, row.growth)
            sum += entry->count;
        if (sum < 0 || (unsigned __int128)sum > (unsigned __int128)SIZE_MAX) {
            *error = TEXT("ceiling sum must fit a nonnegative count");
            return false;
        }
        row.has_total = true;
        row.total = (size_t)sum;
    }
    row.metadata = metadata;
    *out = row;
    return true;
}

static uint32_t error_offset(struct slice text, struct slice error) {
    const struct slice prefix = TEXT("TOML parse error at line ");
    const struct slice column_prefix = TEXT(", column ");
    if (!slice_starts(error, prefix))
        return 0;
    struct slice rest = slice_from(error, prefix.length);
    uint32_t line = 0, line_end = 0;
    while (line_end < rest.length && is_digit(rest.at[line_end])) {
        line = line * 10 + (uint32_t)(rest.at[line_end] - '0');
        line_end++;
    }
    uint32_t column = 1;
    if (!slice_starts(slice_from(rest, line_end), column_prefix))
        return 0;
    struct slice column_text = slice_from(rest, line_end + column_prefix.length);
    for (uint32_t c = 0; c < column_text.length && is_digit(column_text.at[c]); c++)
        column = column * 10 + (uint32_t)(column_text.at[c] - '0');
    if (!line)
        return 0;
    uint32_t offset = 0, current = 1;
    while (offset < text.length && current < line) {
        if (text.at[offset] == '\n')
            current++;
        offset++;
    }
    uint32_t column_index = 1;
    uint32_t advance = offset;
    while (advance < text.length && column_index < column) {
        advance++;
        while (advance < text.length && ((unsigned char)text.at[advance] & 0xc0) == 0x80)
            advance++;
        column_index++;
    }
    return advance > text.length ? text.length : advance;
}

static struct slice table_path_at_error(struct slice text, struct slice error) {
    uint32_t at = error_offset(text, error);
    uint32_t start = 0;
    uint32_t found = slice_rfind(slice_to(text, at), TEXT("[[piece]]"));
    if (found != NONE)
        start = found;
    uint32_t end = text.length;
    uint32_t next = slice_find(text, TEXT("[[piece]]"), at);
    if (next != NONE)
        end = next;
    struct slice region = slice_range(text, start, end);
    struct slice_list lines = slice_lines(region);
    EACH (line, lines) {
        struct slice key, value;
        if (!slice_split_once(*line, TEXT("="), &key, &value))
            continue;
        if (!slice_equal(slice_trim(key), TEXT("path")))
            continue;
        struct slice path = slice_trim(value);
        while (path.length && (path.at[0] == '\'' || path.at[0] == '"'))
            path = slice_from(path, 1);
        while (path.length && (path.at[path.length - 1] == '\'' || path.at[path.length - 1] == '"'))
            path.length--;
        return path;
    }
    return TEXT("unknown");
}

static bool parse_rows(struct slice text, struct piece_table_rows *out, struct slice *error) {
    struct json table = {};
    struct slice parse_error = {};
    if (!toml_parse(text, &table, &parse_error)) {
        struct slice path = table_path_at_error(text, parse_error);
        struct slice message = governs_trim_ascii_end(parse_error);
        *error = piece_error(path, format("{}; repair the row before merging", message));
        return false;
    }
    if (table.kind != JSON_OBJECT) {
        *error = piece_error(TEXT("unknown"), TEXT("use [[piece]] rows"));
        return false;
    }
    struct json *piece = json_get(&table, TEXT("piece"));
    if (!piece)
        return true;
    if (piece->kind != JSON_ARRAY) {
        *error = piece_error(TEXT("unknown"), TEXT("use [[piece]] rows"));
        return false;
    }
    struct piece_table_rows rows = {};
    EACH (item, piece->array) {
        if (item->kind != JSON_OBJECT) {
            *error = piece_error(TEXT("unknown"), TEXT("use [[piece]] rows"));
            return false;
        }
        struct json *path_value = json_get(item, TEXT("path"));
        if (!path_value || path_value->kind != JSON_STRING) {
            *error = piece_error(TEXT("unknown"), TEXT("name the row's path"));
            return false;
        }
        struct slice path = path_value->string;
        struct piece_table_row row = {};
        if (!parse_row(item, &row, error)) {
            *error = piece_error(path, *error);
            return false;
        }
        if (piece_table_rows_has(rows, path)) {
            *error = piece_error(path, TEXT("duplicate row; keep one row per piece"));
            return false;
        }
        piece_table_rows_put(&rows, path, row);
    }
    *out = rows;
    return true;
}

static bool row_retains_growth(const struct piece_table_row *self, const struct piece_table_row *next) {
    bool appends = self->has_base == next->has_base && (!self->has_base || self->base == next->base);
    if (appends) {
        uint32_t next_index = 0;
        for (uint32_t i = 0; i < self->growth.count && appends; i++) {
            const struct piece_table_growth *entry = &self->growth.at[i];
            bool found = false;
            while (next_index < next->growth.count) {
                const struct piece_table_growth *candidate = &next->growth.at[next_index++];
                if (candidate->count == entry->count && slice_equal(candidate->reason, entry->reason)) {
                    found = true;
                    break;
                }
            }
            if (!found)
                appends = false;
        }
    }
    if (!appends) {
        bool folded = next->has_total && self->has_total && next->total == self->total
                      && next->has_base && next->base >= 0 && (size_t)next->base == self->total
                      && next->has_growth && next->growth.count == 0
                      && json_equal(self->metadata, next->metadata);
        if (!folded)
            return false;
    }
    return true;
}

static struct slice growth_error(struct slice path) {
    return piece_error(path, TEXT("retain existing growths in order without editing them; fold only an "
                                  "otherwise unchanged row to its sum with grow = []"));
}

bool piece_table_ceiling(struct json row, bool *some, size_t *out, struct slice *error) {
    struct piece_table_row parsed = {};
    if (!parse_row(&row, &parsed, error))
        return false;
    *some = parsed.has_total;
    if (parsed.has_total)
        *out = parsed.total;
    return true;
}

bool piece_table_validate(struct slice text, struct slice *error) {
    struct piece_table_rows rows = {};
    return parse_rows(text, &rows, error);
}

bool piece_table_ceilings(struct slice text, struct slice_size_map *out, struct slice *error) {
    struct piece_table_rows rows = {};
    if (!parse_rows(text, &rows, error))
        return false;
    EACH (entry, rows) {
        if (!entry->value.has_total)
            continue;
        slice_size_map_put(out, entry->key, entry->value.total);
    }
    return true;
}

bool piece_table_transition(struct slice before, struct slice after, struct slice *error) {
    struct piece_table_rows old = {}, next = {};
    if (!parse_rows(after, &next, error))
        return false;
    if (!parse_rows(before, &old, error))
        return false;
    EACH (entry, old) {
        const struct piece_table_row *a = &entry->value;
        const struct piece_table_row *b = piece_table_rows_get(next, entry->key);
        if (b && a->has_base && b->has_base && !row_retains_growth(a, b)) {
            *error = growth_error(entry->key);
            return false;
        }
    }
    return true;
}

// ---- piece-table/src/revision.rs ----------------------------------------------------

MAP(governs_u128_map, struct slice, unsigned __int128, slice_order);

static struct slice parent_of_path(struct slice path) {
    uint32_t at = slice_rfind(path, TEXT("/"));
    if (at == NONE)
        return (struct slice){nullptr, 0};
    return slice_to(path, at);
}

static struct slice_option rows_owner(const struct piece_table_rows *rows, struct slice path) {
    struct slice_option result = {};
    struct slice current = path;
    for (;;) {
        if (piece_table_rows_has(*rows, current)) {
            result.some = true;
            result.value = current;
            return result;
        }
        uint32_t at = slice_rfind(current, TEXT("/"));
        if (at == NONE)
            return result;
        current = slice_to(current, at);
    }
}

static struct slice_option parent_option(struct slice path) {
    struct slice_option result = {};
    uint32_t at = slice_rfind(path, TEXT("/"));
    if (at != NONE) {
        result.some = true;
        result.value = slice_to(path, at);
    }
    return result;
}

static struct slice u128_text(unsigned __int128 value) {
    if (!value)
        return TEXT("0");
    char digits[48];
    uint32_t count = 0;
    while (value) {
        digits[count++] = (char)('0' + (int)(value % 10));
        value /= 10;
    }
    char *text = allocate(count);
    for (uint32_t i = 0; i < count; i++)
        text[i] = digits[count - 1 - i];
    return (struct slice){text, count};
}

static bool message_has_reason(struct slice message) {
    const struct slice label = TEXT("Ceiling-Reason:");
    struct slice_list lines = slice_lines(message);
    EACH (line, lines) {
        struct slice rest;
        if (slice_strip_prefix(*line, label, &rest) && slice_trim(rest).length)
            return true;
    }
    return false;
}

static bool revision_transition_retiring(struct slice before, struct slice after, struct slice message,
                                         const struct slice_set *retired, struct piece_table_revision *out,
                                         struct slice *error) {
    struct piece_table_rows old = {}, next = {};
    if (!parse_rows(before, &old, error))
        return false;
    if (!parse_rows(after, &next, error))
        return false;
    bool has_reason = message_has_reason(message);
    struct slice_list failures = {};
    struct governs_u128_map absorbed = {}, divided = {};
    struct slice_size_map checked = {};

    EACH (entry, old) {
        struct slice path = entry->key;
        const struct piece_table_row *previous = &entry->value;
        const struct piece_table_row *replacement = piece_table_rows_get(next, path);
        if ((replacement && (replacement->has_total || !previous->has_total))
            || (retired && slice_set_has(*retired, path)))
            continue;
        struct slice_option covering = {};
        struct slice_option parent = parent_option(path);
        if (parent.some) {
            struct slice_option owner = rows_owner(&next, parent.value);
            if (owner.some) {
                const struct piece_table_row *covering_row = piece_table_rows_get(next, owner.value);
                if (!previous->has_total || (covering_row && covering_row->has_total))
                    covering = owner;
            }
        }
        if (covering.some) {
            unsigned __int128 *total = governs_u128_map_entry(&absorbed, covering.value, nullptr);
            *total += previous->has_total ? (unsigned __int128)previous->total : 0;
        } else {
            struct slice ceiling = previous->has_total ? TEXT(" with a ceiling") : TEXT("");
            PUSH(&failures, piece_error(path, format("retain the row or name a covering parent{}", ceiling)));
        }
    }

    EACH (entry, next) {
        struct slice path = entry->key;
        const struct piece_table_row *row = &entry->value;
        if (!row->has_total)
            continue;
        size_t limit = row->total;
        const struct piece_table_row *previous = piece_table_rows_get(old, path);
        bool prior_some = previous && previous->has_total;
        size_t prior_limit = prior_some ? previous->total : 0;
        if (prior_some) {
            bool first = previous->has_growth && previous->growth.count > 0 && !row->has_growth;
            if (first) {
                if (limit < prior_limit || !has_reason)
                    PUSH(&failures,
                         piece_error(path, TEXT("retain grow or fold at least its effective ceiling and give a "
                                                "Ceiling-Reason in the commit message")));
            } else if (row->has_growth
                       && !(previous->has_growth
                            && growth_list_equal(row->growth, previous->growth))) {
                if (!row_retains_growth(previous, row))
                    PUSH(&failures, growth_error(path));
            } else if (limit > prior_limit && !has_reason) {
                PUSH(&failures,
                     piece_error(path, TEXT("give a Ceiling-Reason in the commit message for the increase")));
            }
        } else {
            if (row->has_growth)
                PUSH(&failures, piece_error(path, TEXT("give the new row a single ceiling without grow")));
            struct slice_option parent = parent_option(path);
            if (parent.some) {
                struct slice_option covering = rows_owner(&old, parent.value);
                if (covering.some) {
                    const struct piece_table_row *covering_row = piece_table_rows_get(old, covering.value);
                    if (covering_row && covering_row->has_total) {
                        unsigned __int128 *total = governs_u128_map_entry(&divided, covering.value, nullptr);
                        *total += (unsigned __int128)limit;
                    }
                }
            }
        }
        if (!prior_some || limit < prior_limit || governs_u128_map_has(absorbed, path))
            slice_size_map_put(&checked, path, limit);
    }

    EACH (entry, absorbed) {
        struct slice path = entry->key;
        unsigned __int128 minimum = entry->value;
        const struct piece_table_row *old_row = piece_table_rows_get(old, path);
        if (old_row && old_row->has_total)
            minimum += (unsigned __int128)old_row->total;
        const struct piece_table_row *row = piece_table_rows_get(next, path);
        if (row && row->has_total && (unsigned __int128)row->total < minimum)
            PUSH(&failures,
                 piece_error(path,
                             format("raise the ceiling to at least the combined ceiling {}", u128_text(minimum))));
    }

    EACH (entry, divided) {
        struct slice path = entry->key;
        unsigned __int128 children = entry->value;
        struct slice_option covering = rows_owner(&next, path);
        unsigned __int128 remaining = 0;
        if (covering.some) {
            const struct piece_table_row *row = piece_table_rows_get(next, covering.value);
            if (row && row->has_total)
                remaining = (unsigned __int128)row->total;
        }
        const struct piece_table_row *old_row = piece_table_rows_get(old, path);
        unsigned __int128 previous = old_row && old_row->has_total ? (unsigned __int128)old_row->total : 0;
        unsigned __int128 total = remaining + children;
        if (total > previous && !has_reason)
            PUSH(&failures,
                 piece_error(path, format("the split leaves {} lines of allowance from {}; transfer the child "
                                          "ceilings or give a Ceiling-Reason for the increase",
                                          u128_text(total), u128_text(previous))));
    }
    *out = (struct piece_table_revision){next, checked, failures};
    return true;
}

bool piece_table_revision_transition(struct slice before, struct slice after, struct slice message,
                                     struct piece_table_revision *out, struct slice *error) {
    struct slice_set retired = {};
    return revision_transition_retiring(before, after, message, &retired, out, error);
}

bool piece_table_revision_transition_retiring(struct slice before, struct slice after, struct slice message,
                                              const struct slice_set *retired, struct piece_table_revision *out,
                                              struct slice *error) {
    return revision_transition_retiring(before, after, message, retired, out, error);
}

struct slice_option piece_table_revision_source_owner(const struct piece_table_revision *revision, struct slice file) {
    struct slice_option result = {};
    struct slice_option owner = rows_owner(&revision->rows, file);
    if (!owner.some)
        return result;
    if (!slice_size_map_has(revision->checked_ceilings, owner.value))
        return result;
    result.some = true;
    result.value = owner.value;
    return result;
}

// ---- piece-table/src/source.rs ------------------------------------------------------

bool piece_table_is_counted(struct slice file) {
    uint32_t slash = slice_rfind(file, TEXT("/"));
    struct slice parent = slash == NONE ? (struct slice){nullptr, 0} : slice_to(file, slash);
    struct slice name = slash == NONE ? file : slice_from(file, slash + 1);
    struct slice_option extension = path_extension(name);
    bool counted = extension.some
                   && slice_in(extension.value, "rs", "swift", "c", "h", "js", "mjs", "ts", "java");
    if (!counted)
        return false;
    struct slice_list parts = slice_split(parent, TEXT("/"));
    EACH (part, parts)
        if (slice_is(*part, "tests"))
            return false;
    if (slice_is(name, "tests.rs"))
        return false;
    const struct slice tests_suffix = TEXT("_tests.rs");
    if (name.length >= tests_suffix.length && slice_ends(name, tests_suffix))
        return false;
    if (slice_contains(name, TEXT(".test.")))
        return false;
    return true;
}

enum string_literal_kind : uint8_t { STRING_NONE, STRING_QUOTED, STRING_RAW };
struct rust_lines {
    size_t comment_depth;
    enum string_literal_kind string_kind;
    size_t raw_hashes;
};

static uint32_t skip_to(struct slice line, bool (*predicate)(unsigned char)) {
    for (uint32_t i = 1; i < line.length; i++)
        if (predicate((unsigned char)line.at[i]))
            return i;
    return line.length;
}

static bool is_slash_or_star(unsigned char b) { return b == '/' || b == '*'; }
static bool is_quote_or_backslash(unsigned char b) { return b == '"' || b == '\\'; }
static bool is_quote(unsigned char b) { return b == '"'; }

static uint32_t word_len_bytes(struct slice line) {
    uint32_t count = 0;
    while (count < line.length) {
        unsigned char b = (unsigned char)line.at[count];
        if (!(is_ascii_alphanumeric(b) || b == '_' || b >= 0x80))
            break;
        count++;
    }
    return count;
}

static bool char_literal(struct slice body, uint32_t *consumed) {
    uint32_t width = 0;
    if (body.length >= 2 && body.at[0] == '\\' && body.at[1] == 'x') {
        width = 4;
    } else if (body.length >= 3 && body.at[0] == '\\' && body.at[1] == 'u' && body.at[2] == '{') {
        uint32_t close = NONE;
        for (uint32_t i = 3; i < body.length; i++)
            if (body.at[i] == '}') {
                close = i;
                break;
            }
        if (close == NONE)
            return false;
        width = close + 1;
    } else if (body.length >= 1 && body.at[0] == '\\') {
        width = 2;
    } else if (body.length == 0 || body.at[0] == '\'') {
        return false;
    } else {
        unsigned char b = (unsigned char)body.at[0];
        uint32_t leading = 0;
        for (unsigned char mask = 0x80; mask && (b & mask); mask >>= 1)
            leading++;
        width = leading ? leading : 1;
    }
    if (width >= body.length || body.at[width] != '\'')
        return false;
    *consumed = width + 2;
    return true;
}

static uint32_t rust_string_byte(struct rust_lines *state, struct slice line) {
    if (state->string_kind == STRING_QUOTED) {
        if (line.length >= 2 && line.at[0] == '\\')
            return 2;
        if (line.at[0] == '"') {
            state->string_kind = STRING_NONE;
            return 1;
        }
        return skip_to(line, is_quote_or_backslash);
    }
    if (line.at[0] == '"' && line.length - 1 >= state->raw_hashes) {
        bool all = true;
        for (size_t i = 0; i < state->raw_hashes; i++)
            if (line.at[1 + i] != '#') {
                all = false;
                break;
            }
        if (all) {
            state->string_kind = STRING_NONE;
            return (uint32_t)(1 + state->raw_hashes);
        }
    }
    return skip_to(line, is_quote);
}

static uint32_t rust_code_byte(struct rust_lines *state, struct slice line) {
    if (line.at[0] == '\'') {
        uint32_t consumed = 0;
        if (char_literal(slice_from(line, 1), &consumed)) {
            return consumed;
        }
        return 1;
    }
    if (line.at[0] == '"') {
        state->string_kind = STRING_QUOTED;
        return 1;
    }
    bool raw_prefix = line.at[0] == 'r'
                      || (line.length >= 2 && (line.at[0] == 'b' || line.at[0] == 'c')
                          && line.at[1] == 'r');
    if (raw_prefix) {
        uint32_t prefix = line.at[0] == 'r' ? 1 : 2;
        struct slice body = slice_from(line, prefix);
        uint32_t hashes = 0;
        while (hashes < body.length && body.at[hashes] == '#')
            hashes++;
        if (hashes < body.length && body.at[hashes] == '"') {
            state->string_kind = STRING_RAW;
            state->raw_hashes = hashes;
            return prefix + hashes + 1;
        }
        if (prefix == 1 && hashes == 1)
            return 2 + word_len_bytes(slice_from(body, 1));
        return word_len_bytes(line);
    }
    uint32_t len = word_len_bytes(line);
    return len ? len : 1;
}

static bool rust_line_has_code(struct rust_lines *state, struct slice line) {
    line = governs_trim_ascii_start(line);
    if (state->comment_depth == 0 && state->string_kind == STRING_NONE && slice_starts(line, TEXT("//")))
        return false;
    bool has_slash_or_quote = false;
    for (uint32_t i = 0; i < line.length; i++)
        if (line.at[i] == '/' || line.at[i] == '"') {
            has_slash_or_quote = true;
            break;
        }
    if (!has_slash_or_quote)
        return state->comment_depth == 0 && line.length != 0;
    bool code = false;
    while (line.length) {
        unsigned char byte = (unsigned char)line.at[0];
        uint32_t consumed = 0;
        if (state->string_kind == STRING_NONE && line.length >= 2 && line.at[0] == '/'
            && line.at[1] == '*') {
            state->comment_depth++;
            consumed = 2;
        } else if (state->string_kind == STRING_NONE && line.length >= 2 && line.at[0] == '*'
                   && line.at[1] == '/' && state->comment_depth > 0) {
            state->comment_depth--;
            consumed = 2;
        } else if (state->comment_depth > 0) {
            consumed = skip_to(line, is_slash_or_star);
        } else if (state->string_kind == STRING_NONE && line.length >= 2 && line.at[0] == '/'
                   && line.at[1] == '/') {
            break;
        } else {
            if (!governs_ascii_whitespace(byte))
                code = true;
            consumed = state->string_kind == STRING_NONE ? rust_code_byte(state, line)
                                                          : rust_string_byte(state, line);
        }
        line = slice_from(line, consumed);
    }
    return code;
}

size_t piece_table_source_lines(struct slice file, struct slice text) {
    const struct slice rs = TEXT(".rs");
    if (file.length < rs.length || !slice_ends(file, rs)) {
        struct slice_list lines = slice_lines(text);
        return lines.count;
    }
    struct rust_lines scanner = {};
    size_t count = 0;
    struct slice_list lines = slice_lines(text);
    EACH (line, lines)
        if (rust_line_has_code(&scanner, *line))
            count++;
    return count;
}
