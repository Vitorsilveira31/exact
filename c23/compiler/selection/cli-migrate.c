// cli/src/ops/release/migration.rs and contract/syntax/src/parser/migration.rs.
#include "cli-migrate.h"
#include "cli-fix.h"
#include "../base/file.h"
#include "../driver/driver.h"
#include "../syntax/syntax.h"
#include <math.h>
#include <string.h>

static struct cli_outcome migration_refusal(struct slice message) {
    struct json_list findings = {};
    PUSH(&findings, cli_diagnostic_new(&CHECK_FINDING, message));
    return cli_outcome_refused(findings);
}

static uint32_t byte_at_line_column(struct slice source, uint32_t line, uint32_t column) {
    uint32_t offset = 0, current = 1;
    while (offset < source.length && current < line)
        if (source.at[offset++] == '\n')
            current++;
    uint32_t at = offset + (column ? column - 1 : 0);
    if (at > source.length)
        at = source.length;
    while (at > 0 && at < source.length && ((uint8_t)source.at[at] & 0xC0) == 0x80)
        at--;
    return at;
}

static bool has_flag(const struct cli_session_params *params, struct slice flag) {
    EACH (arg, params->argv)
        if (slice_equal(*arg, flag))
            return true;
    return false;
}

static struct slice apply_migration(struct slice source, struct migrate_edit_list edits) {
    struct migration_edit_offset {
        uint32_t start;
        uint32_t end;
        struct slice text;
    } *ordered = edits.count ? allocate(sizeof(*ordered) * edits.count) : nullptr;
    for (uint32_t i = 0; i < edits.count; i++) {
        struct migrate_edit edit = edits.at[i];
        ordered[i] = (struct migration_edit_offset){
            byte_at_line_column(source, edit.start.line, edit.start.col),
            byte_at_line_column(source, edit.end.line, edit.end.end_col),
            edit.text,
        };
    }
    for (uint32_t i = 1; i < edits.count; i++) {
        struct migration_edit_offset item = ordered[i];
        uint32_t j = i;
        while (j && (ordered[j - 1].start > item.start
                     || (ordered[j - 1].start == item.start && ordered[j - 1].end > item.end))) {
            ordered[j] = ordered[j - 1];
            j--;
        }
        ordered[j] = item;
    }
    struct builder out = {};
    uint32_t cursor = 0;
    for (uint32_t i = 0; i < edits.count; i++) {
        uint32_t start = ordered[i].start;
        uint32_t end = ordered[i].end;
        if (start < cursor || end < start || end > source.length)
            return source;
        put(&out, slice_range(source, cursor, start));
        put(&out, ordered[i].text);
        cursor = end;
    }
    put(&out, slice_range(source, cursor, source.length));
    return built(&out);
}

static struct slice trim_ascii(struct slice text) {
    uint32_t start = 0, end = text.length;
    while (start < end && (text.at[start] == ' ' || text.at[start] == '\t' || text.at[start] == '\r'))
        start++;
    while (end > start
           && (text.at[end - 1] == ' ' || text.at[end - 1] == '\t' || text.at[end - 1] == '\r'))
        end--;
    return slice_range(text, start, end);
}

static struct raw_token *source_token_at(struct raw_token_list tokens, struct slice source,
                                         struct slice code) {
    uint32_t offset = (uint32_t)(code.at - source.at);
    uint32_t low = 0, high = tokens.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (tokens.at[middle].start < offset)
            low = middle + 1;
        else
            high = middle;
    }
    return low < tokens.count && tokens.at[low].start == offset ? &tokens.at[low] : nullptr;
}

static bool source_token_starts(struct raw_token_list tokens, struct slice source, struct slice code,
                                struct slice word) {
    struct raw_token *token = source_token_at(tokens, source, code);
    return token && token->kind == RAW_KIND_IDENT && slice_equal(raw_token_text(*token, source), word);
}

static uint32_t source_line_comment(struct raw_token_list tokens, struct slice source,
                                    struct slice line) {
    uint32_t start = (uint32_t)(line.at - source.at);
    uint32_t end = start + line.length;
    uint32_t low = 0, high = tokens.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (tokens.at[middle].start < start)
            low = middle + 1;
        else
            high = middle;
    }
    for (uint32_t i = low; i < tokens.count && tokens.at[i].start < end; i++)
        if (tokens.at[i].kind == RAW_KIND_COMMENT)
            return tokens.at[i].start - start;
    return NONE;
}

static bool shape_name(struct slice name) {
    if (!name.length)
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        char c = name.at[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'
              || (i && c >= '0' && c <= '9')))
            return false;
    }
    return true;
}

static struct slice rewrite_slate_tokens(struct slice source);

static struct slice rewrite_slate_template(struct slice source) {
    struct builder out = {};
    uint32_t cursor = 0;
    bool changed = false;
    for (uint32_t i = 0; i < source.length;) {
        if (source.at[i] == '\\' && i + 1 < source.length) {
            i += 2;
            continue;
        }
        if (source.at[i] != '$' || i + 1 >= source.length || source.at[i + 1] != '{') {
            i++;
            continue;
        }
        struct size_option close = lexer_template_expr_end(slice_from(source, i + 2));
        if (!close.some)
            break;
        uint32_t expr_start = i + 2;
        uint32_t expr_end = expr_start + (uint32_t)close.value;
        put(&out, slice_range(source, cursor, expr_start));
        put(&out, rewrite_slate_tokens(slice_range(source, expr_start, expr_end)));
        changed = true;
        cursor = expr_end;
        i = expr_end + 1;
    }
    if (!changed)
        return source;
    put(&out, slice_from(source, cursor));
    return built(&out);
}

