// forma/src/syntax.rs
#include "forma.h"

static const struct slice DIAL_WORDS_1[] = {TEXT("runtime"), TEXT("persist")};
static const struct slice_list DIAL_WORDS = {(void *)DIAL_WORDS_1, 2, 0};

// syntax.rs:426-428
bool syntax_dial_word(struct slice w) {
    return slice_list_has(DIAL_WORDS, w);
}

// A bare word of a dial's line, which `ranged` takes as metadata without a value.
static bool syntax_bare_word(struct slice what, struct slice w) {
    return slice_is(what, "dial") && syntax_dial_word(w);
}

// syntax.rs:433-533
struct forma_component_param_option syntax_ranged(const struct lex_line *l,
                                                  struct forma_diagnostic_list *errors, struct slice shape,
                                                  struct slice what) {
    struct slice name, rest, kind, value;
    if (!slice_split_once(l->text, TEXT(":"), &name, &rest) || !slice_contains(l->text, TEXT("="))) {
        PUSH(errors, syntax(l, shape));
        return (struct forma_component_param_option){};
    }
    if (!slice_split_once(rest, TEXT("="), &kind, &value)) {
        PUSH(errors, syntax(l, shape));
        return (struct forma_component_param_option){};
    }
    name = slice_trim(name);
    if (!lex_is_ident(name)) {
        PUSH(errors, syntax(l, format("`{}`: a {}'s name is an identifier", name, what)));
        return (struct forma_component_param_option){};
    }
    if (!slice_trim(kind).length) {
        PUSH(errors, syntax(l, format("`{}` has no kind: {}", name, shape)));
        return (struct forma_component_param_option){};
    }
    size_t start = l->text.length - value.length;
    // The value ends, outside parentheses, at `in`, the first `name=` or a
    // dial's bare word.
    struct size_slice_pair_list words = lex_words(value);
    uint32_t end = words.count;
    for (uint32_t i = 0; i < words.count; i++) {
        struct slice w = words.at[i].second;
        if (slice_is(w, "in") || syntax_meta_word(w).some || syntax_bare_word(what, w)) {
            end = i;
            break;
        }
    }
    if (!end) {
        PUSH(errors, syntax(l, format("`{}` has no value: {}", name, shape)));
        return (struct forma_component_param_option){};
    }
    struct size_slice_pair last = words.at[end - 1];
    uint32_t val_col = l->col + (uint32_t)(start + value.length - slice_trim_start(value).length);
    struct forma_component_param parsed = {
        .name = {name, l->line, l->col},
        .kind = slice_trim(kind),
        .value = {slice_trim(slice_to(value, (uint32_t)(last.first + last.second.length))), l->line, val_col},
    };
    uint32_t i = end;
    if (i < words.count && slice_is(words.at[i].second, "in")) {
        uint32_t from = i + 1;
        i = words.count;
        for (uint32_t j = from; j < words.count; j++) {
            struct slice w = words.at[j].second;
            if (syntax_meta_word(w).some || syntax_bare_word(what, w)) {
                i = j;
                break;
            }
        }
        struct builder joined = {};
        for (uint32_t j = from; j < i; j++)
            put(&joined, words.at[j].second);
        struct slice range = built(&joined);
        struct slice low = {}, high = {};
        if (!slice_split_once(range, TEXT(".."), &low, &high) || !low.length || !high.length) {
            PUSH(errors, syntax(l, format("`in {}`: a range is `low..high`", range)));
            return (struct forma_component_param_option){};
        }
        parsed.range = (struct slice_slice_pair_option){true, {low, high}};
    }
    for (uint32_t j = i; j < words.count; j++) {
        struct slice w = words.at[j].second;
        struct slice_slice_pair_option meta = syntax_meta_word(w);
        if (!meta.some) {
            if (!syntax_bare_word(what, w)) {
                PUSH(errors, syntax(l, format("`{}`: editor metadata is `name=value`", w)));
                return (struct forma_component_param_option){};
            }
            PUSH(&parsed.meta, {w, (struct slice){}});
            continue;
        }
        struct slice k = meta.value.first, v = meta.value.second;
        if (syntax_bare_word(what, k)) {
            PUSH(errors, syntax(l, format("`{}`: `{}` is written alone", w, k)));
            return (struct forma_component_param_option){};
        }
        struct slice unquoted = {}, why = {};
        if (!lex_unquote(v, &unquoted, &why)) {
            PUSH(errors, syntax(l, format("`{}=`: {}", k, why)));
            return (struct forma_component_param_option){};
        }
        PUSH(&parsed.meta, {k, unquoted});
    }
    return (struct forma_component_param_option){true, parsed};
}

// syntax.rs:536-539
struct slice_slice_pair_option syntax_meta_word(struct slice w) {
    struct slice k = {}, v = {};
    if (!slice_split_once(w, TEXT("="), &k, &v) || !lex_is_ident(k) || !v.length)
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {k, v}};
}

