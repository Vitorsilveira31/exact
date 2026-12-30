// contract/syntax/src/scope/motion.rs
#include "../syntax.h"

static const enum parse_role MOTION_ROLES_1[] = {
    PARSE_ROLE_TIME, PARSE_ROLE_EASING, PARSE_ROLE_COUNT, PARSE_ROLE_DIRECTION,
    PARSE_ROLE_FILL, PARSE_ROLE_PLAY,   PARSE_ROLE_NAME,
};
const struct parse_role_list MOTION_ROLES = {(void *)MOTION_ROLES_1, 7, 0};

static bool rewriter_keyframes_in(const struct rewriter *self, struct motion_part_list *parts, bool shorthand,
                                  struct syntax_span span, struct syntax_error *error);

// Whether `text` is one quoted name: the same quote at both ends.
static bool is_quoted(struct slice text) {
    if (text.length < 2)
        return false;
    char first = text.at[0];
    return (first == '"' || first == '\'') && text.at[text.length - 1] == first;
}

// Whether `text` holds the character `c`.
static bool has_char(struct slice text, uint32_t c) {
    for (uint32_t i = 0; i < text.length;)
        if (next_code_point(text, &i) == c)
            return true;
    return false;
}

// Whether every character of `text` is `c`, which the empty text is.
static bool all_char(struct slice text, uint32_t c) {
    for (uint32_t i = 0; i < text.length;)
        if (next_code_point(text, &i) != c)
            return false;
    return true;
}

// The role that a computed part's own text settles: a quoted one is a name, a function's
// (`steps(${n}, …)`, in any case) an easing. Any other may be any kind of value.
static struct parse_role_option known_role(struct slice text) {
    if (is_quoted(text))
        return (struct parse_role_option){true, PARSE_ROLE_NAME};
    if (slice_contains(text, TEXT("(")) && parse_is_easing(text))
        return (struct parse_role_option){true, PARSE_ROLE_EASING};
    return (struct parse_role_option){};
}

// The slot states of a `HashSet<Slots>`, sorted.
static int by_parse_slots(const void *a, const void *b) {
    return parse_slots_compare(a, b);
}
SET(parse_slots_set, struct parse_slots, by_parse_slots);

// A slot state that a literal part leaves, with whether the part was the name.
struct slots_named {
    struct parse_slots slots;
    bool named;
};
LIST(slots_named_list, struct slots_named);

// The slots after `token` from `state`, each with whether it was the name: one for a literal, one
// per kind for an unknown computed part.
static struct slots_named_list literal_step(struct parse_slots state, struct slice token, uint32_t hole) {
    struct slots_named_list out = {};
    if (!has_char(token, hole)) {
        struct parse_slots next = state;
        struct parse_role_option role = parse_slots_take(&next, token);
        if (role.some)
            PUSH(&out, {next, role.value == PARSE_ROLE_NAME});
        return out;
    }
    struct parse_role_option known = known_role(token);
    if (known.some) {
        struct parse_slots next = state;
        if (parse_slots_fill(&next, known.value))
            PUSH(&out, {next, known.value == PARSE_ROLE_NAME});
        return out;
    }
    // Empty: the value adds no part (only a value alone can be).
    if (all_char(token, hole))
        PUSH(&out, {state, false});
    // A comma in the value ends this animation and begins the next (`spin 1s ${sep} pulse 1s`); what
    // it adds on either side is read as more of this kind of guess, so here it is a fresh animation's
    // slots. What follows the comma in the same value fills the next animation's slots.
    PUSH(&out, {(struct parse_slots){}, false});
    EACH (role, MOTION_ROLES) {
        struct parse_slots next = {};
        if (parse_slots_fill(&next, *role))
            PUSH(&out, {next, *role == PARSE_ROLE_NAME});
    }
    EACH (role, MOTION_ROLES) {
        struct parse_slots next = state;
        if (parse_slots_fill(&next, *role))
            PUSH(&out, {next, *role == PARSE_ROLE_NAME});
    }
    return out;
}

