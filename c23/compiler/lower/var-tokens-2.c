// contract/lower/src/var_tokens.rs
#include "lower.h"

static struct slice var_tokens_kind_words(enum measure_kind kind);

// Whether `c` is a word character of a custom property name, and whether it is a name character.
static bool var_tokens_word_char(uint32_t c) {
    return is_ascii_alphanumeric(c) || c == '-' || c == '_';
}

static bool var_tokens_name_char(uint32_t c) {
    return var_tokens_word_char(c) || c == '.';
}

static bool var_tokens_all_names(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (!var_tokens_name_char((uint8_t)text.at[i]))
            return false;
    return true;
}

// The index of the first character at or after `j` that is not whitespace.
static uint32_t var_tokens_skip(struct slice text, uint32_t j) {
    struct slice rest = slice_from(text, j);
    return j + rest.length - slice_trim_start(rest).length;
}

// Whether `name` is `prefix` (without its leading dashes) followed by an edge.
static bool var_tokens_edge(struct slice name, struct slice prefix) {
    struct slice rest;
    return slice_strip_prefix(name, slice_trim_start_of(prefix, TEXT("-")), &rest)
           && env_edge_from_name(rest).some;
}

static bool var_tokens_not_host_property(void *context, struct slice name) {
    (void)context;
    return !var_tokens_host_property(name);
}

static bool var_tokens_any_admits(struct generated_style_id_list rows, enum theme_kind kind) {
    EACH (row, rows)
        if (theme_admits(kind, *row))
            return true;
    return false;
}

// var_tokens.rs:573-659
void var_tokens_value(struct expr *e, const struct var_tokens_tokens *tokens, enum var_tokens_mode mode,
                      struct rewritten *out, struct var_tokens_why_slice_syntax_span_triple_option *refused) {
    if (e->kind == EXPR_TEMPLATE && var_tokens_completed(&e->template.parts, tokens))
        return;
    switch (e->kind) {
    case EXPR_STR: {
        if (mode == VAR_TOKENS_MODE_WHOLE && !var_tokens_whole_var(e->str.text).some)
            return;
        struct scalar_option quote = {};
        struct slice_slice_list_pair_option next = {};
        struct var_tokens_why why = {};
        if (var_tokens_text(e->str.text, tokens, false, &quote, &next, &why)) {
            if (next.some) {
                EACH (f, next.value.second)
                    PUSH(&out->fallbacks, ((struct syntax_span_slice_pair){e->str.span, *f}));
                e->str.text = next.value.first;
            }
        } else if (mode == VAR_TOKENS_MODE_ROW && !refused->some) {
            *refused = (struct var_tokens_why_slice_syntax_span_triple_option){
                true, {why, e->str.text, e->str.span}};
        }
        break;
    }
    case EXPR_TEMPLATE: {
        if (mode != VAR_TOKENS_MODE_ROW)
            break;
        struct scalar_option quote = {};
        uint32_t n = e->template.parts.count;
        for (uint32_t i = 0; i < n; i++) {
            struct template_part *part = &e->template.parts.at[i];
            // A literal in a hole (an argument, once expanded) is more of the template's CSS: a string it
            // opens or closes is the template's.
            bool hole = i + 1 < n && e->template.parts.at[i + 1].kind == TEMPLATE_PART_EXPR;
            struct slice *s;
            struct syntax_span at;
            if (part->kind == TEMPLATE_PART_TEXT) {
                s = &part->text;
                at = e->template.span;
            } else if (part->expr.kind == EXPR_STR) {
                s = &part->expr.str.text;
                at = part->expr.str.span;
            } else {
                if (!quote.some)
                    var_tokens_value(&part->expr, tokens, mode, out, refused);
                continue;
            }
            struct slice_slice_list_pair_option next = {};
            struct var_tokens_why why = {};
            if (var_tokens_text(*s, tokens, hole, &quote, &next, &why)) {
                if (next.some) {
                    EACH (f, next.value.second)
                        PUSH(&out->fallbacks, ((struct syntax_span_slice_pair){at, *f}));
                    *s = next.value.first;
                }
            } else if (!refused->some) {
                *refused = (struct var_tokens_why_slice_syntax_span_triple_option){true, {why, *s, at}};
            }
        }
        break;
    }
    case EXPR_TERNARY:
        var_tokens_value(e->ternary.yes, tokens, mode, out, refused);
        var_tokens_value(e->ternary.no, tokens, mode, out, refused);
        break;
    case EXPR_ENUM_MATCH:
        EACH (arm, e->enum_match.arms)
            var_tokens_value(&arm->body, tokens, mode, out, refused);
        break;
    case EXPR_MATCH:
        var_tokens_value(e->match.some, tokens, mode, out, refused);
        var_tokens_value(e->match.none, tokens, mode, out, refused);
        break;
    case EXPR_LET:
        var_tokens_value(e->let.value, tokens, mode, out, refused);
        var_tokens_value(e->let.body, tokens, mode, out, refused);
        break;
    case EXPR_BINARY:
        if (e->binary.op == BIN_OP_ADD) {
            var_tokens_value(e->binary.left, tokens, mode, out, refused);
            var_tokens_value(e->binary.right, tokens, mode, out, refused);
        }
        break;
    case EXPR_TYPED: {
        // Its type admitted the argument as written, which the row no longer holds.
        struct expr authored = expr_clone(e->typed.value);
        var_tokens_value(e->typed.value, tokens, mode, out, refused);
        if (!expr_equal(e->typed.value, &authored))
            *e = expr_clone(e->typed.value);
        break;
    }
    default:
        break;
    }
}