static struct slice rewrite_slate_tokens(struct slice source) {
    struct raw_token_list tokens = lex_raw_scan_raw(source);
    struct builder out = {};
    uint32_t cursor = 0;
    for (uint32_t i = 0; i < tokens.count; i++) {
        struct raw_token token = tokens.at[i];
        struct slice replacement = {};
        uint32_t end = token.end;
        bool revisit_next = false;
        uint32_t previous = i, next = i + 1;
        while (previous && raw_token_is_trivia(tokens.at[previous - 1]))
            previous--;
        while (next < tokens.count && raw_token_is_trivia(tokens.at[next]))
            next++;
        struct slice word = token.kind == RAW_KIND_IDENT ? raw_token_text(token, source) : (struct slice){};
        struct slice punct = token.kind == RAW_KIND_PUNCT ? raw_token_text(token, source) : (struct slice){};
        uint32_t prior = previous;
        if (token.kind == RAW_KIND_TEMPLATE) {
            struct slice templ = raw_token_text(token, source);
            struct slice converted = rewrite_slate_template(templ);
            if (!slice_equal(templ, converted))
                replacement = converted;
        } else if (slice_is(punct, ":") && prior > 0
            && slice_is(raw_token_text(tokens.at[prior - 1], source), ")")) {
            for (uint32_t j = prior - 1; j > 0; j--) {
                struct raw_token before = tokens.at[j - 1];
                if (before.line != token.line)
                    break;
                if (before.kind == RAW_KIND_PUNCT && slice_is(raw_token_text(before, source), "="))
                    break;
                if (before.kind == RAW_KIND_IDENT && slice_is(raw_token_text(before, source), "fn")) {
                    replacement = TEXT(" ->");
                    break;
                }
            }
        } else if (token.kind == RAW_KIND_IDENT && slice_in(word, "and", "or", "not")) {
            struct slice before = previous ? raw_token_text(tokens.at[previous - 1], source) : (struct slice){};
            struct slice after = next < tokens.count ? raw_token_text(tokens.at[next], source) : (struct slice){};
            if (!slice_in(before, ".", "?.") && !slice_in(after, "=", ":"))
                replacement = slice_is(word, "and") ? TEXT("&&")
                              : slice_is(word, "or") ? TEXT("||")
                                                     : TEXT("!");
            if (slice_is(word, "not") && replacement.length && next < tokens.count
                && tokens.at[next].line == token.line) {
                end = tokens.at[next].start;
                revisit_next = true;
            }
        } else if (token.kind == RAW_KIND_IDENT && slice_is(word, "else") && next < tokens.count
                   && tokens.at[next].kind == RAW_KIND_IDENT
                   && slice_is(raw_token_text(tokens.at[next], source), "if")) {
            replacement = TEXT("elif");
            end = tokens.at[next].end;
        } else if (token.kind == RAW_KIND_IDENT && slice_is(word, "as") && next < tokens.count
                   && tokens.at[next].kind == RAW_KIND_IDENT
                   && slice_is(raw_token_text(tokens.at[next], source), "shape")) {
            replacement = TEXT("->");
            end = tokens.at[next].end;
        }
        if (!replacement.length)
            continue;
        put(&out, slice_range(source, cursor, token.start));
        put(&out, replacement);
        cursor = end;
        if (end > token.end && next < tokens.count)
            i = revisit_next ? next - 1 : next;
    }
    put(&out, slice_range(source, cursor, source.length));
    return built(&out);
}

static bool slate_block_header(struct slice code) {
    return slice_starts(code, TEXT("component ")) || slice_is(code, "view")
           || slice_starts(code, TEXT("if ")) || slice_starts(code, TEXT("else"))
           || slice_starts(code, TEXT("elif ")) || slice_starts(code, TEXT("for "))
           || slice_starts(code, TEXT("while ")) || slice_starts(code, TEXT("fn "))
           || slice_starts(code, TEXT("column ")) || slice_starts(code, TEXT("action "));
}

static struct slice rewrite_slate_blocks(struct slice source) {
    struct slice_list lines = slice_lines(source);
    struct raw_token_list tokens = lex_raw_scan_raw(source);
    struct builder out = {};
    uint32_t depth = 0;
    for (uint32_t i = 0; i < lines.count; i++) {
        struct slice line = lines.at[i], trimmed = trim_ascii(line);
        uint32_t comment_at = source_line_comment(tokens, source, trimmed);
        struct slice code = trim_ascii(comment_at == NONE ? trimmed : slice_range(trimmed, 0, comment_at));
        struct slice comment = comment_at == NONE ? (struct slice){} : slice_from(trimmed, comment_at);
        bool source_line = source_token_at(tokens, source, code) != nullptr;
        uint32_t indent = (uint32_t)(trimmed.at - line.at);
        bool close = slice_is(code, "}");
        if (source_line && close && depth) {
            depth--;
            if (comment.length) {
                put(&out, slice_range(line, 0, indent));
                put(&out, comment);
                put_byte(&out, '\n');
            }
            continue;
        }
        if (source_line && (slice_starts(code, TEXT("} else")) || slice_starts(code, TEXT("} elif")))
            && depth) {
            depth--;
            struct slice rest = trim_ascii(slice_from(code, 1));
            if (slice_starts(rest, TEXT("else if ")))
                rest = format("elif {}", slice_from(rest, 8));
            else if (slice_is(rest, "else"))
                rest = TEXT("else");
            if (rest.length && rest.at[rest.length - 1] == '{')
                rest = trim_ascii(slice_range(rest, 0, rest.length - 1));
            if (slate_block_header(rest)) {
                put(&out, slice_range(line, 0, indent));
                put(&out, rest);
                put_byte(&out, ':');
                if (comment.length) {
                    put_byte(&out, ' ');
                    put(&out, comment);
                }
                put_byte(&out, '\n');
                depth++;
                continue;
            }
        }
        bool opens = source_line && code.length && code.at[code.length - 1] == '{';
        if (opens) {
            struct slice head = trim_ascii(slice_range(code, 0, code.length - 1));
            opens = slate_block_header(head);
            if (!opens) {
                put(&out, line);
                put_byte(&out, '\n');
                continue;
            }
            put(&out, slice_range(line, 0, indent));
            put(&out, head);
            put_byte(&out, ':');
            if (comment.length) {
                put_byte(&out, ' ');
                put(&out, comment);
            }
            put_byte(&out, '\n');
            depth++;
            continue;
        }
        struct slice content = line;
        if (source_line && depth && code.length && code.at[code.length - 1] == ';') {
            uint32_t semi = (uint32_t)(code.at - line.at) + code.length - 1;
            content = slice_range(line, 0, semi);
            if (comment.length)
                content = format("{} {}", content, comment);
        }
        put(&out, content);
        put_byte(&out, '\n');
    }
    return built(&out);
}

