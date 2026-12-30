// contract/types/src/shadows.rs
#include "types.h"

// shadows.rs:12-30
bool shadows_stdlib_reserves_name(struct slice name) {
    struct stdlib_option found = stdlib_from_name(name);
    if (!found.some)
        return false;
    switch (found.value) {
    case STDLIB_CBRT:
    case STDLIB_ATAN2:
    case STDLIB_EXP:
    case STDLIB_LOG:
    case STDLIB_POW:
    case STDLIB_FIRST_GRAPHEMES:
    case STDLIB_CANONICAL_LOCALE:
    case STDLIB_LANG_OF:
    case STDLIB_NORMALIZE:
    case STDLIB_FOLD_ACCENTS:
    case STDLIB_GRAPHEMES:
    case STDLIB_IS_IDEOGRAPHIC:
        return false;
    default:
        return true;
    }
}

// Whether the names `c` declares in its body include `name`.
static bool shadows_declares(const struct ast_component *c, struct slice name) {
    struct slice_bool_syntax_span_triple_list declared = members_declared(c);
    EACH (d, declared)
        if (slice_equal(d->first, name))
            return true;
    return false;
}

// Records a standard-function name declared by `component` (empty for a `fn`), keeping the first.
static void shadows_declare_one(struct types_shapes *shapes, struct slice component, struct slice name,
                                struct slice kind, struct syntax_span span) {
    if (!stdlib_from_name(name).some)
        return;
    bool fresh = false;
    struct slice_syntax_span_pair *shadow = slice_slice_pair_slice_syntax_span_pair_map_entry(
        &shapes->shadows, (struct slice_slice_pair){component, name}, &fresh);
    if (fresh)
        *shadow = (struct slice_syntax_span_pair){kind, span};
}

// shadows.rs:35-61
void shadows_declare(const struct ast_file *file, struct types_shapes *shapes) {
    EACH (c, file->components)
        EACH (a, c->actions)
            shadows_declare_one(shapes, c->name, a->name, TEXT("action"), a->span);
    EACH (f, file->fns)
        shadows_declare_one(shapes, (struct slice){}, f->name, TEXT("`fn`"), f->span);
    if (!file->components.count)
        return;
    const struct ast_component *root = &file->components.at[0];
    for (uint32_t i = 0; i < root->actions.count; i++) {
        const struct ast_action *a = &root->actions.at[i];
        if (!stdlib_from_name(a->name).some)
            continue;
        struct ast_component_ref_list others = {};
        for (uint32_t j = 1; j < file->components.count; j++) {
            const struct ast_component *c = &file->components.at[j];
            if (!shadows_declares(c, a->name))
                PUSH(&others, c);
        }
        struct expr_ref_list exprs = routes_component_expressions(others);
        EACH (e, exprs)
            if ((*e)->kind == EXPR_CALL && slice_equal((*e)->call.name, a->name))
                syntax_span_set_add(&shapes->unbound_calls, (*e)->call.span);
    }
}

// The shadow of `name` declared by exactly one component, or none when several declare it.
static const struct slice_syntax_span_pair *shadows_only(const struct types_shapes *shapes,
                                                         struct slice name) {
    const struct slice_syntax_span_pair *found = nullptr;
    EACH (e, shapes->shadows) {
        if (!e->key.first.length || !slice_equal(e->key.second, name))
            continue;
        if (found)
            return nullptr;
        found = &e->value;
    }
    return found;
}

// shadows.rs:68-93
struct slice shadows_note(struct slice name, struct slice_option component,
                          const struct types_shapes *shapes) {
    struct slice before = {}, after = {};
    bool lifted = slice_split_once(name, TEXT("#"), &before, &after);
    struct slice base = lifted ? before : name;
    const struct slice_syntax_span_pair *found = nullptr;
    if (!component.some) {
        found = slice_slice_pair_slice_syntax_span_pair_map_get(
            shapes->shadows, (struct slice_slice_pair){(struct slice){}, base});
    } else if (!lifted) {
        found = slice_slice_pair_slice_syntax_span_pair_map_get(
            shapes->shadows, (struct slice_slice_pair){component.value, base});
        if (!found)
            found = shadows_only(shapes, base);
    } else {
        found = shadows_only(shapes, base);
    }
    if (!found)
        return (struct slice){};
    return format(
        "; `{}` here is your {} at line {}, which shadows the standard function `{}` (`contract vocab {}`): "
        "rename the {} to call the standard one",
        base, found->first, found->second.line, base, base, found->first);
}