// var_tokens.rs:666-714
bool var_tokens_completed(struct template_part_list *parts, const struct var_tokens_tokens *tokens) {
    uint32_t n = parts->count;
    if (n < 3)
        return false;
    struct template_part *first_part = &parts->at[0];
    struct template_part *last_part = &parts->at[n - 1];
    if (first_part->kind != TEMPLATE_PART_TEXT || last_part->kind != TEMPLATE_PART_TEXT)
        return false;
    struct slice first = slice_trim_start(first_part->text);
    if (first.length < 6 || !slice_equal_ignore_case(slice_to(first, 6), TEXT("var(--")))
        return false;
    struct slice start = slice_from(first, 6);
    struct slice end;
    if (!slice_strip_suffix(slice_trim_end(last_part->text), TEXT(")"), &end))
        return false;
    // Only the name's own text between the holes: a space, a comma (a fallback) or another call makes it
    // more than a name.
    for (uint32_t i = 1; i + 1 < n; i++)
        if (parts->at[i].kind == TEMPLATE_PART_TEXT && !var_tokens_all_names(parts->at[i].text))
            return false;
    if (!var_tokens_all_names(start) || !var_tokens_all_names(end))
        return false;
    bool found = false;
    EACH (token, tokens->names)
        if (slice_starts(token->first, start) && slice_ends(token->first, end)
            && token->first.length > start.length + end.length) {
            found = true;
            break;
        }
    if (!found)
        return false;
    parts->at[0].text = start;
    parts->at[n - 1].text = end;
    // As the parser writes a template, with no empty text.
    RETAIN(part, parts, !(part->kind == TEMPLATE_PART_TEXT && part->text.length == 0));
    return true;
}

// var_tokens.rs:719-727
struct slice_bool_pair_option var_tokens_whole_var(struct slice text) {
    text = slice_trim(text);
    struct scalar_option quote = {};
    struct var_tokens_found_list found = var_tokens_calls(text, false, &quote);
    if (found.count == 1 && found.at[0].kind == VAR_TOKENS_FOUND_CALL && found.at[0].call.at.start == 0
        && found.at[0].call.at.end == text.length)
        return (struct slice_bool_pair_option){true, {found.at[0].call.name, found.at[0].call.fallback.some}};
    return (struct slice_bool_pair_option){};
}

// var_tokens.rs:742-744
bool var_tokens_adjacent(uint32_t c) {
    return is_ascii_alphanumeric(c) || c == '.' || c == '_' || c == '-';
}

