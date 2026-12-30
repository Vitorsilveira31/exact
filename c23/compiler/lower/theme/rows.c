// contract/lower/src/theme/rows.rs
#include "../lower.h"

// The grouping keys its maps by the fields the Rust text puts in its keys and compares them the
// same way. A row's fonts are keyed by their structure, bucketed by a hash of the parts that
// equal structures share.
struct rows_at_key {
    struct slice name;
    bool plain;
    enum expr_kind kind;
    struct slice text;
    double number;
    size_t node;
};

struct rows_whole_key {
    struct slice name;
    struct syntax_span span;
    size_t node;
};

LIST(rows_index_list, size_t);
LIST(rows_rep_list, const struct rows_said *);

static int rows_compare(uint64_t a, uint64_t b) {
    return a < b ? -1 : a > b;
}

// The Rust key writes a number as its text, which tells -0 from 0.
static int rows_compare_double(double a, double b) {
    if (a < b)
        return -1;
    if (a > b)
        return 1;
    return rows_compare(signbit(a), signbit(b));
}

static int rows_span_order(const struct syntax_span *a, const struct syntax_span *b) {
    int c = rows_compare(a->line, b->line);
    if (c == 0)
        c = rows_compare(a->col, b->col);
    if (c == 0)
        c = rows_compare(a->end_col, b->end_col);
    if (c == 0)
        c = rows_compare(a->source_id, b->source_id);
    if (c == 0)
        c = rows_compare(a->expression.some, b->expression.some);
    if (c == 0 && a->expression.some)
        c = rows_compare(a->expression.value, b->expression.value);
    return c;
}

static int rows_at_order(const void *a, const void *b) {
    const struct rows_at_key *x = a, *y = b;
    int c = slice_order(&x->name, &y->name);
    if (c == 0)
        c = rows_compare(x->plain, y->plain);
    if (c == 0)
        c = rows_compare(x->kind, y->kind);
    if (c == 0)
        c = slice_order(&x->text, &y->text);
    if (c == 0)
        c = rows_compare_double(x->number, y->number);
    if (c == 0)
        c = rows_compare(x->node, y->node);
    return c;
}

static int rows_whole_order(const void *a, const void *b) {
    const struct rows_whole_key *x = a, *y = b;
    int c = slice_order(&x->name, &y->name);
    if (c == 0)
        c = rows_span_order(&x->span, &y->span);
    if (c == 0)
        c = rows_compare(x->node, y->node);
    return c;
}

MAP(rows_at_map, struct rows_at_key, size_t, rows_at_order);
MAP(rows_whole_map, struct rows_whole_key, struct rows_index_list, rows_whole_order);
MAP(rows_seen_map, uint64_t, struct rows_index_list, u64_order);

static uint64_t rows_mix(uint64_t hash, uint64_t value) {
    return (hash ^ value) * 1099511628211ULL;
}

static uint64_t rows_hash_attrs(uint64_t hash, struct ast_attr_list attrs) {
    hash = rows_mix(hash, attrs.count);
    EACH (a, attrs) {
        for (uint32_t i = 0; i < a->name.length; i++)
            hash = rows_mix(hash, (unsigned char)a->name.at[i]);
        hash = rows_mix(hash, a->span.line);
        hash = rows_mix(hash, a->span.col);
    }
    return hash;
}

static uint32_t rows_within_count(const struct fonts_list *within) {
    return within ? within->count : 0;
}

static uint64_t rows_seen_hash(const struct rows_said *said) {
    uint64_t hash = 14695981039346656037ULL;
    hash = rows_mix(hash, said->fonts.some);
    if (said->fonts.some) {
        hash = rows_mix(hash, said->fonts.value.children);
        hash = rows_hash_attrs(hash, said->fonts.value.attrs);
    }
    uint32_t count = rows_within_count(said->within);
    hash = rows_mix(hash, count);
    for (uint32_t i = 0; i < count; i++)
        hash = rows_hash_attrs(hash, said->within->at[i].attrs);
    return hash;
}

static bool rows_attrs_same(struct ast_attr_list a, struct ast_attr_list b) {
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++) {
        if (!ast_attr_equal(&a.at[i], &b.at[i]))
            return false;
    }
    return true;
}