// motion.rs:30-136
struct bool_bool_pair_list motion_literal_roles(struct slice_list tokens, uint32_t hole) {
    uint32_t n = tokens.count;
    struct parse_slots_set *forward = allocate(sizeof *forward * (n + 1));
    parse_slots_set_add(&forward[0], (struct parse_slots){});
    for (uint32_t i = 0; i < n; i++) {
        struct parse_slots_set next = {};
        EACH (state, forward[i]) {
            struct slots_named_list steps = literal_step(*state, tokens.at[i], hole);
            EACH (step, steps)
                parse_slots_set_add(&next, step->slots);
        }
        forward[i + 1] = next;
    }
    // Any slots at the end read: an animation with no name is dropped by `motion`, not refused.
    struct parse_slots_set *alive = allocate(sizeof *alive * (n + 1));
    alive[n] = forward[n];
    for (uint32_t i = n; i-- > 0;) {
        struct parse_slots_set keep = {};
        EACH (state, forward[i]) {
            struct slots_named_list steps = literal_step(*state, tokens.at[i], hole);
            bool reads = false;
            EACH (step, steps)
                reads |= parse_slots_set_has(alive[i + 1], step->slots);
            if (reads)
                parse_slots_set_add(&keep, *state);
        }
        alive[i] = keep;
    }
    struct bool_bool_pair_list roles = {};
    for (uint32_t i = 0; i < n; i++) {
        struct bool_bool_pair role = {};
        EACH (state, alive[i]) {
            struct slots_named_list steps = literal_step(*state, tokens.at[i], hole);
            EACH (step, steps) {
                if (!parse_slots_set_has(alive[i + 1], step->slots))
                    continue;
                if (step->named)
                    role.first = true;
                else
                    role.second = true;
            }
        }
        PUSH(&roles, role);
    }
    return roles;
}

// motion.rs:145-173
bool rewriter_animation(struct rewriter *self, struct expr *value, bool shorthand,
                        struct syntax_error *error) {
    switch (value->kind) {
    case EXPR_STR: {
        struct motion_part part = {.kind = MOTION_PART_TEXT, .text = &value->str.text};
        struct motion_part_list parts = {&part, 1, 0};
        return rewriter_keyframes_in(self, &parts, shorthand, value->str.span, error);
    }
    case EXPR_TEMPLATE: {
        struct motion_part_list parts = {};
        EACH (part, value->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                PUSH(&parts, {MOTION_PART_TEXT, .text = &part->text});
            else
                PUSH(&parts, {MOTION_PART_COMPUTED});
        }
        return rewriter_keyframes_in(self, &parts, shorthand, value->template.span, error);
    }
    case EXPR_TERNARY:
        if (!rewriter_animation(self, value->ternary.yes, shorthand, error))
            return false;
        return rewriter_animation(self, value->ternary.no, shorthand, error);
    case EXPR_MATCH:
        if (!rewriter_animation(self, value->match.some, shorthand, error))
            return false;
        return rewriter_animation(self, value->match.none, shorthand, error);
    default:
        return true;
    }
}

