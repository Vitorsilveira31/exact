// contract/lower/src/anatomy/slot.rs
#include "../lower.h"

static const struct slice SLOT_ROWS_1[] = {
    TEXT("display"),   TEXT("visibility"), TEXT("opacity"), TEXT("width"),     TEXT("height"),
    TEXT("max-width"), TEXT("max-height"), TEXT("scale"),   TEXT("font-size"), TEXT("line-height"),
};
const struct slice_list SLOT_ROWS = {(void *)SLOT_ROWS_1, 10, 0};
static const struct slice ATTRS_1[] = {TEXT("hidden"), TEXT("inert"), TEXT("aria-hidden"), TEXT("popover")};
const struct slice_list ATTRS = {(void *)ATTRS_1, 4, 0};
static const struct slice DISPLAYS_1[] = {
    TEXT("flex"), TEXT("inline-flex"), TEXT("block"),    TEXT("inline"),    TEXT("inline-block"),
    TEXT("grid"), TEXT("inline-grid"), TEXT("contents"), TEXT("flow-root"), TEXT("list-item"),
};
static const struct slice_list DISPLAYS = {(void *)DISPLAYS_1, 10, 0};
static const struct slice SLOT_KEYWORDS_1[] = {
    TEXT("auto"),        TEXT("none"),        TEXT("normal"),  TEXT("inherit"),
    TEXT("initial"),     TEXT("unset"),       TEXT("revert"),  TEXT("max-content"),
    TEXT("min-content"), TEXT("fit-content"), TEXT("stretch"), TEXT("full"),
};
const struct slice_list SLOT_KEYWORDS = {(void *)SLOT_KEYWORDS_1, 12, 0};
static const struct slice SLOT_CSS_WIDE_1[] = {TEXT("inherit"), TEXT("initial"), TEXT("unset"),
                                               TEXT("revert")};
static const struct slice_list SLOT_CSS_WIDE = {(void *)SLOT_CSS_WIDE_1, 4, 0};

struct slot_found {
    struct syntax_span span;
    struct ast_node_ref_list chain;
    struct slice_option why;
};
LIST(slot_found_list, struct slot_found);

struct slot_said {
    struct syntax_span span;
    struct slice why;
};
LIST(slot_said_list, struct slot_said);

static struct slice_list slot_deny_rows(struct slice tag, bool svg, const struct ast_attr *a);
static struct slice_lower_slot_row_list_pair_list_option slot_chain_rows(const struct ast_component *c,
                                                                         const struct ast_file *file,
                                                                         struct lower_error_list *out);

static struct slice_option slot_some(struct slice text) {
    return (struct slice_option){true, text};
}

static struct slice_option slot_or(struct slice_option why, struct slice reason) {
    return why.some ? why : slot_some(reason);
}

// The `denied` answer for a value no rule reads.
static struct slice_option slot_unread(struct slice row, struct slice v) {
    return slot_some(format("`{}: {}` is a value the check can't read", row, v));
}

// Whether `v` is one of `list`, ASCII case-insensitively.
static bool slot_has_fold(struct slice_list list, struct slice v) {
    EACH (x, list)
        if (slice_equal_ignore_case(v, *x))
            return true;
    return false;
}

static bool slot_has_space(struct slice v) {
    for (uint32_t i = 0; i < v.length;)
        if (is_whitespace(next_code_point(v, &i)))
            return true;
    return false;
}

// Digits from `*i` on, which move past them; whether there were any.
static bool slot_digits(struct slice t, uint32_t *i) {
    uint32_t start = *i;
    while (*i < t.length && is_ascii_digit(t.at[*i]))
        (*i)++;
    return *i > start;
}

static const struct style_decl *slot_style(const struct ast_file *file, struct slice name) {
    EACH_BACK (s, file->styles)
        if (slice_equal(s->name, name))
            return s;
    return nullptr;
}

static bool slot_kept(struct ast_attr_ref_list kept, const struct ast_attr *a) {
    EACH (k, kept)
        if (*k == a)
            return true;
    return false;
}

static bool slot_style_has(struct generated_style_id_list list, enum generated_style_id id) {
    EACH (x, list)
        if (*x == id)
            return true;
    return false;
}

static bool slot_said_has(struct slot_said_list said, struct syntax_span span, struct slice why) {
    EACH (s, said)
        if (syntax_span_equal(s->span, span) && slice_equal(s->why, why))
            return true;
    return false;
}