// var_tokens.rs:750-802
bool var_tokens_text(struct slice text, const struct var_tokens_tokens *tokens, bool hole,
                     struct scalar_option *quote, struct slice_slice_list_pair_option *out,
                     struct var_tokens_why *error) {
    *out = (struct slice_slice_list_pair_option){};
    struct var_tokens_found_list found = var_tokens_calls(text, hole, quote);
    if (!found.count)
        return true;
    struct builder b = {};
    struct slice_list fallbacks = {};
    uint32_t at = 0;
    for (uint32_t k = 0; k < found.count; k++) {
        struct var_tokens_found *f = &found.at[k];
        if (f->kind == VAR_TOKENS_FOUND_BAD) {
            *error = f->bad;
            return false;
        }
        struct size_range range = f->call.at;
        struct slice name = f->call.name;
        bool has_fallback = f->call.fallback.some;
        if (var_tokens_host_property(name))
            continue;
        bool scoped = slice_slice_syntax_span_pair_map_has(tokens->properties, name);
        if (!var_tokens_tokens_declares(tokens, name)) {
            if (scoped)
                continue;
            *error = (struct var_tokens_why){VAR_TOKENS_WHY_UNKNOWN, .unknown = {name, has_fallback}};
            return false;
        }
        // A design that does not parse names no token: its refusal fails the build, and no fallback is said
        // to be unused.
        if (has_fallback && tokens->parsed)
            PUSH(&fallbacks, slice_range(text, range.start, range.end));
        if (scoped)
            continue;
        // A CSS substitution cannot join two tokens into a new design name.
        put(&b, slice_range(text, at, range.start));
        uint32_t last = slice_last(built(&b));
        if (last != NONE && var_tokens_adjacent(last))
            put_byte(&b, ' ');
        put(&b, name);
        if (var_tokens_adjacent(slice_first(slice_from(text, range.end))))
            put_byte(&b, ' ');
        at = range.end;
    }
    put(&b, slice_from(text, at));
    *out = (struct slice_slice_list_pair_option){true, {built(&b), fallbacks}};
    return true;
}

// var_tokens.rs:805-807
bool var_tokens_reads_property(const struct expr *e) {
    return scoped_reference(e, var_tokens_not_host_property, nullptr).some;
}

// var_tokens.rs:810-824
bool var_tokens_host_property(struct slice name) {
    if (slice_equal(name, slice_trim_start_of(KEYBOARD_BOTTOM, TEXT("-"))))
        return true;
    for (uint32_t i = 0; i < BAR_INSETS.count; i++)
        if (slice_equal(name, slice_from(BAR_INSETS.at[i], 2)))
            return true;
    if (inline_inset_parse(name).some)
        return true;
    if (var_tokens_edge(name, LOCAL_PREFIX) || var_tokens_edge(name, WINDOW_PREFIX)
        || var_tokens_edge(name, SCREEN_PREFIX))
        return true;
    for (uint32_t i = 0; i < REGION_ALL.count; i++)
        if (var_tokens_edge(name, region_prefix(REGION_ALL.at[i])))
            return true;
    return false;
}