static struct slice rewrite_legacy_enums(struct slice source) {
    struct slice_list lines = slice_lines(source);
    struct raw_token_list tokens = lex_raw_scan_raw(source);
    struct builder out = {};
    for (uint32_t i = 0; i < lines.count;) {
        struct slice line = lines.at[i], trimmed = trim_ascii(line);
        uint32_t comment_at = source_line_comment(tokens, source, trimmed);
        struct slice code = trim_ascii(comment_at == NONE ? trimmed : slice_range(trimmed, 0, comment_at));
        struct slice comment = comment_at == NONE ? (struct slice){} : slice_from(trimmed, comment_at);
        if (line.length != trimmed.length || !slice_starts(code, TEXT("enum "))
            || !source_token_starts(tokens, source, code, TEXT("enum"))
            || slice_find(code, TEXT("="), 0) != NONE) {
            put(&out, line);
            put_byte(&out, '\n');
            i++;
            continue;
        }
        struct slice name = trim_ascii(slice_from(code, 5));
        bool braced = name.length && name.at[name.length - 1] == '{';
        if (braced)
            name = trim_ascii(slice_range(name, 0, name.length - 1));
        if (!shape_name(name)) {
            put(&out, line);
            put_byte(&out, '\n');
            i++;
            continue;
        }
        struct slice_list variants = {};
        struct slice_list comments = {};
        uint32_t end = i + 1;
        for (; end < lines.count; end++) {
            struct slice row = lines.at[end], row_trimmed = trim_ascii(row);
            if (braced && slice_is(row_trimmed, "}"))
                break;
            if (!braced && row_trimmed.length && row.length == row_trimmed.length)
                break;
            uint32_t row_comment = source_line_comment(tokens, source, row_trimmed);
            struct slice row_code = trim_ascii(row_comment == NONE
                                                   ? row_trimmed
                                                   : slice_range(row_trimmed, 0, row_comment));
            struct slice row_suffix = row_comment == NONE ? (struct slice){}
                                                           : slice_from(row_trimmed, row_comment);
            if (!row_code.length) {
                if (row_suffix.length) {
                    PUSH(&variants, (struct slice){});
                    PUSH(&comments, row_suffix);
                }
                continue;
            }
            if (row_code.at[row_code.length - 1] == ';')
                row_code = trim_ascii(slice_range(row_code, 0, row_code.length - 1));
            PUSH(&variants, row_code);
            PUSH(&comments, row_suffix);
        }
        if (!variants.count) {
            put(&out, line);
            put_byte(&out, '\n');
            i++;
            continue;
        }
        put(&out, format("enum {} =", name));
        if (comment.length) {
            put_byte(&out, ' ');
            put(&out, comment);
        }
        put_byte(&out, '\n');
        for (uint32_t j = 0; j < variants.count; j++) {
            if (!variants.at[j].length) {
                put(&out, TEXT("  "));
                put(&out, comments.at[j]);
            } else {
                put(&out, TEXT("  | "));
                put(&out, variants.at[j]);
                if (comments.at[j].length) {
                    put_byte(&out, ' ');
                    put(&out, comments.at[j]);
                }
            }
            put_byte(&out, '\n');
        }
        i = braced && end < lines.count ? end + 1 : end;
    }
    return built(&out);
}

static struct slice rewrite_shape_blocks(struct slice source, bool *changed) {
    struct slice_list lines = slice_lines(source);
    struct raw_token_list tokens = lex_raw_scan_raw(source);
    struct builder out = {};
    *changed = false;
    for (uint32_t i = 0; i < lines.count;) {
        struct slice line = lines.at[i];
        struct slice trimmed = trim_ascii(line);
        uint32_t comment_at = source_line_comment(tokens, source, trimmed);
        struct slice code = comment_at == NONE ? trimmed : slice_range(trimmed, 0, comment_at);
        struct slice comment = comment_at == NONE ? (struct slice){} : slice_from(trimmed, comment_at);
        struct slice header = trim_ascii(code);
        bool component = slice_starts(header, TEXT("component ")) && header.at[header.length - 1] != ':';
        bool view = slice_is(header, "view");
        bool source_header = (component && source_token_starts(tokens, source, header, TEXT("component")))
                             || (view && source_token_starts(tokens, source, header, TEXT("view")));
        if (source_header) {
            uint32_t indent = (uint32_t)(trimmed.at - line.at);
            put(&out, slice_range(line, 0, indent));
            put(&out, header);
            put_byte(&out, ':');
            if (comment.length) {
                put_byte(&out, ' ');
                put(&out, comment);
            }
            put_byte(&out, '\n');
            *changed = true;
            i++;
            continue;
        }
        if (line.length != trimmed.length || !slice_starts(trimmed, TEXT("shape "))
            || !source_token_starts(tokens, source, code, TEXT("shape"))) {
            put(&out, line);
            put_byte(&out, '\n');
            i++;
            continue;
        }

        struct slice rest = trim_ascii(slice_from(code, 6));
        uint32_t brace = slice_find(rest, TEXT("{"), 0);
        struct slice name = brace == NONE ? trim_ascii(rest) : trim_ascii(slice_range(rest, 0, brace));
        if (name.length && name.at[name.length - 1] == ':')
            name = slice_range(name, 0, name.length - 1);
        if (!shape_name(name)) {
            put(&out, line);
            put_byte(&out, '\n');
            i++;
            continue;
        }

        bool braced = brace != NONE;
        struct slice after_brace = braced ? trim_ascii(slice_from(rest, brace + 1)) : (struct slice){};
        uint32_t close = braced ? slice_find(after_brace, TEXT("}"), 0) : NONE;
        bool inline_body = close != NONE;
        put(&out, format("type {} = {{", name));
        if (comment.length) {
            put_byte(&out, ' ');
            put(&out, comment);
        }
        put_byte(&out, '\n');
        if (inline_body) {
            struct slice fields = trim_ascii(slice_range(after_brace, 0, close));
            if (fields.length) {
                put(&out, TEXT("  "));
                put(&out, fields);
                if (fields.at[fields.length - 1] != ',')
                    put_byte(&out, ',');
                put_byte(&out, '\n');
            }
            put(&out, TEXT("}\n"));
            *changed = true;
            i++;
            continue;
        }

        uint32_t first = i + 1, end = first;
        while (end < lines.count) {
            struct slice field_line = lines.at[end];
            struct slice field_trimmed = trim_ascii(field_line);
            bool closing_brace = braced && slice_is(field_trimmed, "}");
            bool next_top_level = !braced && field_trimmed.length
                                  && field_line.length == field_trimmed.length;
            if (closing_brace || next_top_level)
                break;
            end++;
        }
        uint32_t trailing_blanks = 0;
        while (end > first && !trim_ascii(lines.at[end - 1]).length) {
            end--;
            trailing_blanks++;
        }
        for (uint32_t j = first; j < end; j++) {
            struct slice field_line = lines.at[j];
            struct slice field_trimmed = trim_ascii(field_line);
            if (!field_trimmed.length) {
                put_byte(&out, '\n');
                continue;
            }
            if (slice_starts(field_trimmed, TEXT("//"))) {
                put(&out, field_line);
                put_byte(&out, '\n');
                continue;
            }
            uint32_t field_comment = source_line_comment(tokens, source, field_trimmed);
            struct slice field_code = field_comment == NONE
                                          ? field_trimmed
                                          : trim_ascii(slice_range(field_trimmed, 0, field_comment));
            struct slice suffix = field_comment == NONE ? (struct slice){}
                                                        : slice_from(field_trimmed, field_comment);
            if (field_code.length && field_code.at[field_code.length - 1] == ';')
                field_code = trim_ascii(slice_range(field_code, 0, field_code.length - 1));
            put(&out, TEXT("  "));
            put(&out, field_code);
            if (field_code.length && field_code.at[field_code.length - 1] != ',')
                put_byte(&out, ',');
            if (suffix.length) {
                put_byte(&out, ' ');
                put(&out, suffix);
            }
            put_byte(&out, '\n');
        }
        put(&out, TEXT("}\n"));
        for (uint32_t j = 0; j < trailing_blanks; j++)
            put_byte(&out, '\n');
        i = end + trailing_blanks;
        if (braced && i < lines.count && slice_is(trim_ascii(lines.at[i]), "}"))
            i++;
        *changed = true;
    }
    struct slice rewritten = built(&out);
    return *changed ? rewritten : source;
}

