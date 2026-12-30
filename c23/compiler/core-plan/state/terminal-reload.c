// engine/core-plan/src/state/terminal_reload.rs
#include "../core-plan.h"

static bool terminal_reload_types_compatible_inner(const struct plan *old_plan, uint32_t old_ty,
                                                   const struct plan *new_plan, uint32_t new_ty,
                                                   uint32_t depth);

// terminal_reload.rs:47-58
bool terminal_reload_is_carryable_root_slot(const struct plan *plan, uint32_t id) {
    if (id >= plan->slots.count)
        return false;
    const struct slots_row *row = &plan->slots.at[id];
    if (row->owner.some || row->late)
        return false;
    if ((plan->router.some && plan->router.value == id) || (plan->locale.some && plan->locale.value == id)
        || (plan->format.some && plan->format.value == id))
        return false;
    EACH (m, plan->mutations) {
        if (m->slot == id)
            return false;
    }
    return true;
}

// terminal_reload.rs:62-69
bool terminal_reload_types_compatible(const struct plan *old_plan, uint32_t old_ty,
                                      const struct plan *new_plan, uint32_t new_ty) {
    return terminal_reload_types_compatible_inner(old_plan, old_ty, new_plan, new_ty, 0);
}

// terminal_reload.rs:71-110
static bool terminal_reload_types_compatible_inner(const struct plan *old_plan, uint32_t old_ty,
                                                   const struct plan *new_plan, uint32_t new_ty,
                                                   uint32_t depth) {
    if (depth > TYPE_DEPTH)
        return false;
    if (old_ty >= old_plan->types.count || new_ty >= new_plan->types.count)
        return false;
    const struct types_row *o = &old_plan->types.at[old_ty];
    const struct types_row *n = &new_plan->types.at[new_ty];
    if (o->kind != n->kind)
        return false;
    switch (o->kind) {
    case TYPE_KIND_NUMBER:
    case TYPE_KIND_BOOL:
    case TYPE_KIND_UNIT:
        return true;
    case TYPE_KIND_LIST:
    case TYPE_KIND_OPTION:
        if (o->elem.some && n->elem.some)
            return terminal_reload_types_compatible_inner(old_plan, o->elem.value, new_plan, n->elem.value,
                                                          depth + 1);
        return !o->elem.some && !n->elem.some;
    case TYPE_KIND_STRING:
    case TYPE_KIND_RECORD:
        if (o->fields.len != n->fields.len)
            return false;
        for (uint32_t i = 0; i < o->fields.len; i++) {
            const struct fields_row *of = plan_field(old_plan, o->fields.start + i);
            const struct fields_row *nf = plan_field(new_plan, n->fields.start + i);
            if (!slice_equal(plan_str(old_plan, of->name), plan_str(new_plan, nf->name)))
                return false;
            if (o->kind != TYPE_KIND_STRING
                && !terminal_reload_types_compatible_inner(old_plan, of->ty, new_plan, nf->ty, depth + 1))
                return false;
        }
        return true;
    }
    UNREACHABLE("terminal_reload_types_compatible_inner: unknown type kind");
}