// motion.rs:178-278
// Resolve and rename the keyframes names in a literal's text parts, using the motion parser's
// rules for commas, CSS whitespace and keywords. A keyword can be the name when its slot is
// already full.
static bool rewriter_keyframes_in(const struct rewriter *self, struct motion_part_list *parts, bool shorthand,
                                  struct syntax_span span, struct syntax_error *error) {
    const uint32_t hole = 1;
    struct builder joined = {};
    EACH (part, *parts) {
        if (part->kind == MOTION_PART_TEXT)
            put(&joined, *part->text);
        else
            put_byte(&joined, (char)hole);
    }
    struct slice combined = built(&joined);
    struct slice_slice_pair_list edits = {};
    struct slice_list decls = word_split_top_level(combined, ',');
    EACH (decl, decls) {
        // A computed part's slot is known when its text says it (`steps(${n}, …)`, `${d}ms`); otherwise
        // it may be any. A literal is renamed when it is the name in every reading `motion` would accept,
        // left when it is the name in none, and where it is the name in some only and also renamed
        // keyframes, the compile is refused (LLP 1091 §20).
        struct slice_list tokens = word_split_top_level(slice_trim(*decl), ' ');
        RETAIN(token, &tokens, token->length > 0);
        struct slice_list names = {};
        if (shorthand) {
            // A computed comma may make more than one animation here, each with its name: every literal
            // that is always a name.
            struct bool_bool_pair_list roles = motion_literal_roles(tokens, hole);
            for (uint32_t i = 0; i < tokens.count; i++) {
                struct slice token = tokens.at[i];
                struct bool_bool_pair role = roles.at[i];
                if (!role.first || has_char(token, hole))
                    continue;
                if (!role.second) {
                    PUSH(&names, token);
                    continue;
                }
                struct slice bare = slice_trim_of(token, TEXT("\"'"));
                struct slice_option keyframes =
                    syntax_scope_scope_get(self->scope, SCOPE_KIND_KEYFRAMES, bare);
                if (keyframes.some && !slice_equal(keyframes.value, bare)) {
                    *error = (struct syntax_error){
                        TEXT("contract-animation-ambiguous"),
                        format("`{}` beside a computed value is the animation's name or a keyword depending "
                               "on the "
                               "value when it runs, and `{}` here is keyframes another file's `{}` renamed; "
                               "quote the "
                               "name (`'{}'`) or name the keyframes otherwise",
                               token, token, token, bare),
                        span,
                    };
                    return false;
                }
            }
        } else {
            // In `animation-name` each item is one name; a computed comma may separate literals, so every
            // literal is a name.
            EACH (token, tokens)
                if (!has_char(*token, hole))
                    PUSH(&names, *token);
        }
        EACH (token, names) {
            bool quoted = is_quoted(*token);
            struct slice name = quoted ? slice_range(*token, 1, token->length - 1) : *token;
            // `none` is no name, in any case unquoted (`motion` drops it).
            if (slice_is(name, "none") || (!quoted && slice_equal_ignore_case(name, TEXT("none"))))
                continue;
            struct slice_option to = {};
            if (!syntax_scope_scope_resolve(self->scope, SCOPE_KIND_KEYFRAMES, name, span, &to, error))
                return false;
            if (to.some && !slice_equal(to.value, name))
                PUSH(&edits, {name, to.value});
        }
    }
    if (!edits.count)
        return true;
    // The names are disjoint and in text order, so the text is rebuilt by copying what lies between them.
    struct builder out = {};
    uint32_t done = 0;
    EACH (edit, edits) {
        uint32_t start = (uint32_t)(edit->first.at - combined.at);
        put(&out, slice_range(combined, done, start));
        put(&out, edit->second);
        done = start + edit->first.length;
    }
    put(&out, slice_from(combined, done));
    struct slice_list segments = slice_split(built(&out), TEXT("\x01"));
    // The text between the holes goes back into the parts, in order. A text part takes the segment
    // before it once, and a computed part moves on to the next one.
    struct slice_option segment = {true, segments.at[0]};
    uint32_t next = 1;
    EACH (part, *parts) {
        if (part->kind == MOTION_PART_TEXT) {
            if (segment.some) {
                if (!slice_equal(*part->text, segment.value))
                    *part->text = segment.value;
                segment = (struct slice_option){};
            }
        } else {
            segment = (struct slice_option){};
            if (next < segments.count)
                segment = (struct slice_option){true, segments.at[next++]};
        }
    }
    return true;
}

// motion.rs:282-330
bool rewriter_timeline(struct rewriter *self, struct expr *value, struct syntax_error *error) {
    switch (value->kind) {
    case EXPR_IDENT: {
        // A bare name is the clock pass's to rewrite; one another file declares and this file neither
        // names nor binds is recorded with the file's other missing names (§21).
        struct slice name = value->ident.name;
        if (!rewriter_local(self, name)
            && !syntax_scope_scope_get(self->scope, SCOPE_KIND_TIMELINE, name).some) {
            struct slice_option to = {};
            return syntax_scope_scope_resolve(self->scope, SCOPE_KIND_TIMELINE, name, value->ident.span, &to,
                                              error);
        }
        return true;
    }
    case EXPR_STR: {
        struct slice body = {};
        if (!slice_strip_prefix(slice_trim(value->str.text), TEXT("-exact-clock("), &body)
            || !slice_strip_suffix(body, TEXT(")"), &body))
            return true;
        struct slice name = slice_trim(body);
        struct slice_option to = {};
        if (!syntax_scope_scope_resolve(self->scope, SCOPE_KIND_TIMELINE, name, value->str.span, &to, error))
            return false;
        if (to.some && !slice_equal(to.value, name))
            value->str.text = format("-exact-clock({})", to.value);
        return true;
    }
    case EXPR_TERNARY:
        if (!rewriter_timeline(self, value->ternary.yes, error))
            return false;
        return rewriter_timeline(self, value->ternary.no, error);
    case EXPR_MATCH:
        if (!rewriter_timeline(self, value->match.some, error))
            return false;
        return rewriter_timeline(self, value->match.none, error);
    case EXPR_TEMPLATE: {
        // A template with no interpolation is a literal too.
        struct template_part_list *parts = &value->template.parts;
        if (parts->count == 1 && parts->at[0].kind == TEMPLATE_PART_TEXT) {
            struct template_part *part = &parts->at[0];
            struct expr literal = {.kind = EXPR_STR, .str = {part->text, value->template.span}};
            if (!rewriter_timeline(self, &literal, error))
                return false;
            part->text = literal.str.text;
        }
        return true;
    }
    default:
        return true;
    }
}
