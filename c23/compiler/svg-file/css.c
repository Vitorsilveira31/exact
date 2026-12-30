// host/svg-file/src/css.rs
#include "svg-file.h"

enum : size_t { MAX_STYLE_RULES = 10000 };
enum : size_t { MAX_STYLE_DECLARATIONS = 50000 };
enum : size_t { MAX_SELECTOR_CLASSES = 64 };
enum : size_t { MAX_STYLE_NESTING = 64 };

static void css_sheet_index_rule(struct css_sheet *self, const struct css_selector *selector, size_t index);
static void css_push_dropped(struct slice_list *dropped, struct slice text);
static bool css_parse_declarations(struct slice text, size_t *count, size_t most,
                                   struct slice_slice_pair_list *out, enum css_limit *error);

// css.rs:42-49
struct bounds bounds_default(void) {
    return (struct bounds){MAX_STYLE_BYTES, MAX_STYLE_RULES, MAX_STYLE_DECLARATIONS, MAX_STYLE_NESTING};
}

// css.rs:64-81
void css_limit_put(struct builder *b, enum css_limit self) {
    switch (self) {
    case CSS_LIMIT_BYTES:
        put_format(b, "stylesheets exceed {} bytes", MAX_STYLE_BYTES);
        break;
    case CSS_LIMIT_RULES:
        put_format(b, "more than {} stylesheet rules", MAX_STYLE_RULES);
        break;
    case CSS_LIMIT_DECLARATIONS:
        put_format(b, "more than {} stylesheet declarations", MAX_STYLE_DECLARATIONS);
        break;
    case CSS_LIMIT_WORK:
        put_format(b, "stylesheet matching exceeds {} steps", MAX_STYLE_WORK);
        break;
    case CSS_LIMIT_NESTING:
        put_format(b, "stylesheet blocks nest deeper than {}", MAX_STYLE_NESTING);
        break;
    case CSS_LIMIT_APPLIED:
        put_format(b, "stylesheet values applied to elements exceed {} bytes", MAX_STYLE_APPLIED_BYTES);
        break;
    }
}

// css.rs:91-97
struct class_lookup class_lookup_new(struct slice_list classes) {
    struct class_lookup out = {};
    if (classes.count <= 16) {
        out.kind = CLASS_LOOKUP_SLICE;
        out.slice = classes;
    } else {
        out.kind = CLASS_LOOKUP_SET;
        EACH (c, classes)
            slice_set_add(&out.set, *c);
    }
    return out;
}

// css.rs:99-104
bool class_lookup_contains(const struct class_lookup *self, struct slice class) {
    if (self->kind == CLASS_LOOKUP_SLICE)
        return slice_list_has(self->slice, class);
    return slice_set_has(self->set, class);
}

// css.rs:117-123
struct size_size_size_triple css_selector_specificity(const struct css_selector *self) {
    return (struct size_size_size_triple){self->id.some, self->classes.count, self->tag.some};
}

// css.rs:125-129
bool css_selector_matches(const struct css_selector *self, struct slice tag, struct slice_option id,
                          const struct class_lookup *classes) {
    if (self->tag.some && !slice_equal(self->tag.value, tag))
        return false;
    if (self->id.some && !(id.some && slice_equal(self->id.value, id.value)))
        return false;
    EACH (c, self->classes)
        if (!class_lookup_contains(classes, *c))
            return false;
    return true;
}

// Characters that end a selector's text: a combinator, a pseudo-class, an attribute test or a
// universal selector, and the brackets of a pseudo-class's argument.
static bool css_selector_refused(uint32_t c) {
    return is_whitespace(c) || c == '>' || c == '+' || c == '~' || c == ':' || c == '[' || c == '*'
           || c == '(' || c == ')';
}

