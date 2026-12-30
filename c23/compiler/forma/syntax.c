// forma/src/syntax.rs
#include "forma.h"

static const struct slice DIAL_WORDS_1[] = {TEXT("runtime"), TEXT("persist")};
static const struct slice_list DIAL_WORDS = {(void *)DIAL_WORDS_1, 2, 0};

// syntax.rs:68-74
struct slice dial_kind_name(enum dial_kind self) {
    switch (self) {
    case DIAL_KIND_COLOR:
        return TEXT("color");
    case DIAL_KIND_LENGTH:
        return TEXT("length");
    case DIAL_KIND_NUMBER:
        return TEXT("number");
    }
    UNREACHABLE("dial kind");
}

// Refusals are reported in the order of their place in the source.
static int by_line_col(const void *a, const void *b) {
    const struct forma_diagnostic *x = a, *y = b;
    if (x->line != y->line)
        return x->line < y->line ? -1 : 1;
    if (x->col != y->col)
        return x->col < y->col ? -1 : 1;
    return 0;
}

// The bit of a block that a design has once at most; 0 for the other words.
static uint8_t block_bit(struct slice word) {
    if (slice_is(word, "axes"))
        return 1 << 0;
    if (slice_is(word, "dials"))
        return 1 << 1;
    if (slice_is(word, "theme"))
        return 1 << 2;
    if (slice_is(word, "icons"))
        return 1 << 3;
    if (slice_is(word, "exports"))
        return 1 << 4;
    if (slice_is(word, "params"))
        return 1 << 5;
    return 0;
}

static bool parse_axis_entry(void *context, const struct lex_line *l, struct forma_diagnostic_list *errors) {
    struct design *design = context;
    struct forma_syntax_axis_option axis = syntax_axis(l, errors);
    if (axis.some)
        PUSH(&design->axes, axis.value);
    return axis.some;
}

static bool parse_dial_entry(void *context, const struct lex_line *l, struct forma_diagnostic_list *errors) {
    struct design *design = context;
    struct dial_option dial = syntax_dial(l, errors);
    if (dial.some)
        PUSH(&design->dials, dial.value);
    return dial.some;
}

static bool parse_export(void *context, const struct lex_line *l, struct forma_diagnostic_list *errors) {
    struct syntax_at_slice_list *names = context;
    if (!lex_is_name(l->text) && !syntax_role_spelling(l->text).some) {
        PUSH(errors,
             forma_diagnostic_new(TEXT("forma-syntax"), format("`{}`: an export is a token's name", l->text),
                                  l->line, l->col));
        return false;
    }
    PUSH(names, {l->text, l->line, l->col});
    return true;
}

static void keep_comment(void *context, uint32_t line, struct slice comment) {
    struct design *design = context;
    u32_slice_map_put(&design->comments, line, comment);
}