// syntax.rs:543-587
// A block of tokens: `params`' are named by a param's full or short name.
void syntax_tokens(struct lex_line_list body, struct syntax_token_list *out,
                   struct forma_diagnostic_list *errors, bool params) {
    if (!body.count)
        return;
    size_t indent = body.at[0].indent;
    bool in_when = false;
    size_t when_indent = 0;
    EACH (l, body) {
        if (l->indent > indent) {
            struct syntax_token *token = out->count ? &out->at[out->count - 1] : nullptr;
            if (!token || (in_when && when_indent != l->indent)) {
                PUSH(errors, forma_diagnostic_new(TEXT("forma-indent"),
                                                  TEXT("a deeper line is a `when` under the token above it"),
                                                  l->line, l->col));
                continue;
            }
            in_when = true;
            when_indent = l->indent;
            struct when_option line_when = syntax_when(l, errors);
            if (line_when.some)
                PUSH(&token->whens, line_when.value);
            continue;
        }
        in_when = false;
        if (l->indent < indent) {
            PUSH(errors, forma_diagnostic_new(TEXT("forma-indent"),
                                              TEXT("this block's tokens share one indent"), l->line, l->col));
            continue;
        }
        // `when = …` is a token called `when`; `when axis=value: …` a when.
        if (slice_starts(l->text, TEXT("when "))
            && !slice_starts(slice_trim_start(slice_from(l->text, 4)), TEXT("="))) {
            PUSH(errors, syntax(l, TEXT("a `when` is indented under its token")));
            continue;
        }
        struct syntax_token_option t = syntax_token(l, errors, params);
        if (t.some)
            PUSH(out, t.value);
    }
}

// syntax.rs:589-660
struct syntax_token_option syntax_token(const struct lex_line *l, struct forma_diagnostic_list *errors,
                                        bool params) {
    struct slice_slice_pair_option split = lex_split_top(l->text, '=');
    if (!split.some) {
        PUSH(errors, syntax(l, TEXT("a token is `name = value`")));
        return (struct syntax_token_option){};
    }
    struct slice lhs = split.value.first;
    struct slice name = slice_trim(lhs);
    struct slice_option kind = {};
    struct slice before = {}, after = {};
    if (slice_split_once(lhs, TEXT(":"), &before, &after)) {
        name = slice_trim(before);
        kind = (struct slice_option){true, slice_trim(after)};
    }
    if (params && kind.some) {
        PUSH(errors, syntax(l, format("`{}`: a param's kind is its component's, not written here", name)));
        return (struct syntax_token_option){};
    }
    if (params && !syntax_param_name(name)) {
        PUSH(errors,
             syntax(
                 l,
                 format(
                     "`{}`: a param is named `Component.param`, or in full, `file.contract#Component.param`",
                     name)));
        return (struct syntax_token_option){};
    }
    if (!params && !lex_is_name(name) && !syntax_role_spelling(name).some) {
        PUSH(errors,
             syntax(l, format("`{}`: a token's name is identifiers joined by `.`, or a role's", name)));
        return (struct syntax_token_option){};
    }
    struct syntax_at_slice value = syntax_value_at(l, lhs.length + 1);
    struct slice_slice_pair_list meta = {};
    // Metadata words (`scheme=fixed`) end the line, after the value.
    if (slice_find(value.value, TEXT("="), 0) != NONE) {
        struct size_slice_pair_list words = lex_words(value.value);
        uint32_t end = words.count;
        for (uint32_t i = words.count; i > 0 && syntax_meta_word(words.at[i - 1].second).some; i--)
            end = i - 1;
        if (end < words.count) {
            for (uint32_t i = end; i < words.count; i++) {
                struct slice_slice_pair_option m = syntax_meta_word(words.at[i].second);
                struct slice unquoted = {}, why = {};
                if (!lex_unquote(m.value.second, &unquoted, &why)) {
                    PUSH(errors, syntax(l, format("`{}=`: {}", m.value.first, why)));
                    return (struct syntax_token_option){};
                }
                PUSH(&meta, {m.value.first, unquoted});
            }
            value.value = slice_trim_end(slice_to(value.value, (uint32_t)words.at[end].first));
        }
    }
    if (!value.value.length) {
        PUSH(errors, syntax(l, format("`{}` has no value", name)));
        return (struct syntax_token_option){};
    }
    return (struct syntax_token_option){
        true,
        {
            .name = {name, l->line, l->col},
            .kind = kind,
            .value = value,
            .meta = meta,
        },
    };
}

// Whether an `=` in `conds` has a space on either side of it.
static bool syntax_spaced_equals(struct slice conds) {
    for (uint32_t i = 0; i < conds.length; i++) {
        if (conds.at[i] != '=')
            continue;
        if (slice_trim_end(slice_to(conds, i)).length < i)
            return true;
        if (slice_trim_start(slice_from(conds, i + 1)).length < conds.length - i - 1)
            return true;
    }
    return false;
}

// syntax.rs:662-704
struct when_option syntax_when(const struct lex_line *l, struct forma_diagnostic_list *errors) {
    struct slice shape = TEXT("a `when` is `when axis=value …: value`");
    struct slice rest = {};
    if (!slice_strip_prefix(l->text, TEXT("when "), &rest)) {
        PUSH(errors, syntax(l, shape));
        return (struct when_option){};
    }
    struct slice_slice_pair_option split = lex_split_top(rest, ':');
    if (!split.some) {
        PUSH(errors, syntax(l, shape));
        return (struct when_option){};
    }
    struct slice conds = split.value.first;
    struct slice normalized = syntax_spaced_equals(conds) ? lex_tight_equals(conds) : conds;
    struct slice_slice_pair_list parsed = {};
    EACH (c, slice_split_whitespace(normalized)) {
        struct slice a = {}, v = {};
        if (!slice_split_once(*c, TEXT("="), &a, &v) || !lex_is_ident(a) || !lex_is_ident(v)) {
            PUSH(errors, syntax(l, format("`{}`: {}", *c, shape)));
            return (struct when_option){};
        }
        PUSH(&parsed, {a, v});
    }
    struct syntax_at_slice value = syntax_value_at(l, (sizeof "when " - 1) + conds.length + 1);
    if (!parsed.count || !value.value.length) {
        PUSH(errors, syntax(l, shape));
        return (struct when_option){};
    }
    return (struct when_option){true, {.conds = parsed, .value = value, .line = l->line, .col = l->col}};
}
