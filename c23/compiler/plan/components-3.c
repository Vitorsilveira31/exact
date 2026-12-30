// plan/src/components.rs
#include "plan.h"

static struct u32_option plan_declaration_parent(const struct plan *self, const struct nodes_row *node,
                                                 const struct component_uses_row *(*caller)(void *context,
                                                                                            uint32_t),
                                                 void *context);
static bool plan_pointer_has(const struct plan *self, struct slice field);

// components.rs:113-116, the caller of an arm in `layout_parent`: the first use of the first definition of that arm.
static const struct component_uses_row *plan_first_caller_of_arm(void *context, uint32_t arm) {
    const struct plan *self = context;
    for (uint32_t def = 0; def < self->component_defs.count; def++) {
        if (self->component_defs.at[def].arm != arm)
            continue;
        for (uint32_t i = 0; i < self->component_uses.count; i++) {
            if (self->component_uses.at[i].def == def)
                return &self->component_uses.at[i];
        }
        return nullptr;
    }
    return nullptr;
}

// components.rs:96-109
struct u32_option plan_layout_parents(const struct plan *self, const struct nodes_row *arg1) {
    return plan_declaration_parent(self, arg1, plan_first_caller_of_arm, (void *)self);
}

// components.rs:112-117
struct u32_option plan_layout_parent(const struct plan *self, const struct nodes_row *node) {
    return plan_declaration_parent(self, node, plan_first_caller_of_arm, (void *)self);
}

// components.rs:119-138
static struct u32_option plan_declaration_parent(const struct plan *self, const struct nodes_row *node,
                                                 const struct component_uses_row *(*caller)(void *context,
                                                                                            uint32_t),
                                                 void *context) {
    struct u32_option parent = node->parent;
    struct u32_option arm = node->arm;
    while (!parent.some) {
        if (!arm.some)
            return (struct u32_option){};
        const struct regions_row *region = plan_region(self, plan_arm(self, arm.value)->region);
        // Validation requires both body and fill carriers to be roots.
        // Only a body can continue into a caller.
        if (!region->parent.some && !region->arm.some) {
            const struct component_uses_row *site = caller(context, arm.value);
            if (!site)
                return (struct u32_option){};
            parent = site->parent;
            arm = site->arm;
        } else {
            parent = region->parent;
            arm = region->arm;
        }
    }
    return parent;
}

// components.rs:282-284
bool plan_names_character(const struct plan *self) {
    return plan_pointer_has(self, TEXT("characterRange"));
}

// components.rs:287-289
bool plan_names_primary(const struct plan *self) {
    return plan_pointer_has(self, TEXT("isPrimary"));
}

// components.rs:292-300
static bool plan_pointer_has(const struct plan *self, struct slice field) {
    for (uint32_t t = 0; t < self->types.count; t++) {
        const struct types_row *ty = &self->types.at[t];
        if (!slice_is(plan_str(self, ty->name), "PointerEvent"))
            continue;
        for (uint32_t f = 0; f < ty->fields.len; f++) {
            if (slice_equal(plan_str(self, plan_field(self, ty->fields.start + f)->name), field))
                return true;
        }
    }
    return false;
}