// Two rows have the same fonts when their own fonts and the fonts around them are equal, as the
// Rust text's debug keys are.
static bool rows_seen_same(const struct rows_said *a, const struct rows_said *b) {
    if (a->fonts.some != b->fonts.some)
        return false;
    if (a->fonts.some
        && (a->fonts.value.children != b->fonts.value.children
            || !rows_attrs_same(a->fonts.value.attrs, b->fonts.value.attrs)))
        return false;
    uint32_t count = rows_within_count(a->within);
    if (count != rows_within_count(b->within))
        return false;
    for (uint32_t i = 0; i < count; i++) {
        if (!rows_attrs_same(a->within->at[i].attrs, b->within->at[i].attrs))
            return false;
    }
    return true;
}

// The node a row's fonts are numbered by: 0 for a row with neither fonts nor surrounding fonts,
// else the number, from 1, of the first row whose fonts are the same.
static size_t rows_node(const struct rows_said *said, struct rows_rep_list *reps,
                        struct rows_seen_map *buckets) {
    if (!said->fonts.some && !said->within)
        return 0;
    struct rows_index_list *bucket = rows_seen_map_entry(buckets, rows_seen_hash(said), nullptr);
    EACH (id, *bucket) {
        if (rows_seen_same(reps->at[*id - 1], said))
            return *id;
    }
    PUSH(reps, said);
    PUSH(bucket, reps->count);
    return reps->count;
}

// Whether a row is alike another one: the same value, and the same type when it is computed.
static bool rows_row_same(const struct lower_rows_row *row, const struct rows_said *said) {
    if (!expr_equal(&row->attr.value, &said->attr.value))
        return false;
    if (row->computed.some != said->computed.some)
        return false;
    return !said->computed.some || types_ty_equal(&row->computed.value.first, &said->computed.value.first);
}

struct rows_let_push {
    struct slice name;
    struct types_ty ty;
};

static void rows_push_let(void *context, struct types_scope *scope) {
    const struct rows_let_push *push = context;
    types_scope_push_let(scope, push->name, 0, push->ty);
}

// rows.rs:97-102
struct typing typing_new(struct types_scope scope, struct types_shapes shapes) {
    return (struct typing){BOX(scope), BOX(shapes)};
}

// rows.rs:105-112
struct typing typing_pushed(const struct typing *self, void (*push)(void *context, struct types_scope *),
                            void *context) {
    struct types_scope scope = types_scope_clone(self->scope);
    push(context, &scope);
    return (struct typing){BOX(scope), self->shapes};
}

// rows.rs:116-118
bool typing_equal(const struct typing *self, const struct typing *other) {
    return self->scope == other->scope && self->shapes == other->shapes;
}

// rows.rs:152-154
struct rows_declared rows_declared_new(struct slice_declared_font_map fonts,
                                       struct slice_slice_u64_i64_option_tuple_list files) {
    return (struct rows_declared){fonts, files};
}

static struct ast_attr_list_option fonts_style(void *context, struct slice name) {
    const struct ast_file *file = context;
    EACH_BACK (style, file->styles) {
        if (slice_equal(style->name, name))
            return (struct ast_attr_list_option){true, style->attrs};
    }
    return (struct ast_attr_list_option){};
}

// rows.rs:172-197
struct fonts_option fonts_of(const struct ast_file *file, struct ast_attr_list attrs, bool children,
                             struct rows_declared *declared) {
    struct slice_ast_attr_list_pair_option classes = {};
    struct lower_error error = {};
    if (!class_rows(attrs, fonts_style, (void *)file, (struct generated_style_id_expr_pair_list){}, &classes,
                    &error))
        return (struct fonts_option){};
    struct ast_attr_list all = classes.some ? classes.value.second : (struct ast_attr_list){};
    struct ast_attr_list kept = {};
    EACH (a, all) {
        if (slice_in(a->name, "font-family", "font-style"))
            PUSH(&kept, ast_attr_clone(a));
    }
    EACH (a, attrs) {
        if (slice_in(a->name, "font-family", "font-style"))
            PUSH(&kept, ast_attr_clone(a));
    }
    return (struct fonts_option){true, {kept, children, declared}};
}

// rows.rs:201-203
bool rows_font_row(struct slice name) {
    return slice_in(name, "font", "font-family", "font-weight", "font-style");
}