// css.rs:133-182
struct css_selector_option css_selector_parse(struct slice text) {
    text = slice_trim(text);
    if (!text.length)
        return (struct css_selector_option){};
    for (uint32_t i = 0; i < text.length;) {
        if (css_selector_refused(next_code_point(text, &i)))
            return (struct css_selector_option){};
    }
    struct css_selector out = {};
    struct slice rest = text;
    while (rest.length) {
        char kind = 't';
        struct slice body = rest;
        if (rest.at[0] == '.' || rest.at[0] == '#') {
            kind = rest.at[0];
            body = slice_from(rest, 1);
        }
        uint32_t end = 0;
        while (end < body.length && body.at[end] != '.' && body.at[end] != '#')
            end++;
        struct slice name = slice_to(body, end);
        if (!name.length)
            return (struct css_selector_option){};
        for (uint32_t i = 0; i < name.length;) {
            uint32_t c = next_code_point(name, &i);
            if (!is_alphanumeric(c) && c != '-' && c != '_')
                return (struct css_selector_option){};
        }
        switch (kind) {
        case '.':
            if (out.classes.count >= MAX_SELECTOR_CLASSES)
                return (struct css_selector_option){};
            PUSH(&out.classes, name);
            break;
        case '#':
            if (out.id.some)
                return (struct css_selector_option){};
            out.id = (struct slice_option){true, name};
            break;
        default:
            if (out.tag.some)
                return (struct css_selector_option){};
            out.tag = (struct slice_option){true, name};
            break;
        }
        rest = slice_from(body, end);
    }
    return (struct css_selector_option){true, out};
}

// css.rs:213-221
size_t css_sheet_intern(struct css_sheet *self, struct slice name) {
    size_t *known = slice_size_map_get(self->name_ids, name);
    if (known)
        return *known;
    size_t id = self->names.count;
    PUSH(&self->names, name);
    slice_size_map_put(&self->name_ids, name, id);
    return id;
}

// css.rs:230-307
bool css_sheet_parse(struct css_sheet *self, struct slice text, struct slice_list *dropped,
                     enum css_limit *error) {
    self->bytes = text.length > SIZE_MAX - self->bytes ? SIZE_MAX : self->bytes + text.length;
    if (self->bytes > self->bounds.bytes) {
        *error = CSS_LIMIT_BYTES;
        return false;
    }
    struct slice clean = css_strip_comments(text);
    struct slice rest = clean;
    for (;;) {
        rest = slice_trim_start(rest);
        // An at-rule with no block (`@import url(x);`, `@charset`) ends at the first `;` before any
        // `{`; scanning for both at once stays O(N).
        uint32_t open = 0;
        if (slice_starts(rest, TEXT("@"))) {
            while (open < rest.length && rest.at[open] != ';' && rest.at[open] != '{')
                open++;
            if (open == rest.length)
                break;
            if (rest.at[open] == ';') {
                css_push_dropped(dropped, slice_trim(slice_to(rest, open)));
                rest = slice_from(rest, open + 1);
                continue;
            }
        } else {
            open = slice_find(rest, TEXT("{"), 0);
            if (open == NONE)
                break;
        }
        struct slice selectors = slice_trim(slice_to(rest, open));
        // An at-rule's block can hold blocks of its own (`@media`, `@keyframes`): it ends at the `}`
        // that closes its `{`.
        struct size_option close = {};
        if (slice_starts(selectors, TEXT("@"))) {
            if (!css_block_end(slice_from(rest, open), self->bounds.nesting, &close, error))
                return false;
        } else {
            uint32_t at = slice_find(slice_from(rest, open), TEXT("}"), 0);
            if (at != NONE)
                close = (struct size_option){true, at};
        }
        if (!close.some)
            break;
        uint32_t end = open + (uint32_t)close.value;
        struct slice body = slice_range(rest, open + 1, end);
        rest = slice_from(rest, end + 1);
        // An at-rule (`@import`, `@font-face`, `@media`) is not read: an import is an external
        // reference, and the rest has no place in a picture.
        if (slice_starts(selectors, TEXT("@"))) {
            css_push_dropped(dropped, selectors);
            continue;
        }
        struct css_rule_list parsed = {};
        EACH (part, slice_split(selectors, TEXT(","))) {
            struct css_selector_option selector = css_selector_parse(*part);
            if (selector.some) {
                if (self->rules.count + parsed.count >= self->bounds.rules) {
                    *error = CSS_LIMIT_RULES;
                    return false;
                }
                PUSH(&parsed, ((struct css_rule){.selector = selector.value, .order = self->next_order}));
            } else {
                css_push_dropped(dropped, slice_trim(*part));
            }
            self->next_order++;
        }
        if (!parsed.count)
            continue;
        struct slice_slice_pair_list raw = {};
        if (!css_parse_declarations(body, &self->declarations, self->bounds.declarations, &raw, error))
            return false;
        struct size_slice_pair_list decls = {};
        EACH (pair, raw) {
            size_t id = css_sheet_intern(self, pair->first);
            PUSH(&decls, ((struct size_slice_pair){id, pair->second}));
        }
        size_t block = self->blocks.count;
        PUSH(&self->blocks, decls);
        EACH (rule, parsed) {
            rule->block = block;
            css_sheet_index_rule(self, &rule->selector, self->rules.count);
            PUSH(&self->rules, *rule);
        }
    }
    return true;
}