static bool is_slate_legacy(struct slice id) {
    return slice_in(id, "syntax-legacy-shape", "syntax-legacy-enum", "syntax-legacy-fn-return",
                    "syntax-legacy-boolean-op", "syntax-legacy-else-if", "syntax-legacy-brace-block");
}

struct press_edit {
    uint32_t start, end;
    struct slice text;
};

struct press_edit_list {
    struct press_edit *at;
    uint32_t count, room;
};

struct press_row {
    const struct ast_attr *attr;
    struct slice name, text;
    uint32_t start, end;
};

struct press_migration {
    struct slice source;
    const struct ast_file *file;
    struct press_edit_list edits;
    struct slice *error;
};

static bool press_value_range(const struct press_migration *migration, const struct ast_attr *attr,
                              uint32_t *start, uint32_t *end) {
    struct syntax_span_syntax_span_pair_option range =
        name_spans_expression(&migration->file->names, &attr->value);
    if (!range.some)
        return false;
    *start = byte_at_line_column(migration->source, range.value.first.line, range.value.first.col);
    *end = byte_at_line_column(migration->source, range.value.second.line,
                               range.value.second.end_col);
    return *start <= *end;
}

static struct slice press_property(struct slice name) {
    if (slice_is(name, "-exact-press-background-color"))
        return TEXT("background-color");
    if (slice_is(name, "-exact-press-color"))
        return TEXT("color");
    if (slice_is(name, "-exact-press-scale"))
        return TEXT("scale");
    return (struct slice){};
}

static void press_add_edit(struct press_edit_list *edits, uint32_t start, uint32_t end,
                           struct slice text) {
    PUSH(edits, ((struct press_edit){start, end, text}));
}

static void press_list_projection(struct press_migration *migration, struct ast_attr_list attrs) {
    const struct ast_attr *appearance = nullptr, *style = nullptr;
    bool duplicate_appearance = false, duplicate_style = false, has_class = false;
    EACH (attr, attrs) {
        if (slice_is(attr->name, "appearance")) {
            duplicate_appearance |= appearance != nullptr;
            appearance = attr;
        } else if (slice_is(attr->name, "listStyle")) {
            duplicate_style |= style != nullptr;
            style = attr;
        } else if (slice_is(attr->name, "class")) {
            has_class = true;
        }
    }
    if (!appearance || duplicate_appearance || duplicate_style || has_class
        || appearance->value.kind != EXPR_STR)
        return;

    bool is_none = slice_is(appearance->value.str.text, "none");
    bool is_auto = slice_is(appearance->value.str.text, "auto");
    uint32_t name_start = byte_at_line_column(migration->source, appearance->span.line,
                                               appearance->span.col);
    uint32_t name_end = byte_at_line_column(migration->source, appearance->span.line,
                                             appearance->span.end_col);
    uint32_t value_start = 0, value_end = 0;
    if (!press_value_range(migration, appearance, &value_start, &value_end))
        return;

    if (!style && (is_none || is_auto)) {
        press_add_edit(&migration->edits, name_start, name_end, TEXT("listStyle"));
        if (is_auto)
            press_add_edit(&migration->edits, value_start, value_end, TEXT("\"inset-grouped\""));
        return;
    }
    if (is_auto && style && style->value.kind == EXPR_STR
        && slice_in(style->value.str.text, "plain", "grouped", "inset-grouped"))
        press_add_edit(&migration->edits, name_start, value_end, (struct slice){});
}

static struct slice press_apply_edits(struct slice source, struct press_edit_list edits) {
    for (uint32_t i = 1; i < edits.count; i++) {
        struct press_edit item = edits.at[i];
        uint32_t j = i;
        while (j && (edits.at[j - 1].start > item.start
                     || (edits.at[j - 1].start == item.start && edits.at[j - 1].end > item.end))) {
            edits.at[j] = edits.at[j - 1];
            j--;
        }
        edits.at[j] = item;
    }
    struct builder out = {};
    uint32_t cursor = 0;
    for (uint32_t i = 0; i < edits.count; i++) {
        struct press_edit edit = edits.at[i];
        if (edit.start < cursor || edit.end < edit.start || edit.end > source.length)
            return source;
        put(&out, slice_range(source, cursor, edit.start));
        put(&out, edit.text);
        cursor = edit.end;
    }
    put(&out, slice_from(source, cursor));
    return built(&out);
}

static bool press_rest_scale(struct press_migration *migration, struct ast_attr_list attrs,
                             double *rest) {
    const struct ast_attr *scale = nullptr, *class_attr = nullptr;
    EACH (attr, attrs) {
        if (slice_is(attr->name, "scale"))
            scale = attr;
        if (slice_is(attr->name, "class"))
            class_attr = attr;
    }
    if (scale) {
        if (scale->value.kind == EXPR_NUMBER) {
            *rest = scale->value.number.value;
            return isfinite(*rest);
        }
        if (scale->value.kind == EXPR_STR) {
            if (slice_is(slice_trim(scale->value.str.text), "none")) {
                *rest = 1;
                return true;
            }
            struct parse_float_error error = {};
            if (num_parse_f64(slice_trim(scale->value.str.text), rest, &error) && isfinite(*rest))
                return true;
        }
        if (scale->value.kind == EXPR_NONE) {
            *rest = 1;
            return true;
        }
        *migration->error = TEXT("cannot migrate `-exact-press-scale`: the resting `scale` is computed");
        return false;
    }
    if (class_attr) {
        struct slice_list names = {};
        if (class_attr->value.kind == EXPR_IDENT) {
            PUSH(&names, class_attr->value.ident.name);
        } else if (class_attr->value.kind == EXPR_TERNARY
                   && class_attr->value.ternary.yes->kind == EXPR_IDENT
                   && class_attr->value.ternary.no->kind == EXPR_IDENT) {
            PUSH(&names, class_attr->value.ternary.yes->ident.name);
            PUSH(&names, class_attr->value.ternary.no->ident.name);
        } else {
            *migration->error = TEXT("cannot migrate `-exact-press-scale`: its `class` is computed");
            return false;
        }
        EACH (name, names) {
            bool found = false;
            EACH (style, migration->file->styles)
                if (slice_equal(style->name, *name)) {
                    found = true;
                    EACH (attr, style->attrs)
                        if (slice_is(attr->name, "scale")) {
                            *migration->error = format("cannot migrate `-exact-press-scale`: its class `{}` writes `scale`",
                                                       style->name);
                            return false;
                        }
                }
            if (!found) {
                *migration->error = format("cannot migrate `-exact-press-scale`: class `{}` is not declared in this file",
                                           *name);
                return false;
            }
        }
    }
    *rest = 1;
    return true;
}