// rows.rs:246-361
struct lower_rows_row_list rows_grouped(struct rows_said_list attrs) {
    struct lower_rows_row_list out = {};
    struct rows_at_map at_map = {};
    struct rows_whole_map whole = {};
    struct rows_seen_map seen = {};
    struct rows_rep_list reps = {};
    EACH (said, attrs) {
        size_t node = rows_node(said, &reps, &seen);
        // A computed row is judged whole, as the build judges it, and so is a `font` or
        // `font-family` row, whose tokens `tokens_named` judges together. A written shorthand or
        // `flex` is judged whole too, over the choice its longhands are expanded from.
        if (said->computed.some || slice_in(said->attr.name, "font", "font-family")
            || rows_expanded(&said->attr).some) {
            struct syntax_span value_span = expr_span(&said->attr.value);
            struct rows_place place = {said->attr.span, said->attr.span, value_span,
                                       said->element,   said->order,     said->index};
            struct rows_whole_key key = {said->attr.name, value_span, node};
            struct rows_index_list *alike = rows_whole_map_entry(&whole, key, nullptr);
            bool found = false;
            EACH (i, *alike) {
                if (rows_row_same(&out.at[*i], said)) {
                    PUSH(&out.at[*i].places, place);
                    found = true;
                    break;
                }
            }
            if (!found) {
                PUSH(alike, out.count);
                PUSH(&out, ((struct lower_rows_row){said->attr, LIST_OF(struct rows_place_list, place),
                                                    said->fonts, said->computed, said->within}));
            }
            continue;
        }
        // A plain literal is refused at its attribute; an arm of a choice at its own literal.
        bool plain = said->attr.value.kind == EXPR_STR || said->attr.value.kind == EXPR_NUMBER;
        struct expr_ref_list all = {};
        rows_written(&said->attr.value, &all);
        EACH (e, all) {
            struct rows_at_key key = {
                .name = said->attr.name, .plain = plain, .kind = (*e)->kind, .node = node};
            struct syntax_span literal;
            if ((*e)->kind == EXPR_STR) {
                key.text = (*e)->str.text;
                literal = (*e)->str.span;
            } else if ((*e)->kind == EXPR_NUMBER) {
                key.number = (*e)->number.value;
                literal = (*e)->number.span;
            } else {
                continue;
            }
            struct rows_place place = {said->attr.span, plain ? said->attr.span : literal,
                                       literal,         said->element,
                                       said->order,     said->index};
            size_t *index = rows_at_map_get(at_map, key);
            if (index) {
                PUSH(&out.at[*index].places, place);
                continue;
            }
            rows_at_map_put(&at_map, key, out.count);
            struct ast_attr attr = said->attr;
            attr.span = place.at;
            attr.value = expr_clone(*e);
            PUSH(&out, ((struct lower_rows_row){attr,
                                                LIST_OF(struct rows_place_list, place),
                                                fonts_option_clone(said->fonts),
                                                {},
                                                said->within}));
        }
    }
    return out;
}

// rows.rs:377-386
struct bool_option rows_kept(const struct ast_attr *a) {
    struct expr_ref_list leaves = {};
    if (rows_written(&a->value, &leaves)) {
        if (rows_style_row(a) || rows_expanded(a).some)
            return (struct bool_option){true, false};
        return (struct bool_option){};
    }
    // A shorthand's or `flex`'s choice may clear with `none` in an arm, which lowering expands too.
    if (rows_expanded(a).some && rows_cleared(&a->value))
        return (struct bool_option){true, false};
    if (rows_style_row(a))
        return (struct bool_option){true, true};
    return (struct bool_option){};
}

// rows.rs:405-412
bool rows_cleared(const struct expr *v) {
    if (v->kind == EXPR_STR || v->kind == EXPR_NUMBER || v->kind == EXPR_NONE)
        return true;
    if (v->kind == EXPR_TERNARY)
        return rows_cleared(v->ternary.yes) && rows_cleared(v->ternary.no);
    if (v->kind == EXPR_MATCH)
        return rows_cleared(v->match.some) && rows_cleared(v->match.none);
    return false;
}