// syntax.rs:125-260
bool syntax_parse(struct slice src, struct design *out, struct forma_diagnostic_list *error) {
    struct design design = {};
    struct lex_line_list_forma_diagnostic_list_pair lexed =
        lex_lines_with_comments(src, keep_comment, &design);
    struct forma_diagnostic_list errors = lexed.second;
    struct lex_line_list rest = lexed.first;
    if (rest.count && rest.at[0].indent == 0 && slice_starts(rest.at[0].text, TEXT("forma "))) {
        const struct lex_line *l = &rest.at[0];
        struct slice name = slice_trim(slice_from(l->text, sizeof "forma " - 1));
        if (lex_is_ident(name)) {
            design.name = name;
        } else {
            PUSH(&errors, forma_diagnostic_new(TEXT("forma-header"),
                                               format("`forma {}`: the design's name is an identifier", name),
                                               l->line, l->col));
        }
        rest = SUBLIST(rest, 1, rest.count);
    } else {
        uint32_t line = 1, col = 1;
        if (rest.count) {
            line = rest.at[0].line;
            col = rest.at[0].col;
        }
        PUSH(&errors,
             forma_diagnostic_new(TEXT("forma-header"), TEXT("a design starts `forma <name>`"), line, col));
        *error = errors;
        return false;
    }
    uint8_t seen = 0;
    while (rest.count) {
        const struct lex_line *head = &rest.at[0];
        struct lex_line_list tail = SUBLIST(rest, 1, rest.count);
        uint32_t end = tail.count;
        for (uint32_t i = 0; i < tail.count; i++) {
            if (tail.at[i].indent == 0) {
                end = i;
                break;
            }
        }
        struct lex_line_list body = SUBLIST(tail, 0, end);
        rest = SUBLIST(tail, end, tail.count);
        if (head->indent != 0) {
            PUSH(&errors, forma_diagnostic_new(TEXT("forma-indent"),
                                               TEXT("a block's lines are indented under its name"),
                                               head->line, head->col));
            continue;
        }
        struct slice word = slice_split(head->text, TEXT(" ")).at[0];
        uint8_t bit = block_bit(word);
        if (bit) {
            if (!slice_equal(head->text, word)) {
                PUSH(&errors,
                     forma_diagnostic_new(TEXT("forma-block"), format("`{}` stands alone on its line", word),
                                          head->line, head->col));
                continue;
            }
            if (seen & bit) {
                PUSH(&errors,
                     forma_diagnostic_new(TEXT("forma-block"),
                                          format("a second `{}` block: a design has one of each", word),
                                          head->line, head->col));
                continue;
            }
            seen |= bit;
        }
        if (slice_is(word, "axes")) {
            syntax_entries(body, &errors, parse_axis_entry, &design);
        } else if (slice_is(word, "dials")) {
            syntax_entries(body, &errors, parse_dial_entry, &design);
        } else if (slice_is(word, "theme")) {
            syntax_tokens(body, &design.tokens, &errors, false);
        } else if (slice_is(word, "params")) {
            syntax_tokens(body, &design.params, &errors, true);
        } else if (slice_is(word, "exports")) {
            struct syntax_at_slice_list names = {};
            syntax_entries(body, &errors, parse_export, &names);
            design.exports = (struct syntax_at_slice_list_option){true, names};
        } else if (slice_is(word, "icons")) {
            syntax_tokens(body, &design.icons, &errors, false);
        } else if (slice_is(word, "component")) {
            struct component_component_option c = component_block(head, body, design.components, &errors);
            if (c.some)
                PUSH(&design.components, c.value);
        } else {
            PUSH(&errors, forma_diagnostic_new(TEXT("forma-block"),
                                               format("`{}`: a block is `axes`, `dials`, `theme`, `icons`, "
                                                      "`exports`, `params` or `component`",
                                                      head->text),
                                               head->line, head->col));
        }
    }
    if (errors.count == 0) {
        *out = design;
        return true;
    }
    SORT(&errors, by_line_col);
    *error = errors;
    return false;
}

// syntax.rs:287-301
bool syntax_param_name(struct slice name) {
    struct slice file, rest;
    bool has_file = slice_rsplit_once(name, TEXT("#"), &file, &rest);
    if (!has_file)
        rest = name;
    struct slice left, right;
    bool short_name =
        slice_split_once(rest, TEXT("."), &left, &right) && lex_is_ident(left) && lex_is_ident(right);
    if (!short_name)
        return false;
    if (!has_file)
        return true;
    if (!file.length)
        return false;
    for (uint32_t i = 0; i < file.length; i++) {
        uint8_t c = file.at[i];
        if (!is_ascii_alphanumeric(c) && !(c == '.' || c == '/' || c == '-' || c == '_' || c == '@'))
            return false;
    }
    return true;
}

// syntax.rs:305-307
struct slice_option syntax_role_spelling(struct slice name) {
    struct slice rest;
    if (!slice_strip_prefix(name, TEXT("-exact-"), &rest) || !lex_is_ident(rest))
        return (struct slice_option){};
    return (struct slice_option){true, rest};
}

// syntax.rs:310-330
void syntax_entries(struct lex_line_list body, struct forma_diagnostic_list *errors,
                    bool (*each)(void *context, const struct lex_line *, struct forma_diagnostic_list *),
                    void *context) {
    if (!body.count)
        return;
    size_t indent = body.at[0].indent;
    EACH (l, body) {
        if (l->indent != indent) {
            PUSH(errors, forma_diagnostic_new(TEXT("forma-indent"),
                                              TEXT("this block's lines share one indent"), l->line, l->col));
            continue;
        }
        each(context, l, errors);
    }
}

