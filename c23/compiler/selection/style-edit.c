// session/src/edit.rs checked source edits
#include "style-edit.h"

static uint32_t byte_at(struct slice text, struct syntax_span span) {
    uint32_t at = 0;
    for (uint32_t line = 1; line < span.line && at < text.length; line++)
        while (at < text.length && text.at[at++] != '\n') {}
    uint32_t col = span.col ? span.col - 1 : 0;
    return at + (col < text.length - at ? col : text.length - at);
}

static uint32_t span_end(struct slice text, struct syntax_span span) {
    uint32_t start = byte_at(text, span);
    uint32_t width = span.end_col > span.col ? span.end_col - span.col : 0;
    return start + (width < text.length - start ? width : text.length - start);
}

static bool same_name(struct slice a, struct slice b) {
    return slice_equal(a, b);
}

static bool literal_id(const struct ast_attr *attr, struct slice id) {
    return attr->written && slice_is(attr->name, "testId")
           && attr->value.kind == EXPR_STR && slice_equal(attr->value.str.text, id);
}

static bool literal_value(const struct expr *value) {
    return value->kind == EXPR_STR || value->kind == EXPR_NUMBER || value->kind == EXPR_BOOL;
}

static struct syntax_span literal_span(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR: return value->str.span;
    case EXPR_NUMBER: return value->number.span;
    case EXPR_BOOL: return value->bool_.span;
    default: return (struct syntax_span){};
    }
}

static uint32_t element_header_end(struct slice source, struct syntax_span element,
                                   bool *parenthesized, uint32_t *open_paren,
                                   uint32_t *paren_content_end) {
    uint32_t at = span_end(source, element);
    *parenthesized = false;
    *open_paren = 0;
    *paren_content_end = 0;
    if (at < source.length && source.at[at] == '#') {
        at++;
        while (at < source.length && source.at[at] != '(' && source.at[at] != ':'
               && source.at[at] != ' ' && source.at[at] != '\t' && source.at[at] != '\n')
            at++;
    }
    if (at < source.length && source.at[at] == '(') {
        *parenthesized = true;
        *open_paren = at;
        uint32_t depth = 0;
        uint32_t content_end = at + 1;
        uint8_t quote = 0;
        bool escaped = false;
        for (; at < source.length; at++) {
            uint8_t c = source.at[at];
            if (quote) {
                if (escaped)
                    escaped = false;
                else if (c == '\\')
                    escaped = true;
                else if (c == quote)
                    quote = 0;
                content_end = at + 1;
            } else if (c == '"' || c == '\'' || c == '`') {
                quote = c;
                content_end = at + 1;
            } else if (c == '/' && at + 1 < source.length && source.at[at + 1] == '/') {
                while (at < source.length && source.at[at] != '\n'
                       && !(source.at[at] == '\r' && at + 1 < source.length
                            && source.at[at + 1] == '\n'))
                    at++;
            } else if (c == '(') {
                depth++;
                content_end = at + 1;
            } else if (c == ')' && --depth == 0) {
                *paren_content_end = content_end;
                return at + 1;
            } else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                content_end = at + 1;
            }
        }
        *paren_content_end = content_end;
        return source.length;
    }
    uint32_t parens = 0, brackets = 0, braces = 0;
    uint8_t quote = 0;
    bool escaped = false;
    for (; at < source.length; at++) {
        uint8_t c = source.at[at];
        if (quote) {
            if (escaped)
                escaped = false;
            else if (c == '\\')
                escaped = true;
            else if (c == quote)
                quote = 0;
            continue;
        }
        if (c == '"' || c == '\'' || c == '`') {
            quote = c;
        } else if (c == '(') {
            parens++;
        } else if (c == ')' && parens) {
            parens--;
        } else if (c == '[') {
            brackets++;
        } else if (c == ']' && brackets) {
            brackets--;
        } else if (c == '{') {
            braces++;
        } else if (c == '}' && braces) {
            braces--;
        } else if (c == '/' && at + 1 < source.length && source.at[at + 1] == '/') {
            if (!parens && !brackets && !braces)
                return at;
            while (at < source.length && source.at[at] != '\n'
                   && !(source.at[at] == '\r' && at + 1 < source.length
                        && source.at[at + 1] == '\n'))
                at++;
        } else if (!parens && !brackets && !braces && c == ':') {
            return at + 1;
        } else if (!parens && !brackets && !braces
                   && (c == '\n' || (c == '\r' && at + 1 < source.length
                                     && source.at[at + 1] == '\n'))) {
            return at;
        }
    }
    return source.length;
}