// css.rs:309-317
static void css_sheet_index_rule(struct css_sheet *self, const struct css_selector *selector, size_t index) {
    if (selector->id.some)
        PUSH(slice_size_list_map_entry(&self->by_id, selector->id.value, NULL), index);
    else if (selector->classes.count)
        PUSH(slice_size_list_map_entry(&self->by_class, selector->classes.at[0], NULL), index);
    else if (selector->tag.some)
        PUSH(slice_size_list_map_entry(&self->by_tag, selector->tag.value, NULL), index);
}

// Visits the rules of one bucket: each candidate costs its check, and the matching ones go to
// `hits`.
static bool css_visit(const struct css_sheet *self, const struct size_list *indices, struct slice tag,
                      struct slice_option id, const struct class_lookup *lookup, struct css_rule_list *hits,
                      size_t *budget, enum css_limit *error) {
    for (uint32_t k = 0; k < indices->count; k++) {
        const struct css_rule *rule = &self->rules.at[indices->at[k]];
        if (!css_charge(budget, 1 + rule->selector.classes.count, error))
            return false;
        if (css_selector_matches(&rule->selector, tag, id, lookup))
            PUSH(hits, *rule);
    }
    return true;
}

static int css_compare_size(size_t a, size_t b) {
    return (a > b) - (a < b);
}

// Cascade order: specificity, then document order.
static int css_hit_order(void *context, const void *a, const void *b) {
    (void)context;
    const struct css_rule *x = a, *y = b;
    struct size_size_size_triple sx = css_selector_specificity(&x->selector);
    struct size_size_size_triple sy = css_selector_specificity(&y->selector);
    int c = css_compare_size(sx.first, sy.first);
    if (!c)
        c = css_compare_size(sx.second, sy.second);
    if (!c)
        c = css_compare_size(sx.third, sy.third);
    if (!c)
        c = css_compare_size(x->order, y->order);
    return c;
}

// css.rs:322-384
bool css_sheet_matching(const struct css_sheet *self, struct slice tag, struct slice_option id,
                        struct slice_list classes, size_t *budget, struct size_slice_pair_list *out,
                        enum css_limit *error) {
    *out = (struct size_slice_pair_list){};
    if (!self->rules.count)
        return true;
    struct class_lookup lookup = class_lookup_new(classes);
    struct css_rule_list hits = {};
    const struct size_list *indices = slice_size_list_map_get(self->by_tag, tag);
    if (indices && !css_visit(self, indices, tag, id, &lookup, &hits, budget, error))
        return false;
    if (id.some) {
        indices = slice_size_list_map_get(self->by_id, id.value);
        if (indices && !css_visit(self, indices, tag, id, &lookup, &hits, budget, error))
            return false;
    }
    // A class named twice is visited once, at its first place.
    struct slice_set seen = {};
    EACH (c, classes) {
        if (!slice_set_add(&seen, *c))
            continue;
        indices = slice_size_list_map_get(self->by_class, *c);
        if (indices && !css_visit(self, indices, tag, id, &lookup, &hits, budget, error))
            return false;
    }
    SORT_WITH(&hits, css_hit_order, NULL);
    for (uint32_t i = 0; i < hits.count; i++) {
        if (!css_charge(budget, self->blocks.at[hits.at[i].block].count, error))
            return false;
    }
    for (uint32_t i = 0; i < hits.count; i++)
        EXTEND(out, self->blocks.at[hits.at[i].block]);
    return true;
}

// css.rs:390-403
struct slice_slice_pair_list css_sheet_winners(const struct css_sheet *self,
                                               struct size_slice_pair_list decls) {
    struct size_size_map at = {};
    struct slice_slice_pair_list out = {};
    EACH (d, decls) {
        size_t *i = size_size_map_get(at, d->first);
        if (i) {
            out.at[*i].second = d->second;
        } else {
            size_size_map_put(&at, d->first, out.count);
            PUSH(&out, ((struct slice_slice_pair){self->names.at[d->first], d->second}));
        }
    }
    return out;
}

