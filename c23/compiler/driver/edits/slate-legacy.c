// contract/cli/src/edits/slate_legacy.rs
#include "../driver.h"

LIST(slate_legacy_token_run_list, struct raw_token_list);

// slate_legacy.rs:8-88
struct diagnostic_fix_option slate_legacy_fix(const struct compile_error *error, struct slice file_display,
                                              struct slice text, struct size_size_pair_option range,
                                              struct file_fix_cache *cache) {
    if (!range.some)
        return (struct diagnostic_fix_option){};
    size_t start = range.value.first, end = range.value.second;
    if (slice_is(error->id, "syntax-legacy-fn-return")) {
        if (start <= end && end <= text.length && slice_equal(slice_range(text, start, end), TEXT(":")))
            return (struct diagnostic_fix_option){
                true,
                edits_single_edit_fix(TEXT("Replace `:` with ` ->`"), FIX_APPLICABILITY_MACHINE_APPLICABLE,
                                      file_display, file_fix_cache_revision(cache, text),
                                      (struct size_size_pair){start, end}, TEXT(" ->"))};
    } else if (slice_is(error->id, "syntax-legacy-boolean-op")) {
        struct size_size_slice_triple ident = rewrite_ident_at(text, start, end);
        size_t rs = ident.first, re = ident.second;
        struct slice title, replacement;
        if (slice_is(ident.third, "and")) {
            title = TEXT("Replace `and` with `&&`");
            replacement = TEXT("&&");
        } else if (slice_is(ident.third, "or")) {
            title = TEXT("Replace `or` with `||`");
            replacement = TEXT("||");
        } else if (slice_is(ident.third, "not")) {
            title = TEXT("Replace `not` with `!`");
            replacement = TEXT("!");
            while (re < text.length && (text.at[re] == ' ' || text.at[re] == '\t'))
                re++;
        } else {
            return (struct diagnostic_fix_option){};
        }
        return (struct diagnostic_fix_option){
            true, edits_single_edit_fix(title, FIX_APPLICABILITY_MACHINE_APPLICABLE, file_display,
                                        file_fix_cache_revision(cache, text), (struct size_size_pair){rs, re},
                                        replacement)};
    } else if (slice_is(error->id, "syntax-legacy-else-if")) {
        struct slice after_else;
        if (!slice_strip_prefix(slice_from(text, start), TEXT("else"), &after_else))
            return (struct diagnostic_fix_option){};
        uint32_t ws = 0;
        while (ws < after_else.length && (after_else.at[ws] == ' ' || after_else.at[ws] == '\t'))
            ws++;
        uint32_t after_if = ws + 2;
        bool word_follows =
            after_if < after_else.length
            && (is_ascii_alphanumeric((uint8_t)after_else.at[after_if]) || after_else.at[after_if] == '_');
        if (slice_starts(slice_from(after_else, ws), TEXT("if")) && !word_follows)
            return (struct diagnostic_fix_option){
                true, edits_single_edit_fix(
                          TEXT("Replace `else if` with `elif`"), FIX_APPLICABILITY_MACHINE_APPLICABLE,
                          file_display, file_fix_cache_revision(cache, text),
                          (struct size_size_pair){start, start + 4 + ws + 2}, TEXT("elif"))};
    } else if (slice_is(error->id, "type-legacy-record-copy")) {
        struct text_replacement_option edit = slate_legacy_record_copy_replacement(text, error->span);
        if (!edit.some)
            return (struct diagnostic_fix_option){};
        return (struct diagnostic_fix_option){
            true, edits_single_edit_fix(format("Rewrite record copy as `{}`", edit.value.text),
                                        FIX_APPLICABILITY_MACHINE_APPLICABLE, file_display,
                                        file_fix_cache_revision(cache, text),
                                        (struct size_size_pair){edit.value.start, edit.value.end},
                                        edit.value.text)};
    }
    return (struct diagnostic_fix_option){};
}