// var_tokens.rs:827-907
struct var_tokens_found_list var_tokens_calls(struct slice text, bool hole, struct scalar_option *quote) {
    struct var_tokens_found_list found = {};
    uint32_t i = 0;
    while (i < text.length) {
        uint32_t c = (uint8_t)text.at[i];
        if (quote->some) {
            if (c == quote->value)
                quote->some = false;
            i++;
            continue;
        }
        if (c == '"' || c == '\'') {
            *quote = (struct scalar_option){true, c};
            i++;
            continue;
        }
        bool opens = i + 4 <= text.length
                     && slice_equal_ignore_case(slice_range(text, i, i + 4), TEXT("var("))
                     && !(i > 0 && var_tokens_word_char((uint8_t)text.at[i - 1]));
        if (!opens) {
            i++;
            continue;
        }
        uint32_t start = var_tokens_skip(text, i + 4);
        // A name that the hole computes reaches the text's end, with a hole after it.
        bool computed_at_start = start >= text.length && hole;
        struct slice rest;
        if (!slice_strip_prefix(slice_from(text, start), TEXT("--"), &rest)) {
            struct var_tokens_found bad = {
                .kind = VAR_TOKENS_FOUND_BAD,
                .bad = {computed_at_start ? VAR_TOKENS_WHY_COMPUTED : VAR_TOKENS_WHY_UNNAMED},
            };
            PUSH(&found, bad);
            i = start;
            continue;
        }
        uint32_t name_at = text.length - rest.length;
        uint32_t name_end = name_at;
        while (name_end < text.length && var_tokens_name_char((uint8_t)text.at[name_end]))
            name_end++;
        struct slice name = slice_range(text, name_at, name_end);
        uint32_t after = var_tokens_skip(text, name_end);
        bool at_end = after >= text.length;
        bool computed_at_after = at_end && hole;
        if (!at_end && text.at[after] == ')' && name.length) {
            struct var_tokens_found call = {.kind = VAR_TOKENS_FOUND_CALL,
                                            .call = {{i, after + 1}, name, {}}};
            PUSH(&found, call);
            i = after + 1;
        } else if (!at_end && text.at[after] == ',' && name.length) {
            struct size_option close_at = var_tokens_close(text, after + 1);
            if (close_at.some) {
                struct slice fallback = slice_trim(slice_range(text, after + 1, close_at.value));
                struct var_tokens_found call = {
                    .kind = VAR_TOKENS_FOUND_CALL,
                    .call = {{i, close_at.value + 1}, name, {true, fallback}},
                };
                PUSH(&found, call);
                i = close_at.value + 1;
            } else {
                struct var_tokens_found bad = {
                    .kind = VAR_TOKENS_FOUND_BAD,
                    .bad = {hole ? VAR_TOKENS_WHY_COMPUTED : VAR_TOKENS_WHY_UNNAMED},
                };
                PUSH(&found, bad);
                i = text.length;
            }
        } else {
            struct var_tokens_found bad = {
                .kind = VAR_TOKENS_FOUND_BAD,
                .bad = {computed_at_after ? VAR_TOKENS_WHY_COMPUTED : VAR_TOKENS_WHY_UNNAMED},
            };
            PUSH(&found, bad);
            i = after;
        }
    }
    return found;
}

// var_tokens.rs:911-925
struct size_option var_tokens_close(struct slice text, size_t from) {
    size_t depth = 0;
    bool quoted = false;
    uint8_t quote_char = 0;
    for (size_t k = from; k < text.length; k++) {
        uint8_t c = text.at[k];
        if (quoted) {
            if (c == quote_char)
                quoted = false;
        } else if (c == '"' || c == '\'') {
            quoted = true;
            quote_char = c;
        } else if (c == '(') {
            depth++;
        } else if (c == ')') {
            if (depth == 0)
                return (struct size_option){true, k};
            depth--;
        }
    }
    return (struct size_option){};
}