static bool press_owner(struct press_migration *migration, struct ast_attr_list attrs,
                        struct syntax_span owner_span, bool unsupported, bool style_owner) {
    EACH (attr, attrs) {
        struct slice old = slice_starts(attr->name, TEXT(":active "))
                               ? slice_from(attr->name, 8)
                               : (struct slice){};
        struct slice replacement = press_property(old);
        if (!replacement.length)
            continue;
        bool duplicate = false;
        EACH (other, attrs)
            duplicate |= other != attr && slice_equal(other->name, format(":active {}", replacement));
        EACH (other, attrs) {
            bool active_row = slice_starts(other->name, TEXT(":active "));
            struct slice other_name = active_row ? slice_from(other->name, 8) : (struct slice){};
            duplicate |= other != attr
                         && ((active_row
                              && (slice_equal(other_name, replacement)
                                  || slice_equal(press_property(other_name), replacement)))
                             || slice_equal(press_property(other->name), replacement));
        }
        if (duplicate) {
            *migration->error = format("cannot rename `{}` in `:active`: the same paint is already there as `{}`",
                                       old, replacement);
            return false;
        }
        uint32_t start = byte_at_line_column(migration->source, attr->span.line, attr->span.col);
        uint32_t name_end = byte_at_line_column(migration->source, attr->span.line, attr->span.end_col);
        uint32_t value_start = 0, value_end = 0;
        if (!press_value_range(migration, attr, &value_start, &value_end)) {
            *migration->error = format("cannot rename `{}` in `:active`: its value range is unavailable",
                                       old);
            return false;
        }
        struct slice text = replacement;
        if (slice_is(replacement, "scale")) {
            if (style_owner) {
                *migration->error = TEXT("cannot migrate `-exact-press-scale`: a node may apply this style over its own `scale`");
                return false;
            }
            double rest = 1;
            if (!press_rest_scale(migration, attrs, &rest))
                return false;
            if (rest != 1) {
                if (rest == 0 || attr->value.kind != EXPR_NUMBER) {
                    *migration->error = TEXT("cannot migrate `-exact-press-scale`: its factor cannot be composed with the resting `scale`");
                    return false;
                }
                double held = rest * attr->value.number.value;
                if (!isfinite(held) || held <= 0) {
                    *migration->error = TEXT("cannot migrate `-exact-press-scale`: the held scale is not positive and finite");
                    return false;
                }
                float factor = (float)attr->value.number.value;
                double candidates[] = {held, nextafter(held, INFINITY), nextafter(held, -INFINITY)};
                for (uint32_t i = 0; i < sizeof candidates / sizeof *candidates; i++)
                    if (isfinite(candidates[i]) && candidates[i] > 0
                        && (float)(candidates[i] / rest) == factor) {
                        held = candidates[i];
                        break;
                    }
                text = format("{}{}{}", replacement,
                              slice_range(migration->source, name_end, value_start), held);
            } else {
                text = format("{}{}", replacement,
                              slice_range(migration->source, name_end, value_end));
            }
        } else {
            text = format("{}{}", replacement,
                          slice_range(migration->source, name_end, value_end));
        }
        press_add_edit(&migration->edits, start, value_end, text);
    }
    struct press_row_list {
        struct press_row *at;
        uint32_t count, room;
    } rows = {};
    EACH (attr, attrs) {
        struct slice name = press_property(attr->name);
        if (!name.length)
            continue;
        uint32_t start = byte_at_line_column(migration->source, attr->span.line, attr->span.col);
        uint32_t name_end = byte_at_line_column(migration->source, attr->span.line, attr->span.end_col);
        uint32_t value_start = 0, finish = 0;
        if (!press_value_range(migration, attr, &value_start, &finish)) {
            *migration->error = format("cannot migrate `{}`: its value range is unavailable", attr->name);
            return false;
        }
        struct slice row = {};
        if (slice_is(name, "scale")) {
            if (style_owner) {
                *migration->error = TEXT("cannot migrate `-exact-press-scale`: a node may apply this style over its own `scale`");
                return false;
            }
            double rest = 1;
            if (!press_rest_scale(migration, attrs, &rest))
                return false;
            if (rest != 1) {
                if (rest == 0 || attr->value.kind != EXPR_NUMBER) {
                    *migration->error = TEXT("cannot migrate `-exact-press-scale`: its factor cannot be composed with the resting `scale`");
                    return false;
                }
                double held = rest * attr->value.number.value;
                if (!isfinite(held) || held <= 0) {
                    *migration->error = TEXT("cannot migrate `-exact-press-scale`: the held scale is not positive and finite");
                    return false;
                }
                float factor = (float)attr->value.number.value;
                double candidates[] = {held, nextafter(held, INFINITY), nextafter(held, -INFINITY)};
                for (uint32_t i = 0; i < sizeof candidates / sizeof *candidates; i++)
                    if (isfinite(candidates[i]) && candidates[i] > 0
                        && (float)(candidates[i] / rest) == factor) {
                        held = candidates[i];
                        break;
                    }
                row = format("{}{}{}", name, slice_range(migration->source, name_end, value_start), held);
            }
        }
        if (!row.length)
            row = format("{}{}", name, slice_range(migration->source, name_end, finish));
        PUSH(&rows, ((struct press_row){attr, name, row, start, finish}));
    }
    if (!rows.count)
        return true;
    if (unsupported) {
        *migration->error = TEXT("cannot move a retired press attribute on this target; choose a supported box or native parameter");
        return false;
    }
    const struct ast_attr *active = nullptr;
    EACH (attr, attrs) {
        if (!slice_starts(attr->name, TEXT(":active ")))
            continue;
        active = attr;
        for (uint32_t i = 0; i < rows.count; i++)
            if (slice_equal(press_property(slice_from(attr->name, 8)), rows.at[i].name)
                || slice_equal(slice_from(attr->name, 8), rows.at[i].name)) {
                *migration->error = format("cannot migrate `{}`: the same property already exists in `:active`",
                                           rows.at[i].attr->name);
                return false;
            }
    }
    bool crlf = slice_contains(migration->source, TEXT("\r\n"));
    struct slice ending = crlf ? TEXT("\r\n") : TEXT("\n");
    struct builder block = {};
    uint32_t indent = active ? active->span.col - 1 : owner_span.col + 1;
    if (active) {
        uint32_t at = byte_at_line_column(migration->source, active->span.line, 1);
        for (uint32_t i = 0; i < rows.count; i++) {
            for (uint32_t j = 0; j < indent; j++)
                put_byte(&block, ' ');
            put(&block, rows.at[i].text);
            put(&block, ending);
            press_add_edit(&migration->edits, rows.at[i].start, rows.at[i].end, (struct slice){});
        }
        press_add_edit(&migration->edits, at, at, built(&block));
        return true;
    }
    uint32_t last_line = owner_span.line;
    EACH (attr, attrs) {
        struct syntax_span_syntax_span_pair_option range =
            name_spans_expression(&migration->file->names, &attr->value);
        struct syntax_span span = range.some ? range.value.second : expr_span(&attr->value);
        if (span.line > last_line)
            last_line = span.line;
    }
    struct slice_list lines = slice_lines(migration->source);
    uint32_t insert = migration->source.length;
    if (last_line < lines.count) {
        struct slice line = lines.at[last_line - 1];
        insert = (uint32_t)(line.at - migration->source.at) + line.length;
        if (insert < migration->source.length && migration->source.at[insert] == '\r')
            insert++;
        if (insert < migration->source.length && migration->source.at[insert] == '\n')
            insert++;
    }
    if (insert == migration->source.length
        && (!insert || (migration->source.at[insert - 1] != '\n'
                        && migration->source.at[insert - 1] != '\r')))
        put(&block, ending);
    for (uint32_t j = 0; j < indent; j++)
        put_byte(&block, ' ');
    put(&block, TEXT(":active"));
    put(&block, ending);
    for (uint32_t i = 0; i < rows.count; i++) {
        for (uint32_t j = 0; j < indent + 2; j++)
            put_byte(&block, ' ');
        put(&block, rows.at[i].text);
        put(&block, ending);
        press_add_edit(&migration->edits, rows.at[i].start, rows.at[i].end, (struct slice){});
    }
    press_add_edit(&migration->edits, insert, insert, built(&block));
    return true;
}