// slate_legacy.rs:92-187
// The type checker identifies the constructor. Keep its argument spelling, including
// comments, and group a compound base before applying a postfix update or field read.
struct text_replacement_option slate_legacy_record_copy_replacement(struct slice text,
                                                                    struct syntax_span span) {
    struct size_size_pair_option name = edits_span_byte_range(text, span);
    if (!name.some)
        return (struct text_replacement_option){};
    size_t start = name.value.first, name_end = name.value.second;
    // `text.get(name_end..)` is None inside a character.
    if (name_end < text.length && ((uint8_t)text.at[name_end] & 0xC0) == 0x80)
        return (struct text_replacement_option){};
    struct slice src = slice_from(text, name_end);
    struct raw_token_list tokens = lex_raw_scan_raw(src);
    uint32_t open = 0;
    while (open < tokens.count && raw_token_is_trivia(tokens.at[open]))
        open++;
    if (open == tokens.count || !slice_is(raw_token_text(tokens.at[open], src), "("))
        return (struct text_replacement_option){};

    struct slate_legacy_token_run_list args = {};
    struct raw_token close = {};
    uint32_t first = open + 1, depth = 0;
    for (uint32_t i = first;; i++) {
        if (i >= tokens.count)
            return (struct text_replacement_option){};
        struct slice token_text = raw_token_text(tokens.at[i], src);
        if ((slice_is(token_text, ",") || slice_is(token_text, ")")) && depth == 0) {
            PUSH(&args, ((struct raw_token_list){tokens.at + first, i - first, 0}));
            if (slice_is(token_text, ")")) {
                close = tokens.at[i];
                break;
            }
            first = i + 1;
        } else if (slice_in(token_text, "(", "[", "{")) {
            depth++;
        } else if (slice_in(token_text, ")", "]", "}")) {
            if (!depth)
                return (struct text_replacement_option){};
            depth--;
        }
    }

    // The first argument is the base; `args` always holds at least one, the loop above pushes before it breaks.
    struct raw_token_list base = args.at[0];
    if (!base.count)
        return (struct text_replacement_option){};
    uint32_t base_start = tokens.at[open].end;
    uint32_t base_end = base.at[base.count - 1].end;
    struct slice base_text = slice_range(src, base_start, base_end);
    struct slice trimmed = slice_trim(base_text);
    bool simple = false;
    for (uint32_t i = 0; i < base.count; i++)
        simple |= base.at[i].kind == RAW_KIND_IDENT && slice_equal(raw_token_text(base.at[i], src), trimmed);

    struct builder result = {};
    put(&result, slice_to(src, tokens.at[open].start));
    if (simple)
        put(&result, trimmed);
    else
        put_format(&result, "({})", base_text);

    uint32_t fields_count = args.count - 1;
    if (fields_count) {
        uint32_t end = close.start;
        uint32_t cursor = base_end + 1;
        struct builder updated = {};
        for (uint32_t index = 0; index < fields_count; index++) {
            struct raw_token_list field = args.at[index + 1];
            uint32_t k = 0;
            while (k < field.count && raw_token_is_trivia(field.at[k]))
                k++;
            if (k == field.count) {
                if (index + 1 != fields_count)
                    return (struct text_replacement_option){};
                break;
            }
            struct raw_token name_token = field.at[k++];
            while (k < field.count && raw_token_is_trivia(field.at[k]))
                k++;
            if (k == field.count)
                return (struct text_replacement_option){};
            struct raw_token eq = field.at[k++];
            while (k < field.count && raw_token_is_trivia(field.at[k]))
                k++;
            if (name_token.kind != RAW_KIND_IDENT || !slice_is(raw_token_text(eq, src), "=")
                || k == field.count)
                return (struct text_replacement_option){};
            put(&updated, slice_range(src, cursor, eq.start));
            put_byte(&updated, ':');
            cursor = eq.end;
            uint32_t next = slice_first(slice_from(src, cursor));
            if (next == NONE || !is_whitespace(next))
                put_byte(&updated, ' ');
        }
        if (!built(&updated).length) {
            put(&result, slice_range(src, cursor, end));
        } else {
            put(&updated, slice_range(src, cursor, end));
            struct slice updated_text = built(&updated);
            put(&result, TEXT(" with {"));
            uint32_t head = slice_first(updated_text), tail = slice_last(updated_text);
            if (head == NONE || !is_whitespace(head))
                put_byte(&result, ' ');
            put(&result, updated_text);
            if (tail == NONE || !is_whitespace(tail))
                put_byte(&result, ' ');
            put_byte(&result, '}');
        }
    }
    // The call's parentheses also made newlines inside field expressions insignificant.
    struct slice result_text = built(&result);
    if (slice_find(slice_to(src, close.start), TEXT("\n"), 0) != NONE) {
        struct builder wrapped = {};
        put_format(&wrapped, "({})", result_text);
        result_text = built(&wrapped);
    }
    return (struct text_replacement_option){
        true, (struct text_replacement){.start = start, .end = name_end + close.end, .text = result_text}};
}