static uint32_t attribute_end(struct slice source, const struct ast_file *file,
                              const struct ast_attr *attr) {
    struct syntax_span value_span = literal_span(&attr->value);
    // The attribute extent includes grouping parentheses around the value.
    const struct syntax_span *extent = syntax_span_syntax_span_map_get(file->names.extents, attr->span);
    return span_end(source, extent ? *extent : value_span);
}

static uint32_t parsed_header_end(struct slice source, const struct ast_file *file,
                                  const struct ast_node *node, bool *parenthesized,
                                  uint32_t *open_paren, uint32_t *paren_content_end) {
    uint32_t end = element_header_end(source, node->element.span, parenthesized, open_paren,
                                      paren_content_end);
    if (*parenthesized)
        return end;
    bool extended;
    do {
        extended = false;
        for (uint32_t i = 0; i < node->element.attrs.count; i++) {
            const struct ast_attr *attr = &node->element.attrs.at[i];
            if (!attr->written || byte_at(source, attr->span) > end)
                continue;
            uint32_t attr_end = attribute_end(source, file, attr);
            if (attr_end > end) {
                end = attr_end;
                extended = true;
            }
        }
    } while (extended);
    return end;
}

static const struct ast_attr *find_id_attr(struct ast_node_ref_list nodes, struct slice id,
                                           struct slice property, const struct ast_file *file,
                                           uint32_t *head_start,
                                           uint32_t *head_end, bool *parenthesized,
                                           uint32_t *open_paren, uint32_t *paren_content_end,
                                           struct slice source,
                                           uint32_t *matches, bool *computed_id,
                                           const struct ast_node **matched_node) {
    const struct ast_attr *result = nullptr;
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = nodes.at[i];
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        const struct ast_attr *id_attr = nullptr;
        const struct ast_attr *style_attr = nullptr;
        for (uint32_t j = 0; j < node->element.attrs.count; j++) {
            const struct ast_attr *attr = &node->element.attrs.at[j];
            if (literal_id(attr, id))
                id_attr = attr;
            else if (attr->written && slice_is(attr->name, "testId")
                     && attr->value.kind != EXPR_STR)
                *computed_id = true;
            if (attr->written && same_name(attr->name, property))
                style_attr = attr;
        }
        if (!id_attr)
            continue;
        (*matches)++;
        if (*matches != 1)
            continue;
        result = style_attr;
        *head_start = byte_at(source, node->element.span);
        *head_end = parsed_header_end(source, file, node, parenthesized, open_paren,
                                      paren_content_end);
        *matched_node = node;
    }
    return result;
}

static struct slice contract_quoted(struct slice value) {
    struct builder out = {};
    static const char hex[] = "0123456789abcdef";
    put(&out, TEXT("\""));
    for (uint32_t i = 0; i < value.length; i++) {
        uint8_t c = value.at[i];
        if (c == '"' || c == '\\' || c == '$') {
            put(&out, TEXT("\\"));
            put(&out, slice_range(value, i, i + 1));
        } else if (c == '\n') {
            put(&out, TEXT("\\n"));
        } else if (c == '\t') {
            put(&out, TEXT("\\t"));
        } else if (c < 0x20) {
            char escaped[2] = {hex[c >> 4], hex[c & 0x0f]};
            put(&out, TEXT("\\u{"));
            put(&out, (struct slice){.at = escaped, .length = sizeof(escaped)});
            put(&out, TEXT("}"));
        } else {
            put(&out, slice_range(value, i, i + 1));
        }
    }
    put(&out, TEXT("\""));
    return built(&out);
}