// var_tokens.rs:928-985
struct lower_error var_tokens_refusal(const struct ast_attr *a, struct var_tokens_why why,
                                      struct slice literal, struct syntax_span span,
                                      const struct var_tokens_tokens *tokens) {
    struct slice written = format("`{}=\"{}\"`", a->name, literal);
    switch (why.kind) {
    case VAR_TOKENS_WHY_UNNAMED:
        return (struct lower_error){
            TEXT("lower-attr-value"),
            format("{}: a `var()` names a token of the design as a custom property, `var(--name)`", written),
            span,
        };
    case VAR_TOKENS_WHY_COMPUTED:
        return (struct lower_error){
            TEXT("lower-attr-value"),
            format("{}: a `var()` names its token whole; a token's name from data is the value itself "
                   "(`{}=name`), which the "
                   "runtime reads against the design",
                   written, a->name),
            span,
        };
    case VAR_TOKENS_WHY_UNKNOWN:
        break;
    }
    struct slice name = why.unknown.first;
    bool fallback = why.unknown.second;
    struct slice_list properties = {};
    EACH (entry, tokens->properties)
        PUSH(&properties, entry->key);
    struct slice_option suggested = spelling_suggestion(name, properties);
    if (suggested.some)
        return (struct lower_error){
            TEXT("forma-unknown-token"),
            format("In {}, no element or design token declares `--{}`. Did you mean `--{}`?", written, name,
                   suggested.value),
            span,
        };
    struct measure_kind_list kinds = var_tokens_kinds(a);
    struct slice_list words = {};
    EACH (kind, kinds)
        PUSH(&words, var_tokens_kind_words(*kind));
    struct slice said = slice_join(words, TEXT(" or "));
    struct slice_list declared = var_tokens_tokens_matching(tokens, kinds);
    struct slice listed;
    if (declared.count == 0 && !tokens->designed) {
        listed = TEXT("this app has no design. Declare the token in `app.forma` or run `contract forma "
                      "import css <stylesheet>`");
    } else if (declared.count == 0) {
        listed = format("the design declares no {} token", said);
    } else {
        struct slice_list shown = {};
        for (uint32_t k = 0; k < declared.count && k < 20; k++)
            PUSH(&shown, format("`{}`", declared.at[k]));
        struct slice more = declared.count > 20 ? format(" and {} more", declared.count - 20) : TEXT("");
        listed = format("its {} tokens are {}{}", said, slice_join(shown, TEXT(", ")), more);
    }
    struct slice dotted = {};
    EACH (token, tokens->names) {
        if (slice_contains(token->first, TEXT("."))
            && slice_equal(slice_replace(token->first, TEXT("."), TEXT("-")), name)) {
            dotted = format("; `var(--{})` names `{}`", token->first, token->first);
            break;
        }
    }
    struct slice role = {};
    struct u8_slice_pair_option named = theme_role_named(format("-{}", name));
    if (named.some)
        role = format("; `{}` is a role, which a row names bare (`{}=\"{}\"`)", named.value.second, a->name,
                      named.value.second);
    struct slice fallback_note =
        fallback
            ? TEXT(
                  "; the fallback is not used for a name the design lacks, so a misspelt name never ships it")
            : TEXT("");
    return (struct lower_error){
        TEXT("forma-unknown-token"),
        format("{}: `--{}` is no token of this app's design; {}{}{}{}", written, name, listed, dotted, role,
               fallback_note),
        span,
    };
}

// var_tokens.rs:988-1015
struct measure_kind_list var_tokens_kinds(const struct ast_attr *a) {
    struct slice name = a->name;
    struct slice_slice_pair_option state = state_of(a->name);
    if (state.some)
        name = state.value.second;
    if (motion_is_row(name))
        return LIST_OF(struct measure_kind_list, MEASURE_KIND_DURATION, MEASURE_KIND_EASING);
    if (slice_is(name, "font"))
        return LIST_OF(struct measure_kind_list, MEASURE_KIND_TYPE);
    if (slice_is(name, "font-family"))
        return LIST_OF(struct measure_kind_list, MEASURE_KIND_FAMILY);
    struct ast_attr copy = *a;
    copy.name = name;
    struct generated_style_id_list rows = valued_rows(&copy);
    struct measure_kind_list out = {};
    if (var_tokens_any_admits(rows, THEME_KIND_COLOR))
        PUSH(&out, MEASURE_KIND_COLOR);
    if (var_tokens_any_admits(rows, THEME_KIND_LENGTH))
        PUSH(&out, MEASURE_KIND_LENGTH);
    if (var_tokens_any_admits(rows, THEME_KIND_NUMBER))
        PUSH(&out, MEASURE_KIND_NUMBER);
    if (var_tokens_any_admits(rows, THEME_KIND_BOX_SHADOW))
        PUSH(&out, MEASURE_KIND_BOX_SHADOW);
    if (var_tokens_any_admits(rows, THEME_KIND_TEXT_SHADOW))
        PUSH(&out, MEASURE_KIND_TEXT_SHADOW);
    return out;
}

// var_tokens.rs:1018-1025
// A kind in an author's words.
static struct slice var_tokens_kind_words(enum measure_kind kind) {
    switch (kind) {
    case MEASURE_KIND_COLOR:
        return TEXT("colour");
    case MEASURE_KIND_BOX_SHADOW:
        return TEXT("box shadow");
    case MEASURE_KIND_TEXT_SHADOW:
        return TEXT("text shadow");
    default:
        return measure_kind_name(kind);
    }
}