// Walks the view below `nodes`, pushing each `children` with its chain of elements (`path`) and
// the reason it is not unconditional (`why`, the first one met).
static void slot_walk(struct ast_node_list nodes, struct ast_node_ref_list *path, struct slice_option why,
                      struct slot_found_list *found) {
    EACH (n, nodes) {
        switch (n->kind) {
        case AST_NODE_CHILDREN:
            PUSH(found, ((struct slot_found){n->children.span, COPY(*path), why}));
            break;
        case AST_NODE_ELEMENT:
            PUSH(path, n);
            slot_walk(n->element.children, path, why, found);
            POP(path);
            break;
        case AST_NODE_USE:
            slot_walk(n->use.children, path,
                      slot_or(why, TEXT("passed into another component's slot (no forwarding in v1)")),
                      found);
            break;
        case AST_NODE_WHEN: {
            struct slice_option w = slot_or(why, TEXT("inside an `if`"));
            slot_walk(n->when.then, path, w, found);
            slot_walk(n->when.otherwise, path, w, found);
            break;
        }
        case AST_NODE_EACH: {
            struct slice place =
                ast_node_is_keyed_use(n) ? TEXT("inside a call with `key=`") : TEXT("inside a `for`");
            slot_walk(n->each.body, path, slot_or(why, place), found);
            break;
        }
        case AST_NODE_MATCH: {
            struct slice_option w = slot_or(why, TEXT("inside a `match`"));
            slot_walk(n->match.some.second, path, w, found);
            slot_walk(n->match.none, path, w, found);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            struct slice_option w = slot_or(why, TEXT("inside a `match`"));
            EACH (arm, n->match_arms.arms)
                slot_walk(arm->body, path, w, found);
            break;
        }
        case AST_NODE_LET:
            slot_walk(n->let.body, path, why, found);
            break;
        case AST_NODE_WITH_STYLE:
            slot_walk(n->with_style.body, path, why, found);
            break;
        case AST_NODE_SECTION:
            slot_walk(n->section.body, path, why, found);
            break;
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}

// slot.rs:72-116
struct f64_option slot_number(struct slice text) {
    struct slice t = slice_trim(text);
    uint32_t i = 0;
    if (i < t.length && (t.at[i] == '+' || t.at[i] == '-'))
        i++;
    bool whole = slot_digits(t, &i);
    bool frac = false;
    if (i < t.length && t.at[i] == '.') {
        i++;
        frac = slot_digits(t, &i);
    }
    if (!whole && !frac)
        return (struct f64_option){};
    // An exponent only where a digit follows (`1e-9`), so `0em` is `em`.
    if (i < t.length && (t.at[i] == 'e' || t.at[i] == 'E')) {
        uint32_t j = i + 1;
        if (j < t.length && (t.at[j] == '+' || t.at[j] == '-'))
            j++;
        if (j < t.length && is_ascii_digit(t.at[j])) {
            i = j;
            slot_digits(t, &i);
        }
    }
    struct slice n = slice_to(t, i);
    struct slice unit = slice_ascii_lower(slice_from(t, i));
    bool known = unit.length == 0 || slice_is(unit, "%")
                 || slice_in(unit, "px", "em", "rem", "ch", "lh", "vw", "vh", "vmin", "vmax", "svh", "lvh",
                             "dvh", "svw", "lvw", "dvw", "pt", "pc", "in", "cm", "mm", "q");
    double value = 0;
    if (!known || !slice_f64(n, &value))
        return (struct f64_option){};
    return (struct f64_option){true, value};
}

// slot.rs:121-123
struct f64_option slot_length(struct slice text) {
    struct f64_option n = slot_number(text);
    if (n.some)
        return n;
    struct f32_option folded = scale_fold(text);
    if (!folded.some)
        return (struct f64_option){};
    return (struct f64_option){true, folded.value};
}

// slot.rs:129-209
struct slice_option slot_denied(struct slice row, struct slice value) {
    struct slice v = slice_trim(value);
    if (slice_equal(v, SLOT_UNFOLDED))
        return slot_some(format("`{}` is computed, so the check can't fold it", row));
    if (slice_is(row, "display") || slice_is(row, "visibility")) {
        bool display = slice_is(row, "display");
        bool hides = display ? slice_equal_ignore_case(v, TEXT("none"))
                             : slice_equal_ignore_case(v, TEXT("hidden"))
                                   || slice_equal_ignore_case(v, TEXT("collapse"));
        if (hides)
            return slot_some(format("`{}: {}` hides it", row, v));
        bool shows = display ? slot_has_fold(DISPLAYS, v) : slice_equal_ignore_case(v, TEXT("visible"));
        if (shows || slot_has_fold(SLOT_CSS_WIDE, v))
            return (struct slice_option){};
        return slot_unread(row, v);
    }
    if (slice_is(row, "scale") && slot_has_space(v)) {
        struct f32_x2_option s = scale_parse(v);
        if (!s.some)
            return slot_unread(row, v);
        bool vanish = s.value.at[0] <= 0.0 || s.value.at[1] <= 0.0;
        return vanish ? slot_some(format("`{}: {}` makes it vanish", row, v)) : (struct slice_option){};
    }
    if (slice_is(row, "opacity") || slice_is(row, "scale")) {
        struct f64_option n = slot_number(v);
        if (n.some)
            return n.value <= 0.0 ? slot_some(format("`{}: {}` makes it vanish", row, v))
                                  : (struct slice_option){};
        if (slot_has_fold(SLOT_KEYWORDS, v))
            return (struct slice_option){};
        return slot_unread(row, v);
    }
    if (slice_in(row, "width", "height", "max-width", "max-height", "font-size", "line-height")) {
        struct f64_option n = slot_length(v);
        if (n.some)
            return n.value == 0.0 ? slot_some(format("`{}: {}` gives it no room", row, v))
                                  : (struct slice_option){};
        if (slot_has_fold(SLOT_KEYWORDS, v))
            return (struct slice_option){};
        // A text style's (its WebKit alias too) or a named length's.
        if (relative_text_style(v).some || relative_named_length(v).some)
            return (struct slice_option){};
        return slot_unread(row, v);
    }
    if (slice_is(row, "font")) {
        struct type_parts_option p = typeface_parts(v);
        if (!p.some)
            return relative_text_style(v).some ? (struct slice_option){} : slot_unread(row, v);
        struct slice_option size = slot_denied(TEXT("font-size"), p.value.size);
        if (size.some)
            return size;
        if (!p.value.leading.some)
            return (struct slice_option){};
        return slot_denied(TEXT("line-height"), p.value.leading.value);
    }
    if (slice_is(row, "transform")) {
        struct transform_list_option t = transform_list_parse(v);
        if (!t.some)
            return slot_unread(row, v);
        struct f32_x6 m = transform_list_matrix(&t.value);
        double a = m.at[0], b = m.at[1], c = m.at[2], d = m.at[3];
        double det = a * d - b * c;
        if (!isfinite(det))
            return slot_unread(row, v);
        return fabs(det) < 1e-12 ? slot_some(format("`transform: {}` collapses its area", v))
                                 : (struct slice_option){};
    }
    if (slice_is(row, "popover"))
        return slot_some(TEXT("`popover` takes it out of the page until shown"));
    if (slice_in(row, "hidden", "inert", "aria-hidden")) {
        if (slice_is(v, "false"))
            return (struct slice_option){};
        if (slice_is(v, "true") || v.length == 0)
            return slot_some(format("`{}` hides it", row));
        return slot_unread(row, v);
    }
    return (struct slice_option){};
}

// slot.rs:214-307
struct ast_node_ref_list_option slot_placement(const struct ast_component *c, struct lower_error_list *out) {
    struct slot_found_list found = {};
    struct ast_node_ref_list path = {};
    slot_walk(c->view, &path, (struct slice_option){}, &found);
    struct slice comp = c->name;
    if (found.count == 0) {
        PUSH(
            out,
            ((struct lower_error){
                TEXT("lower-anatomy-slot-placement"),
                format(
                    "`{}` declares `slot` and places no `children`: a library component places its slot once",
                    comp),
                c->span}));
        return (struct ast_node_ref_list_option){};
    }
    for (uint32_t i = 1; i < found.count; i++)
        PUSH(out, ((struct lower_error){TEXT("lower-anatomy-slot-placement"),
                                        format("`{}` places `children` again (the first at line {}): a "
                                               "library component places its slot once",
                                               comp, found.at[0].span.line),
                                        found.at[i].span}));
    if (found.at[0].why.some)
        PUSH(out, ((struct lower_error){
                      TEXT("lower-anatomy-slot-placement"),
                      format("`children` in `{}` is {}: a library component places its slot unconditionally",
                             comp, found.at[0].why.value),
                      found.at[0].span}));
    if (found.count == 1 && !found.at[0].why.some)
        return (struct ast_node_ref_list_option){true, found.at[0].chain};
    return (struct ast_node_ref_list_option){};
}

// slot.rs:311-313
bool slot_is_svg(struct slice tag) {
    struct tag_option t = tags_tag(tag);
    return t.some && slice_starts(generated_node_type_name(t.value.node_type), TEXT("Svg"));
}

// slot.rs:318-344
// The chain rows an attribute stands for: a deny-list row (a shorthand's longhands among them),
// `font`, an SVG element's `transform`, or one of the attributes.
static struct slice_list slot_deny_rows(struct slice tag, bool svg, const struct ast_attr *a) {
    struct slice_slice_pair_option state = state_of(a->name);
    struct slice row = state.some ? state.value.second : a->name;
    if (slice_list_has(ATTRS, row) || slice_is(row, "font") || slice_list_has(SLOT_ROWS, row))
        return LIST_OF(struct slice_list, row);
    if (slice_is(row, "transform"))
        return svg || slot_is_svg(tag) ? LIST_OF(struct slice_list, row) : (struct slice_list){};
    struct ast_attr probe = *a;
    probe.name = row;
    struct generated_style_id_list ids = valued_rows(&probe);
    struct slice_list out = {};
    EACH (r, SLOT_ROWS) {
        struct ast_attr other = *a;
        other.name = *r;
        struct generated_style_id_list other_ids = valued_rows(&other);
        const enum generated_style_id *first = FIRST(other_ids);
        if (first && slot_style_has(ids, *first))
            PUSH(&out, *r);
    }
    return out;
}

// slot.rs:358-413
// Each chain node's tag and rows: every row its classes bring (each style a choice names, each
// state layer) that the node doesn't set itself in the same layer, and its own (LLP 1121 D8's
// precedence).
static struct slice_lower_slot_row_list_pair_list_option slot_chain_rows(const struct ast_component *c,
                                                                         const struct ast_file *file,
                                                                         struct lower_error_list *out) {
    struct ast_node_ref_list_option placed = slot_placement(c, out);
    if (!placed.some)
        return (struct slice_lower_slot_row_list_pair_list_option){};
    struct slice_lower_slot_row_list_pair_list result = {};
    bool in_svg = false;
    EACH (node, placed.value) {
        const struct ast_node *n = *node;
        if (n->kind != AST_NODE_ELEMENT)
            continue;
        struct slice tag = n->element.tag;
        struct ast_attr_list attrs = n->element.attrs;
        in_svg |= slice_is(tag, "svg");
        bool svg = in_svg || slot_is_svg(tag);
        // A class's `font` always: a type token's leading is a longhand `surviving` can't see, so the
        // check keeps it (failing closed).
        struct ast_attr_ref_list refs = {};
        struct slice_syntax_span_pair_list names = anatomy_classes(attrs);
        EACH (name, names) {
            const struct style_decl *s = slot_style(file, name->first);
            if (!s)
                continue;
            struct ast_attr_ref_list kept = anatomy_surviving(s->attrs, attrs);
            EACH (a, s->attrs)
                if (slice_is(a->name, "font") || slot_kept(kept, a))
                    PUSH(&refs, a);
        }
        EACH (a, attrs)
            PUSH(&refs, a);
        struct lower_slot_row_list rows = {};
        EACH (ap, refs) {
            const struct ast_attr *a = *ap;
            struct expr_ref_list leaves = {};
            struct slice_expr_ref_pair_list bound = {};
            theme_leaves(&a->value, &bound, &leaves);
            struct slice_list row_names = slot_deny_rows(tag, svg, a);
            EACH (r, row_names)
                EACH (leaf, leaves) {
                    const struct expr *e = *leaf;
                    struct slice value;
                    if (e->kind == EXPR_STR)
                        value = e->str.text;
                    else if (e->kind == EXPR_NUMBER)
                        value = shortest_text((struct shortest){e->number.value});
                    else if (e->kind == EXPR_BOOL)
                        value = format("{}", e->bool_.value);
                    else if (e->kind == EXPR_NONE)
                        continue;
                    else
                        value = SLOT_UNFOLDED;
                    PUSH(&rows, ((struct lower_slot_row){*r, value, a->span}));
                }
        }
        PUSH(&result, ((struct slice_lower_slot_row_list_pair){tag, rows}));
    }
    return (struct slice_lower_slot_row_list_pair_list_option){true, result};
}

// slot.rs:418-453
struct lower_error_list slot_check(const struct ast_component *c, const struct ast_file *file,
                                   struct slice_list_option (*fold)(void *context, struct slice),
                                   void *context) {
    struct lower_error_list out = {};
    struct slice_lower_slot_row_list_pair_list_option chain = slot_chain_rows(c, file, &out);
    if (!chain.some)
        return out;
    struct slice comp = c->name;
    EACH (node, chain.value) {
        struct slot_said_list said = {};
        EACH (r, node->second) {
            struct slice_list_option folded = fold(context, r->value);
            struct slice_list values = folded.some ? folded.value : LIST_OF(struct slice_list, r->value);
            EACH (v, values) {
                struct slice_option why = slot_denied(r->row, *v);
                if (!why.some)
                    continue;
                if (!slice_equal(*v, r->value))
                    why.value = format("{} (`{}` is `{}` in some tuple or column)", why.value, r->value, *v);
                if (slot_said_has(said, r->span, why.value))
                    continue;
                PUSH(&said, ((struct slot_said){r->span, why.value}));
                PUSH(&out,
                     ((struct lower_error){
                         TEXT("lower-anatomy-slot"),
                         format("a `{}` on the slot's chain in `{}`: {}, and the slot's fill would not show",
                                node->first, comp, why.value),
                         r->span}));
            }
        }
    }
    return out;
}