// syntax.rs:332-334
struct forma_diagnostic syntax(const struct lex_line *l, struct slice message) {
    return forma_diagnostic_new(TEXT("forma-syntax"), message, l->line, l->col);
}

// syntax.rs:337-345
struct syntax_at_slice syntax_value_at(const struct lex_line *l, size_t at) {
    struct slice text = slice_from(l->text, (uint32_t)at);
    struct slice trimmed = slice_trim_start(text);
    return (struct syntax_at_slice){slice_trim_end(trimmed), l->line,
                                    l->col + (uint32_t)(at + text.length - trimmed.length)};
}

// syntax.rs:347-392
struct forma_syntax_axis_option syntax_axis(const struct lex_line *l, struct forma_diagnostic_list *errors) {
    struct slice name, rest;
    if (!slice_split_once(l->text, TEXT("="), &name, &rest)) {
        PUSH(errors, syntax(l, TEXT("an axis is `name = value | value …`")));
        return (struct forma_syntax_axis_option){};
    }
    name = slice_trim(name);
    // The clause follows the values: an `under` with no `|` after it (a
    // value may be called `under`).
    struct slice values = rest;
    bool under_dark = false;
    struct slice before, under;
    if (slice_rsplit_once(rest, TEXT(" under "), &before, &under) && slice_trim(under).length
        && !slice_contains(under, TEXT("|"))) {
        struct slice scheme, mode;
        bool dark = slice_split_once(under, TEXT("="), &scheme, &mode)
                    && slice_is(slice_trim(scheme), "scheme") && slice_is(slice_trim(mode), "dark");
        if (!dark) {
            PUSH(errors,
                 syntax(l, format("`under {}`: an axis may be `under scheme=dark` only", slice_trim(under))));
            return (struct forma_syntax_axis_option){};
        }
        values = before;
        under_dark = true;
    }
    struct slice_list pieces = slice_split(values, TEXT("|")), trimmed = {};
    EACH (v, pieces)
        PUSH(&trimmed, slice_trim(*v));
    bool identifiers = lex_is_ident(name);
    EACH (v, trimmed)
        identifiers = identifiers && lex_is_ident(*v);
    if (!identifiers) {
        PUSH(errors, syntax(l, TEXT("an axis and its values are identifiers")));
        return (struct forma_syntax_axis_option){};
    }
    return (struct forma_syntax_axis_option){
        true, {.name = {name, l->line, l->col}, .values = trimmed, .under_dark = under_dark}};
}

// Removes the metadata entries named `word` and says whether there was one.
static bool take_bare_word(struct slice_slice_pair_list *meta, struct slice word) {
    uint32_t written = meta->count;
    RETAIN(pair, meta, !slice_equal(pair->first, word));
    return meta->count < written;
}

// syntax.rs:394-420
struct dial_option syntax_dial(const struct lex_line *l, struct forma_diagnostic_list *errors) {
    struct slice shape = TEXT("a dial is `name: color|length|number = value [in low..high] [meta=…]`");
    struct forma_component_param_option parsed = syntax_ranged(l, errors, shape, TEXT("dial"));
    if (!parsed.some)
        return (struct dial_option){};
    struct forma_component_param p = parsed.value;
    bool runtime = take_bare_word(&p.meta, DIAL_WORDS.at[0]);
    bool persist = take_bare_word(&p.meta, DIAL_WORDS.at[1]);
    enum dial_kind kind;
    if (slice_is(p.kind, "color")) {
        kind = DIAL_KIND_COLOR;
    } else if (slice_is(p.kind, "length")) {
        kind = DIAL_KIND_LENGTH;
    } else if (slice_is(p.kind, "number")) {
        kind = DIAL_KIND_NUMBER;
    } else {
        PUSH(errors, syntax(l, format("`{}`: {}", p.kind, shape)));
        return (struct dial_option){};
    }
    return (struct dial_option){true,
                                {.name = p.name,
                                 .kind = kind,
                                 .value = p.value,
                                 .range = p.range,
                                 .meta = p.meta,
                                 .runtime = runtime,
                                 .persist = persist}};
}