static bool press_nodes(struct press_migration *migration, struct ast_node_list nodes, bool in_text) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            if (slice_is(node->element.tag, "list"))
                press_list_projection(migration, node->element.attrs);
            bool native = false;
            EACH (attr, node->element.attrs)
                native |= slice_is(attr->name, "appearance") && attr->value.kind == EXPR_STR
                          && slice_is(attr->value.str.text, "auto");
            if (!press_owner(migration, node->element.attrs, node->element.span,
                             in_text || (native && !slice_is(node->element.tag, "button")), false))
                return false;
            bool child_text = in_text
                              || slice_in(node->element.tag, "text", "p", "strong", "em", "time", "option");
            if (!press_nodes(migration, node->element.children, child_text))
                return false;
        } else {
            struct ast_node_list_list children = ast_node_child_lists(node);
            EACH (list, children)
                if (!press_nodes(migration, *list, in_text))
                    return false;
        }
    }
    return true;
}

static bool rewrite_press_attributes(struct slice source, const struct ast_file *file,
                                     struct slice *after, struct slice *error) {
    struct press_migration migration = {source, file, {}, error};
    EACH (style, file->styles)
        if (!press_owner(&migration, style->attrs, style->span, false, true))
            return false;
    EACH (component, file->components)
        if (!press_nodes(&migration, component->view, false))
            return false;
    if (file->members.some && !press_nodes(&migration, file->members.value.view, false))
        return false;
    *after = press_apply_edits(source, migration.edits);
    return true;
}

static bool rewrite_record_copies(struct slice path, struct slice *source, struct slice *error) {
    struct compile_session session = compile_session_for_target((struct slice_option){});
    for (;;) {
        struct check_report report =
            compile_session_check_path_source_for_target(&session, path, *source,
                                                         (struct slice_option){});
        const struct compile_error *copy = nullptr;
        EACH (diagnostic, report.diagnostics)
            if (slice_is(diagnostic->error.id, "type-legacy-record-copy")
                && diagnostic->error.span.source_id == 0) {
                copy = &diagnostic->error;
                break;
            }
        if (!copy)
            return true;
        struct text_replacement_option replacement =
            slate_legacy_record_copy_replacement(*source, copy->span);
        if (!replacement.some || replacement.value.start > replacement.value.end
            || replacement.value.end > source->length) {
            *error = TEXT("cannot migrate a legacy record copy: its replacement range is unavailable");
            return false;
        }
        struct builder out = {};
        put(&out, slice_range(*source, 0, replacement.value.start));
        put(&out, replacement.value.text);
        put(&out, slice_from(*source, replacement.value.end));
        *source = built(&out);
    }
}

static bool migrated_source(struct slice path, struct slice before, struct slice *after,
                            struct slice *error) {
    struct ast_file_partial_result_migrate_edit_list_pair initial =
        migration_parsed_with_edits(before, 0);
    bool needs_slate = false;
    if (!initial.first.ok)
        EACH (item, initial.first.error.errors)
            needs_slate |= is_slate_legacy(item->id);
    struct slice converted = before;
    if (needs_slate) {
        converted = rewrite_slate_tokens(converted);
        converted = rewrite_slate_blocks(converted);
        converted = rewrite_legacy_enums(converted);
    }
    bool shape_changed = false;
    converted = rewrite_shape_blocks(converted, &shape_changed);
    struct ast_file_partial_result_migrate_edit_list_pair parsed =
        migration_parsed_with_edits(converted, 0);
    if (!parsed.first.ok) {
        struct syntax_error *diagnostic = nullptr;
        EACH (item, parsed.first.error.errors)
            if (!migrate_is_retired(item->id)) {
                diagnostic = item;
                break;
            }
        if (diagnostic) {
            *error = format("{}: {}", diagnostic->id, diagnostic->message);
            return false;
        }
        if (!parsed.first.error.errors.count) {
            *error = TEXT("source parser rejected the file");
            return false;
        }
    }
    *after = apply_migration(converted, parsed.second);
    struct ast_file_partial_result_migrate_edit_list_pair checked =
        migration_parsed_with_edits(*after, 0);
    if (!checked.first.ok) {
        if (checked.first.error.errors.count) {
            struct syntax_error *diagnostic = &checked.first.error.errors.at[0];
            *error = format("{}: {}", diagnostic->id, diagnostic->message);
        } else {
            *error = TEXT("converted source did not pass parser validation");
        }
        return false;
    }
    struct slice pressed = {};
    if (!rewrite_press_attributes(*after, &checked.first.value, &pressed, error))
        return false;
    if (!slice_equal(pressed, *after)) {
        struct ast_file_partial_result_migrate_edit_list_pair press_checked =
            migration_parsed_with_edits(pressed, 0);
        if (!press_checked.first.ok) {
            if (press_checked.first.error.errors.count) {
                struct syntax_error *diagnostic = &press_checked.first.error.errors.at[0];
                *error = format("{}: {}", diagnostic->id, diagnostic->message);
            } else {
                *error = TEXT("press attributes did not pass parser validation");
            }
            return false;
        }
        *after = pressed;
    }
    if (!rewrite_record_copies(path, after, error))
        return false;
    (void)shape_changed;
    return true;
}

