// contract/lower/src/disabled_look.rs
#include "lower.h"

static const struct slice DISABLED_LOOK_PAINT_1[] = {
    TEXT("color"),
    TEXT("background"),
    TEXT("background-color"),
    TEXT("background-image"),
    TEXT("border"),
    TEXT("border-top"),
    TEXT("border-right"),
    TEXT("border-bottom"),
    TEXT("border-left"),
    TEXT("border-color"),
    TEXT("border-top-color"),
    TEXT("border-right-color"),
    TEXT("border-bottom-color"),
    TEXT("border-left-color"),
    TEXT("filter"),
};
const struct slice_list DISABLED_LOOK_PAINT = {(void *)DISABLED_LOOK_PAINT_1, 15, 0};

// Whether two sets share an item.
static bool sets_meet(struct slice_set a, struct slice_set b) {
    EACH (item, a)
        if (slice_set_has(b, *item))
            return true;
    return false;
}

// disabled_look.rs:41-54
bool lower_lowerer_styles_disabled(struct lower_lowerer *self, struct ast_attr_list attrs,
                                   const struct types_scope *scope) {
    const struct ast_attr *disabled = nullptr;
    EACH_BACK (attr, attrs)
        if (slice_is(attr->name, "disabled")) {
            disabled = attr;
            break;
        }
    if (!disabled)
        return false;
    EACH (attr, attrs)
        if (slice_is(attr->name, "opacity"))
            return true;
    struct slice_set_slice_set_pair written = lower_lowerer_reads(self, &disabled->value, scope);
    EACH (attr, attrs) {
        if (!slice_list_has(DISABLED_LOOK_PAINT, attr->name))
            continue;
        struct slice_set_slice_set_pair paint = lower_lowerer_reads(self, &attr->value, scope);
        if (sets_meet(written.first, paint.second) || sets_meet(paint.first, written.second))
            return true;
    }
    return false;
}

// disabled_look.rs:57-72
struct slice_set_slice_set_pair lower_lowerer_reads(struct lower_lowerer *self, const struct expr *e,
                                                    const struct types_scope *scope) {
    struct slice_list bound = {};
    struct slice_list pending = {};
    disabled_look_free_reads(e, &bound, &pending);
    struct slice_set direct = {};
    EACH (name, pending)
        slice_set_add(&direct, *name);
    struct slice_set seen = {};
    while (pending.count) {
        struct slice name = *POP(&pending);
        // A loop's or a match's name can hide a derive's.
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
        if (found.some && found.value.first.kind == REF_DERIVE) {
            uint32_t i = found.value.first.derive;
            if (i < self->root->derives.count) {
                const struct ast_binding *derive = &self->root->derives.at[i];
                if (slice_equal(derive->name, name) && !slice_set_has(seen, name))
                    disabled_look_free_reads(&derive->expr, &bound, &pending);
            }
        }
        slice_set_add(&seen, name);
    }
    return (struct slice_set_slice_set_pair){direct, seen};
}

// disabled_look.rs:78-90
void disabled_look_free_reads(const struct expr *e, struct slice_list *bound, struct slice_list *out) {
    if (e->kind == EXPR_IDENT && !slice_list_has(*bound, e->ident.name))
        PUSH(out, e->ident.name);
    struct expr_ref_binds_pair_list operands = expr_scoped_operands(e);
    EACH (operand, operands) {
        uint32_t depth = bound->count;
        EACH (name, operand->second.names)
            PUSH(bound, *name);
        if (operand->second.index.some)
            PUSH(bound, operand->second.index.value);
        disabled_look_free_reads(operand->first, bound, out);
        bound->count = depth;
    }
}