// css.rs:406-410
static void css_push_dropped(struct slice_list *dropped, struct slice text) {
    if (dropped->count < CSS_MAX_WARNINGS)
        PUSH(dropped, text);
}

// css.rs:412-418
bool css_charge(size_t *budget, size_t cost, enum css_limit *error) {
    if (*budget < cost) {
        *error = CSS_LIMIT_WORK;
        return false;
    }
    *budget -= cost;
    return true;
}

static bool css_is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

// css.rs:446-456
struct slice css_unmarked(struct slice value) {
    value = slice_trim(value);
    const uint32_t important = 9; // "important".len()
    if (value.length < important)
        return value;
    uint32_t at = value.length - important;
    // Not a character boundary: the word cannot be `important`.
    if (((unsigned char)value.at[at] & 0xC0) == 0x80)
        return value;
    if (!slice_equal_ignore_case(slice_from(value, at), TEXT("important")))
        return value;
    uint32_t end = at;
    while (end && css_is_space(value.at[end - 1]))
        end--;
    if (!end || value.at[end - 1] != '!')
        return value;
    struct slice kept = slice_to(value, end - 1);
    uint32_t slashes = 0;
    while (slashes < kept.length && kept.at[kept.length - 1 - slashes] == '\\')
        slashes++;
    if (slashes % 2)
        return value;
    return slice_trim(kept);
}

// One `name: value` declaration as a pair: false without a colon, or with an empty name or value.
static bool css_declaration_pair(struct slice text, struct slice_slice_pair *out) {
    struct slice name, value;
    if (!slice_split_once(text, TEXT(":"), &name, &value))
        return false;
    name = slice_ascii_lower(slice_trim(name));
    value = css_unmarked(value);
    if (!name.length || !value.length)
        return false;
    *out = (struct slice_slice_pair){name, value};
    return true;
}

// css.rs:420-441
static bool css_parse_declarations(struct slice text, size_t *count, size_t most,
                                   struct slice_slice_pair_list *out, enum css_limit *error) {
    *out = (struct slice_slice_pair_list){};
    EACH (d, slice_split(text, TEXT(";"))) {
        struct slice_slice_pair pair;
        if (!css_declaration_pair(*d, &pair))
            continue;
        if (*count >= most) {
            *error = CSS_LIMIT_DECLARATIONS;
            return false;
        }
        (*count)++;
        PUSH(out, pair);
    }
    return true;
}

// css.rs:461-474
struct slice_slice_pair_list css_declarations(struct slice text) {
    struct slice_slice_pair_list out = {};
    EACH (d, slice_split(text, TEXT(";"))) {
        struct slice_slice_pair pair;
        if (css_declaration_pair(*d, &pair))
            PUSH(&out, pair);
    }
    return out;
}

// css.rs:477-484
bool css_charge_applied(struct slice_slice_pair_list winners, size_t *budget, enum css_limit *error) {
    size_t bytes = 0;
    EACH (w, winners)
        bytes += (size_t)w->first.length + w->second.length;
    if (*budget < bytes) {
        *error = CSS_LIMIT_APPLIED;
        return false;
    }
    *budget -= bytes;
    return true;
}

// css.rs:486-505
struct slice css_strip_comments(struct slice text) {
    uint32_t first = slice_find(text, TEXT("/*"), 0);
    if (first == NONE)
        return text;
    struct builder out = {};
    put(&out, slice_to(text, first));
    uint32_t close = slice_find(text, TEXT("*/"), first + 2);
    if (close == NONE)
        return built(&out);
    struct slice rest = slice_from(text, close + 2);
    uint32_t open;
    while ((open = slice_find(rest, TEXT("/*"), 0)) != NONE) {
        put(&out, slice_to(rest, open));
        uint32_t end = slice_find(rest, TEXT("*/"), open + 2);
        if (end == NONE)
            return built(&out);
        rest = slice_from(rest, end + 2);
    }
    put(&out, rest);
    return built(&out);
}

// css.rs:510-530
bool css_block_end(struct slice text, size_t nesting, struct size_option *out, enum css_limit *error) {
    size_t depth = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] == '{') {
            if (++depth > nesting) {
                *error = CSS_LIMIT_NESTING;
                return false;
            }
        } else if (text.at[i] == '}') {
            depth--;
            if (depth == 0) {
                *out = (struct size_option){true, i};
                return true;
            }
        }
    }
    *out = (struct size_option){};
    return true;
}