static bool numeric_spelling(struct slice value) {
    if (!value.length)
        return false;
    uint32_t i = value.at[0] == '-' ? 1 : 0;
    uint32_t whole_start = i;
    bool whole = false;
    for (; i < value.length && value.at[i] >= '0' && value.at[i] <= '9'; i++)
        whole = true;
    if (!whole)
        return false;
    if (i - whole_start > 1 && value.at[whole_start] == '0')
        return false;
    if (i < value.length && value.at[i] == '.') {
        i++;
        bool fraction = false;
        while (i < value.length && value.at[i] >= '0' && value.at[i] <= '9') {
            fraction = true;
            i++;
        }
        if (!fraction)
            return false;
    }
    if (i < value.length && (value.at[i] == 'e' || value.at[i] == 'E')) {
        i++;
        if (i < value.length && (value.at[i] == '+' || value.at[i] == '-'))
            i++;
        bool exponent = false;
        while (i < value.length && value.at[i] >= '0' && value.at[i] <= '9') {
            exponent = true;
            i++;
        }
        if (!exponent)
            return false;
    }
    return i == value.length;
}

static bool finite_numeric_spelling(struct slice value) {
    double number = 0;
    return numeric_spelling(value) && slice_f64(value, &number) && isfinite(number);
}

static bool numeric_candidate(struct slice value) {
    if (!value.length)
        return false;
    uint32_t i = value.at[0] == '+' || value.at[0] == '-' ? 1 : 0;
    if (i == value.length
        || !((value.at[i] >= '0' && value.at[i] <= '9')
             || (value.at[i] == '.' && i + 1 < value.length
                 && value.at[i + 1] >= '0' && value.at[i + 1] <= '9')))
        return false;
    for (uint32_t j = i; j < value.length; j++) {
        uint8_t c = value.at[j];
        if (!((c >= '0' && c <= '9') || c == '.' || c == 'e' || c == 'E' || c == '+'
              || c == '-'))
            return false;
    }
    return true;
}

static struct slice value_spelling(struct slice value) {
    if (finite_numeric_spelling(value) || slice_is(value, "true") || slice_is(value, "false"))
        return value;
    return contract_quoted(value);
}

static bool horizontal_space(struct slice value) {
    for (uint32_t i = 0; i < value.length; i++)
        if (value.at[i] != ' ' && value.at[i] != '\t')
            return false;
    return true;
}

static uint32_t skip_paren_trivia(struct slice source, uint32_t at) {
    for (;;) {
        while (at < source.length
               && (source.at[at] == ' ' || source.at[at] == '\t' || source.at[at] == '\r'
                   || source.at[at] == '\n'))
            at++;
        if (at + 1 >= source.length || source.at[at] != '/' || source.at[at + 1] != '/')
            return at;
        at += 2;
        while (at < source.length && source.at[at] != '\n'
               && !(source.at[at] == '\r' && at + 1 < source.length
                    && source.at[at + 1] == '\n'))
            at++;
    }
}

static struct advanced_style_edit_location splice(struct slice source, uint32_t start, uint32_t end,
                                                  struct slice replacement, bool remove) {
    struct advanced_style_edit_location out = {.start = start, .end = end, .remove = remove,
                                      .was = slice_range(source, start, end)};
    out.after_text = format("{}{}{}", slice_range(source, 0, start), replacement,
                            slice_from(source, end));
    out.written = replacement;
    out.found = true;
    return out;
}

