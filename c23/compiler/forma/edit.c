// forma/src/edit.rs, forma/src/fmt.rs
#include "edit.h"

static bool valid_edit(struct slice name, struct slice raw, bool dial, struct slice *error) {
    struct slice_slice_pair_option limit = css_over_bytes(TEXT("a name"), name);
    if (limit.some) {
        *error = limit.value.second;
        return false;
    }
    if (dial ? !lex_is_ident(name) : !lex_is_name(name) && !syntax_role_spelling(name).some) {
        *error = dial ? format("`{}`: an axis and its values are identifiers", name)
                      : format("`{}`: a token's name is identifiers joined by `.`, or a role's", name);
        return false;
    }
    struct slice value = slice_trim(raw);
    limit = css_over_limit(value);
    if (limit.some) {
        *error = limit.value.second;
        return false;
    }
    if (slice_contains(raw, TEXT("\n")) || slice_contains(raw, TEXT("\r"))) {
        *error = TEXT("`value` is one line");
        return false;
    }
    struct size_slice_pair_list words = lex_words(value);
    bool clause = words.count && syntax_meta_word(words.at[words.count - 1].second).some;
    EACH (word, words) {
        if (slice_is(word->second, "in") || (dial && syntax_dial_word(word->second))) {
            clause = true;
            break;
        }
    }
    if (!value.length || clause || lex_split_comment(raw).second.some) {
        *error = format("`{}`: a value alone, with no comment, metadata or range after it", value);
        return false;
    }
    return true;
}

static bool dial_suffix(struct slice word) {
    return syntax_meta_word(word).some || syntax_dial_word(word);
}

// Tokens take trailing key=value words. A dial's first clause ends its value,
// and the bare flags on its line form a separate group from key=value words.
static void put_suffix(struct builder *out, struct slice rhs, bool dial) {
    struct size_slice_pair_list words = lex_words(slice_trim(rhs));
    uint32_t at;
    if (dial) {
        at = 0;
        while (at < words.count && !slice_is(words.at[at].second, "in") && !dial_suffix(words.at[at].second))
            at++;
        if (at < words.count && slice_is(words.at[at].second, "in")) {
            put(out, TEXT("  in "));
            at++;
            while (at < words.count && !dial_suffix(words.at[at].second))
                put(out, words.at[at++].second);
        }
    } else {
        at = words.count;
        while (at && syntax_meta_word(words.at[at - 1].second).some)
            at--;
    }
    bool was_bare = false;
    for (uint32_t i = at; i < words.count; i++) {
        bool bare = dial && syntax_dial_word(words.at[i].second);
        put(out, i == at || bare != was_bare ? TEXT("  ") : TEXT(" "));
        put(out, words.at[i].second);
        was_bare = bare;
    }
}

static struct slice replace_line(struct slice before, uint32_t line, bool dial, struct slice value) {
    uint32_t start = 0;
    for (uint32_t i = 1; i < line; i++) {
        uint32_t next = slice_find(before, TEXT("\n"), start);
        if (next == NONE)
            return before;
        start = next + 1;
    }
    uint32_t end = slice_find(before, TEXT("\n"), start);
    if (end == NONE)
        end = before.length;
    struct slice raw = slice_range(before, start, end);
    struct slice_slice_option_pair parts = lex_split_comment(slice_trim_end_of(raw, TEXT("\r")));
    struct slice_slice_pair_option split = lex_split_top(slice_trim(parts.first), '=');
    if (!split.some)
        return before;
    struct builder out = {};
    uint32_t indent = parts.first.length - slice_trim_start_of(parts.first, TEXT(" ")).length;
    put(&out, slice_to(before, start + indent));
    struct slice name, kind;
    if (slice_split_once(split.value.first, TEXT(":"), &name, &kind)) {
        put(&out, slice_trim(name));
        put(&out, TEXT(": "));
        put(&out, slice_trim(kind));
    } else {
        put(&out, slice_trim(split.value.first));
    }
    put(&out, TEXT(" = "));
    put(&out, slice_trim(value));
    put_suffix(&out, split.value.second, dial);
    if (parts.second.some) {
        put(&out, TEXT("  "));
        put(&out, slice_trim_end(parts.second.value));
    }
    if (slice_ends(raw, TEXT("\r")))
        put(&out, TEXT("\r"));
    put(&out, slice_from(before, end));
    return built(&out);
}

bool forma_set_token_text(struct slice before, struct slice name, struct slice value, const struct vocab *vocab,
                          const struct forma_params_params *params, struct slice *edited, struct slice *error) {
    struct slice authored;
    bool dial;
    uint32_t line;
    if (!forma_edit_resolve(before, name, value, vocab, &authored, &dial, &line, error)
        || !valid_edit(authored, value, dial, error))
        return false;
    struct slice text = replace_line(before, line, dial, value);
    struct forma_diagnostic_list errors = {};
    struct folding result;
    bool ok;
    if (params && (params->list.count || params->joined.count || params->joined_icons.count)) {
        struct design design;
        ok = syntax_parse(text, &design, &errors)
             && forma_check_design(params_laid(&design, params), vocab, &result, &errors);
    } else {
        ok = forma_check(text, vocab, &result, &errors);
    }
    if (!ok) {
        *error = errors.count ? errors.at[0].message : TEXT("could not check the design");
        return false;
    }
    *edited = text;
    return true;
}