static struct json stability_inventory(void) {
    return JSON_LIST(
        OBJECT({TEXT("id"), json_text(TEXT("authoring-surface"))},
               {TEXT("family"), json_text(TEXT("Primary authoring surface & CSS vocabulary"))},
               {TEXT("owner_llp"), json_text(TEXT("LLP 1207 D6 / LLP 1209.009"))},
               {TEXT("status"), json_text(TEXT("experimental"))},
               {TEXT("freeze_gate"), json_text(TEXT("1.0.0-rc.1 after LLP 1207 D6 settles"))}),
        OBJECT({TEXT("id"), json_text(TEXT("plan-format"))},
               {TEXT("family"), json_text(TEXT("Plan IR format & per-cohort OTA compilation"))},
               {TEXT("owner_llp"), json_text(TEXT("LLP 1172.014 / LLP 1209.008 D1"))},
               {TEXT("status"), json_text(TEXT("frozen"))},
               {TEXT("freeze_gate"), json_text(TEXT("1.0.0-rc.1 after 200-screen cold-load reading"))}),
        OBJECT({TEXT("id"), json_text(TEXT("module-schema"))},
               {TEXT("family"), json_text(TEXT("Native module schema & decentralized external package format"))},
               {TEXT("owner_llp"), json_text(TEXT("LLP 1172.008 / LLP 1209.003 D3"))},
               {TEXT("status"), json_text(TEXT("frozen"))},
               {TEXT("freeze_gate"), json_text(TEXT("1.0.0-rc.1"))}),
        OBJECT({TEXT("id"), json_text(TEXT("embedding-api"))},
               {TEXT("family"), json_text(TEXT("Embedding API (ExactSession, ExactView, <exact-app>)"))},
               {TEXT("owner_llp"), json_text(TEXT("LLP 1172.017 / LLP 1209.010 D1"))},
               {TEXT("status"), json_text(TEXT("frozen"))},
               {TEXT("freeze_gate"), json_text(TEXT("1.0.0-rc.1"))}),
        OBJECT({TEXT("id"), json_text(TEXT("js-rust-logic-api"))},
               {TEXT("family"), json_text(TEXT("TS & Rust logic APIs and E14 runtime floor"))},
               {TEXT("owner_llp"), json_text(TEXT("LLP 1198.001 / LLP 1209.001 D1"))},
               {TEXT("status"), json_text(TEXT("frozen"))},
               {TEXT("freeze_gate"), json_text(TEXT("1.0.0-rc.1"))}),
        OBJECT({TEXT("id"), json_text(TEXT("storage-driver-port"))},
               {TEXT("family"), json_text(TEXT("External storage & sync driver port (C-ABI/Wasm)"))},
               {TEXT("owner_llp"), json_text(TEXT("LLP 1203 D1 / LLP 1209.000 D2"))},
               {TEXT("status"), json_text(TEXT("frozen"))},
               {TEXT("freeze_gate"), json_text(TEXT("1.0.0-rc.1"))}),
        OBJECT({TEXT("id"), json_text(TEXT("fault-telemetry-sink"))},
               {TEXT("family"), json_text(TEXT("Release fault capture, symbolication, and RUM sink contract"))},
               {TEXT("owner_llp"), json_text(TEXT("LLP 1209.004 D1-D3"))},
               {TEXT("status"), json_text(TEXT("frozen"))},
               {TEXT("freeze_gate"), json_text(TEXT("1.0.0-rc.1"))}),
        OBJECT({TEXT("id"), json_text(TEXT("manifest-cli-envelope"))},
               {TEXT("family"), json_text(TEXT("App manifest, toolchainRelease receipt, and CLI JSON envelopes"))},
               {TEXT("owner_llp"), json_text(TEXT("LLP 1172.025 / LLP 1209.002"))},
               {TEXT("status"), json_text(TEXT("frozen"))},
               {TEXT("freeze_gate"), json_text(TEXT("1.0.0-rc.1"))}),
        OBJECT({TEXT("id"), json_text(TEXT("store-wire-format"))},
               {TEXT("family"), json_text(TEXT("Framework byte-store format & directional schema evolution"))},
               {TEXT("owner_llp"), json_text(TEXT("LLP 1172.026.004 / LLP 1209.000 D3"))},
               {TEXT("status"), json_text(TEXT("frozen"))},
               {TEXT("freeze_gate"), json_text(TEXT("1.0.0-rc.1"))}));
}

static struct json os_support_policy(void) {
    return OBJECT(
        {TEXT("required_ga_platforms"), JSON_LIST(json_text(TEXT("web")), json_text(TEXT("ios")),
                                                 json_text(TEXT("android")), json_text(TEXT("macos")))},
        {TEXT("conditional_ga_platforms"), JSON_LIST(json_text(TEXT("windows")))},
        {TEXT("post_1_0_platforms"), JSON_LIST(json_text(TEXT("linux")), json_text(TEXT("watchos")),
                                               json_text(TEXT("tvos")))},
        {TEXT("prior_minor_overlap_months"), json_u64(6)},
        {TEXT("deprecation_min_minors"), json_u64(2)},
        {TEXT("deprecation_min_months"), json_u64(6)});
}

struct migration_walk {
    struct json_list checklist;
    uint32_t entries;
    bool truncated;
};

static bool excluded_directory(struct slice name) {
    return slice_in(name, ".git", "target", "node_modules");
}

static bool migration_walk_directory(struct slice root, struct slice relative, uint32_t depth,
                                     struct migration_walk *walk, struct slice *error) {
    if (depth > 128) {
        walk->truncated = true;
        return true;
    }
    struct directory_entry_list entries = {};
    struct file_error io = {};
    if (!directory_entries(path_join(root, relative), &entries, &io)) {
        *error = format("Cannot inspect {}: {}", path_join(root, relative), io.text);
        return false;
    }
    sort(entries.at, entries.count, sizeof *entries.at, slice_order);
    for (uint32_t i = 0; i < entries.count; i++) {
        struct directory_entry *entry = &entries.at[i];
        if (entry->kind == FILE_LINK || entry->kind == FILE_SPECIAL)
            continue;
        if (entry->kind == FILE_DIRECTORY && excluded_directory(entry->name))
            continue;
        if (++walk->entries > 100000) {
            walk->truncated = true;
            return true;
        }
        struct slice child = slice_is(relative, ".") ? entry->name : path_join(relative, entry->name);
        if (entry->kind == FILE_DIRECTORY) {
            if (!migration_walk_directory(root, child, depth + 1, walk, error))
                return false;
            continue;
        }
        if (entry->kind != FILE_REGULAR || !slice_ends(entry->name, TEXT(".contract")))
            continue;
        struct slice path = path_join(root, child), source = {};
        struct file_error io = {};
        if (!file_read_text(path, &source, &io)) {
            PUSH(&walk->checklist, json_text(format("{}: {}", child, io.text)));
            continue;
        }
        struct slice after = {}, failure = {};
        if (!migrated_source(path, source, &after, &failure)) {
            PUSH(&walk->checklist, json_text(format("{}: {}", child, failure)));
            continue;
        }
        struct slice status = slice_equal(source, after)
                                  ? TEXT("unchanged")
                                  : TEXT("ready for `exact migrate --write`.");
        PUSH(&walk->checklist, json_text(format("{}: {}", child, status)));
    }
    return true;
}