static struct advanced_style_edit_location edit_parsed(struct slice source, struct slice test_id,
                                              struct slice property, struct slice value,
                                              bool remove, bool selected, uint32_t selected_start,
                                              uint32_t selected_end) {
    struct advanced_style_edit_location out = {};
    struct attr_target_option target = style_names_lookup(property);
    if (!target.some || target.value.kind != ATTR_TARGET_STYLES) {
        out.message = format("`{}` is not a style property an element authors.", property);
        return out;
    }
    struct ast_file file = {};
    struct syntax_error error = {};
    if (!parser_parse(source, &file, &error)) {
        out.message = format("The source does not parse at {}:{}; reopen after fixing it.",
                             error.span.line, error.span.col);
        return out;
    }
    uint32_t matches = 0, head_start = 0, head_end = 0, open_paren = 0, paren_content_end = 0;
    bool parenthesized = false;
    bool computed_id = false;
    const struct ast_attr *style_attr = nullptr;
    const struct ast_node *selected_node = nullptr;
    if (selected) {
        for (uint32_t c = 0; c < file.components.count && !selected_node; c++) {
            struct ast_node_ref_list nodes = ast_node_walk(file.components.at[c].view);
            for (uint32_t n = 0; n < nodes.count; n++) {
                const struct ast_node *node = nodes.at[n];
                if (node->kind != AST_NODE_ELEMENT)
                    continue;
                uint32_t start = byte_at(source, node->element.span);
                const struct syntax_span *extent =
                    syntax_span_syntax_span_map_get(file.names.extents, node->element.span);
                uint32_t end = extent ? span_end(source, *extent) : start;
                if (start == selected_start && (selected_end <= end || selected_end == start)) {
                    selected_node = node;
                    head_start = start;
                    break;
                }
            }
        }
        if (!selected_node) {
            out.message = format("The selected range {}..{} has no authored element. Select the mounted node again.",
                                 selected_start, selected_end);
            return out;
        }
        for (uint32_t i = 0; i < selected_node->element.attrs.count; i++) {
            const struct ast_attr *attr = &selected_node->element.attrs.at[i];
            if (attr->written && same_name(attr->name, property))
                style_attr = attr;
        }
        head_end = parsed_header_end(source, &file, selected_node, &parenthesized, &open_paren,
                                     &paren_content_end);
        matches = 1;
    } else {
        for (uint32_t c = 0; c < file.components.count; c++) {
            struct ast_node_ref_list nodes = ast_node_walk(file.components.at[c].view);
            const struct ast_attr *found =
            find_id_attr(nodes, test_id, property, &file, &head_start, &head_end, &parenthesized,
                             &open_paren, &paren_content_end, source, &matches, &computed_id,
                             &selected_node);
            if (found)
                style_attr = found;
        }
    }
    if (matches != 1 || computed_id) {
        out.message = matches > 1
                          ? format("testId \"{}\" is ambiguous; use a literal written by one element, or select the node and omit the target.", test_id)
                          : computed_id
                                ? format("testId \"{}\" may also match a computed testId; select the mounted node to target it.", test_id)
                                : format("no element of the app's source writes testId \"{}\"; give a literal test id, or select the node and omit the target.", test_id);
        return out;
    }
    if (style_attr) {
        if (!literal_value(&style_attr->value)) {
            out.message = format("`{}` binds `{}` to an expression. Edit its source expression or use set-token on its declaration.",
                                 test_id, property);
            return out;
        }
        if (numeric_candidate(value) && !finite_numeric_spelling(value)) {
            out.message = format("`{}` is not a finite Contract number with a supported spelling.", value);
            return out;
        }
        struct syntax_span value_span = literal_span(&style_attr->value);
        struct syntax_span_syntax_span_pair_option expression =
            name_spans_expression(&file.names, &style_attr->value);
        uint32_t start = 0, end = 0;
        if (expression.some) {
            start = byte_at(source, expression.value.first);
            end = span_end(source, expression.value.second);
        } else {
            const struct syntax_span *extent =
                syntax_span_syntax_span_map_get(file.names.extents, value_span);
            struct syntax_span span = extent ? *extent : value_span;
            start = byte_at(source, span);
            end = span_end(source, span);
        }
        if (remove) {
            uint32_t left = byte_at(source, style_attr->span);
            uint32_t right = attribute_end(source, &file, style_attr);
            if (parenthesized) {
                uint32_t after = skip_paren_trivia(source, right);
                if (after < source.length && source.at[after] == ',') {
                    right = after + 1;
                    while (right < source.length
                           && (source.at[right] == ' ' || source.at[right] == '\t'
                               || source.at[right] == '\r' || source.at[right] == '\n'))
                        right++;
                } else {
                    uint32_t before = left;
                    while (before > open_paren + 1
                           && (source.at[before - 1] == ' ' || source.at[before - 1] == '\t'
                               || source.at[before - 1] == '\r' || source.at[before - 1] == '\n'))
                        before--;
                    if (before > open_paren + 1 && source.at[before - 1] == ',')
                        left = before - 1;
                }
                return splice(source, left, right, (struct slice){}, true);
            }
            uint32_t line_start = left;
            while (line_start > 0 && source.at[line_start - 1] != '\n')
                line_start--;
            uint32_t line_end = right;
            while (line_end < source.length && source.at[line_end] != '\n')
                line_end++;
            uint32_t value_line_start = right;
            while (value_line_start > 0 && source.at[value_line_start - 1] != '\n')
                value_line_start--;
            uint32_t next_start = source.length;
            uint32_t attr_start = left;
            for (uint32_t i = 0; i < selected_node->element.attrs.count; i++) {
                const struct ast_attr *other = &selected_node->element.attrs.at[i];
                uint32_t other_start = byte_at(source, other->span);
                if (other_start > attr_start && other_start < next_start) {
                    uint32_t other_line_start = other_start;
                    while (other_line_start > 0 && source.at[other_line_start - 1] != '\n')
                        other_line_start--;
                    if (other_line_start == line_start || (other_start >= right
                                                          && other_line_start == value_line_start))
                        next_start = other_start;
                }
            }
            bool leading_only = horizontal_space(slice_range(source, line_start, left));
            if (next_start >= right && next_start < source.length
                && value_line_start != line_start) {
                return splice(source, left, right, (struct slice){}, true);
            } else if (next_start < source.length) {
                if (leading_only) {
                    right = next_start;
                } else {
                    while (left > line_start
                           && (source.at[left - 1] == ' ' || source.at[left - 1] == '\t'))
                        left--;
                    right = attribute_end(source, &file, style_attr);
                }
            } else if (leading_only) {
                left = line_start;
                right = line_end < source.length ? line_end + 1 : line_end;
            } else {
                while (left > line_start
                       && (source.at[left - 1] == ' ' || source.at[left - 1] == '\t'))
                    left--;
                right = attribute_end(source, &file, style_attr);
            }
            return splice(source, left, right, (struct slice){}, true);
        }
        return splice(source, start, end, value_spelling(value), false);
    }
    if (remove) {
        out.message = format("`{}` does not author `{}`. Inspect its style origin or remove a property it writes.",
                             test_id, property);
        return out;
    }
    uint32_t insert = parenthesized ? paren_content_end : head_end;
    while (insert > head_start && (source.at[insert - 1] == ' ' || source.at[insert - 1] == '\t'))
        insert--;
    if (!parenthesized && insert > head_start && source.at[insert - 1] == ':')
        insert--;
    if (numeric_candidate(value) && !finite_numeric_spelling(value)) {
        out.message = format("`{}` is not a finite Contract number with a supported spelling.", value);
        return out;
    }
    struct slice rendered = value_spelling(value);
    struct slice addition;
    if (parenthesized) {
        if (insert == open_paren + 1)
            addition = format("{}={}", property, rendered);
        else if (source.at[insert - 1] == ',')
            addition = format(" {}={}", property, rendered);
        else
            addition = format(", {}={}", property, rendered);
    } else {
        addition = format(" {}={}", property, rendered);
    }
    return splice(source, insert, insert, addition, false);
}

struct advanced_style_edit_location style_edit_locate(struct slice source, struct slice test_id,
                                                      struct slice property, struct slice value,
                                                      bool remove) {
    return edit_parsed(source, test_id, property, value, remove, false, 0, 0);
}

struct advanced_style_edit_location style_edit_selected(struct slice source, struct slice test_id,
                                                        struct slice property, struct slice value,
                                                        bool remove, uint32_t start, uint32_t end) {
    return edit_parsed(source, test_id, property, value, remove, true, start, end);
}