// rows.rs:426-439
struct generated_style_id_list_option rows_expanded(const struct ast_attr *a) {
    struct slice name = a->name;
    if (slice_contains(name, TEXT("transition")) || slice_contains(name, TEXT("animation"))
        || slice_is(name, "font"))
        return (struct generated_style_id_list_option){};
    struct attr_target_option target = valued_attr_valued(name, &a->value);
    if (target.some && target.value.kind == ATTR_TARGET_SHORTHAND)
        return (struct generated_style_id_list_option){true, COPY(shorthands_rows(name))};
    if (target.some && target.value.kind == ATTR_TARGET_FLEX)
        return (struct generated_style_id_list_option){
            true, LIST_OF(struct generated_style_id_list, GENERATED_STYLE_ID_FLEX_GROW,
                          GENERATED_STYLE_ID_FLEX_SHRINK, GENERATED_STYLE_ID_FLEX_BASIS)};
    return (struct generated_style_id_list_option){};
}

static bool rows_loaded_ref(enum ref_kind kind) {
    return kind == REF_SLOT || kind == REF_DERIVE || kind == REF_RESOURCE || kind == REF_MUTATION
           || kind == REF_ITEM || kind == REF_INDEX || kind == REF_BOUND || kind == REF_LOCAL;
}

// rows.rs:509-530
struct types_ty_option rows_shape(const struct expr *v, const struct types_scope *scope,
                                  const struct types_shapes *shapes) {
    switch (v->kind) {
    case EXPR_STR:
    case EXPR_TEMPLATE:
        return (struct types_ty_option){true, {.kind = TYPES_TY_STRING}};
    case EXPR_NUMBER:
        return (struct types_ty_option){true, {.kind = TYPES_TY_NUMBER}};
    case EXPR_IDENT: {
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, v->ident.name);
        if (!found.some)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, types_ty_clone(found.value.second)};
    }
    case EXPR_MEMBER: {
        struct types_ty_option obj = rows_shape(v->member.base, scope, shapes);
        if (!obj.some)
            return (struct types_ty_option){};
        struct size_types_ty_ref_pair_option field = types_shapes_member(shapes, &obj.value, v->member.field);
        if (!field.some)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, types_ty_clone(field.value.second)};
    }
    case EXPR_TERNARY: {
        struct types_ty_option yes = rows_shape(v->ternary.yes, scope, shapes);
        if (!yes.some)
            return (struct types_ty_option){};
        struct types_ty_option no = rows_shape(v->ternary.no, scope, shapes);
        if (!no.some)
            return (struct types_ty_option){};
        struct types_ty_option both = types_ty_unify(&yes.value, &no.value);
        return both.some ? both : (struct types_ty_option){true, {.kind = TYPES_TY_UNKNOWN}};
    }
    default:
        return (struct types_ty_option){};
    }
}

// rows.rs:469-506
struct types_ty_option rows_typed(const struct expr *v, const struct typing *typing) {
    if (v->kind == EXPR_LET) {
        struct types_ty_option ty = rows_typed(v->let.value, typing);
        if (!ty.some)
            return (struct types_ty_option){};
        struct rows_let_push push = {v->let.name, ty.value};
        struct typing pushed = typing_pushed(typing, rows_push_let, &push);
        return rows_typed(v->let.body, &pushed);
    }
    const struct types_scope *scope = typing->scope;
    bool loads = true;
    EACH (e, expr_walk(v)) {
        if ((*e)->kind == EXPR_IDENT) {
            struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, (*e)->ident.name);
            loads = loads && found.some && rows_loaded_ref(found.value.first.kind);
        }
    }
    if (!loads)
        return (struct types_ty_option){};
    return rows_shape(v, scope, typing->shapes);
}

// rows.rs:533-547
bool rows_style_row(const struct ast_attr *a) {
    struct slice name = a->name;
    if (slice_contains(name, TEXT("transition")) || slice_contains(name, TEXT("animation"))
        || !valued_rows(a).count)
        return false;
    if (!slice_is(name, "font")) {
        struct attr_target_option target = valued_attr_valued(name, &a->value);
        if (target.some
            && (target.value.kind == ATTR_TARGET_SHORTHAND || target.value.kind == ATTR_TARGET_FLEX))
            return false;
    }
    return true;
}

// rows.rs:556-566
bool rows_written(const struct expr *v, struct expr_ref_list *out) {
    if (v->kind == EXPR_STR || v->kind == EXPR_NUMBER) {
        PUSH(out, v);
        return true;
    }
    if (v->kind == EXPR_TERNARY)
        return rows_written(v->ternary.yes, out) && rows_written(v->ternary.no, out);
    if (v->kind == EXPR_MATCH)
        return rows_written(v->match.some, out) && rows_written(v->match.none, out);
    return false;
}