static struct cli_outcome migration_inventory(bool from_exact2, bool include_inventory,
                                              struct json_list checklist) {
    struct json result = json_object();
    json_set(&result, TEXT("from_exact2"), json_bool(from_exact2));
    json_set(&result, TEXT("stability_inventory"),
             include_inventory ? stability_inventory() : json_null());
    json_set(&result, TEXT("os_support_policy"), os_support_policy());
    json_set(&result, TEXT("checklist"), json_array(checklist));
    struct slice text = include_inventory
                            ? TEXT("1.0 stability inventory: 9 surface families")
                            : TEXT("");
    if (!include_inventory)
        EACH (step, checklist)
            text = format("{}{}{}", text, text.length ? TEXT("\n") : TEXT(""), step->string);
    return cli_outcome_new(result, text);
}

static struct cli_outcome migration_guide(void) {
    struct json checklist = JSON_LIST(
        json_text(TEXT("Ready means the rewriter can update the syntax. Run `exact migrate <file.contract> --write` on a copy, then `exact check <host>` for each target.")),
        json_text(TEXT("data-layer: on all five hosts, replace `answer` with one named export per app source in `app.ts`. Declare HTTP requests in Contract `source` blocks. Standalone iOS supports TypeScript and images in an account app. iOS and single-window macOS account builds fill `{secret:name}` headers. Linux allows only GET /api/me at the issuer. Android can read the current identity for the life of the activity with a browser Auth Tab and UserInfo.")),
        json_text(TEXT("For cookie sessions, set `auth.web.origin` only when the account server uses another origin. For browser PKCE, set it to the API origin.")),
        json_text(TEXT("For two APIs at one issuer, give each a distinct origin. Configure the second client in `auth.web.additionalClients` for browser PKCE or `auth.apple.additionalClients` for iOS and macOS.")),
        json_text(TEXT("collection: macOS and Linux admit local rows. iOS, single-window macOS and Linux admit account rows. Web and Android refuse collections. Local iOS rows require a qualification build.")),
        json_text(TEXT("tests: replace hold fetch by omitting its answer and checking expect request. Test completion separately with answer fetch before the trigger. Replace scroll with an action calling scrollIntoView and assert the position with expect layout.")),
        json_text(TEXT("streams: web, iOS, macOS, Android, Linux and Windows support declared SSE and NDJSON via `event_streams` (LLP 1016.000). Web, iOS and macOS also support declared WebSocket streams. WebSocket actors are planned for web, iOS and Android (LLP 1209.001 D3).")),
        json_text(TEXT("packages: run `exact check <host>` for each target. \"Where packages run\" in modules/PACKAGES.md lists the calls that each host accepts.")),
        json_text(TEXT("sounds: a line below names the hosts that refuse a file's declared sounds. No host runs `sequence`, `exactTransport()`, `exactMIDI()`, `requestMIDIAccess()` or `sendMIDI()`. On standalone iOS, Android and web, install `local/audio` with `exact module install audio` for timed sounds and run `exact module install midi` for notes from a MIDI keyboard with their times. On Android and web, run `exact module install microphone` in place of live samples from `@exact/media-capture`, such as `pcmTap`.")),
        json_text(TEXT("persist: declare root settings on web, iOS, Android, macOS and Linux. Exact 2 migration by declaration is planned (LLP 1209.008 D4).")),
        json_text(TEXT("secret.keep: allow for sign-in again. Preserving Exact 2 credentials under the same app ID in Apple Keychain and Android Keystore is planned (LLP 1209.008 D4).")),
        json_text(TEXT("storage.fs: use `exact module install storage` on iOS, macOS or Android and `import.meta.storage.fs` on the web. For an in-place upgrade with the app-owned Apple storage module, call AppFiles.importIfAbsent before opening the files. See modules/AUTHORING.md.")),
        json_text(TEXT("storage.sqlite: no host ships an importer. The native `@exact/migrate-v2` reader and web export scripts are planned (LLP 1209.008 D4).")),
        json_text(TEXT("ota: ship a new mobile binary. The iOS standalone build and an Android build from source can bundle `delivery.json`. Automatic trust handoff and cleanup of Exact 2 updates are planned (LLP 1209.008 D4).")));
    return migration_inventory(false, false, checklist.array);
}

struct cli_outcome cli_migrate(const struct cli_session_params *params) {
    bool inventory = has_flag(params, TEXT("--stability-inventory"));
    bool write = has_flag(params, TEXT("--write"));
    bool from_exact2 = write || (!inventory && has_flag(params, TEXT("--from-exact2")));
    if (inventory)
        return migration_inventory(false, true, (struct json_list){});
    if (has_flag(params, TEXT("--from-exact2")) && !write) {
        struct slice root = path_join(params->cwd, params->has_target ? params->target : TEXT("."));
        if (!path_is_directory(root))
            return migration_refusal(format("Cannot inspect {}: not a directory", root));
        struct cli_outcome guide = migration_guide();
        struct json baseline = json_member(&guide.result, TEXT("checklist"));
        struct migration_walk walk = {.checklist = baseline.array};
        struct slice error = {};
        if (!migration_walk_directory(root, TEXT("."), 0, &walk, &error))
            return migration_refusal(error);
        if (walk.truncated)
            PUSH(&walk.checklist, json_text(TEXT(
                "The directory walk reached its depth or entry limit. Run the checklist in the remaining subdirectory.")));
        return migration_inventory(from_exact2, false, walk.checklist);
    }
    if (!write)
        return migration_guide();
    if (!params->has_target || !slice_ends(params->target, TEXT(".contract")))
        return migration_refusal(TEXT("Run `exact migrate <file.contract> --write` on one source file."));
    struct slice path = params->target.length && params->target.at[0] == '/'
                            ? params->target
                            : format("{}/{}", params->cwd, params->target);
    bool do_write = write;
    struct u8_list bytes = {};
    struct file_error io = {};
    if (!file_read(path, &bytes, &io))
        return migration_refusal(format("{}: {}", params->target, io.text));
    struct slice before = text_of_bytes(bytes);
    struct slice after = {}, failure = {};
    if (!migrated_source(path, before, &after, &failure))
        return migration_refusal(format("{}: {}", params->target, failure));
    struct slice status = slice_equal(before, after) ? TEXT("unchanged") : TEXT("migrated");
    if (do_write && !slice_equal(before, after)) {
        struct slice why = {};
        if (!cli_fix_write_source(path, before, after, &why))
            return migration_refusal(format("{}: {}", params->target, why));
    }

    struct json_list entries = {};
    PUSH(&entries, json_text(format("{}: {}", params->target,
                                    do_write ? status : TEXT("ready for `exact migrate --write`."))));
    return migration_inventory(from_exact2, false, entries);
}
