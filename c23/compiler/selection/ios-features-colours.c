// apple/tool/src/build/{window_hooks,images,system_colours}.rs
#include "ios-features.h"
#include "vector.h"

static struct u8_list all_colours(void) {
    struct u8_list roles = {};
    for (unsigned role = 1; role <= UINT8_MAX; role++) {
        const struct color_role *row = roles_role_of(role - 1);
        if (row && slice_ends(row->ios, TEXT("Color")) && !slice_starts(row->ios, TEXT("@")))
            PUSH(&roles, (uint8_t)role);
    }
    return roles;
}

// engine/core-link/src/predicates.rs
static struct computed_declaration_option parse_background(void *, const struct plan *plan,
                                                            struct bindings_row binding,
                                                            const struct plan_value *value) {
    return style_parse_with_roles(plan, binding, value, (struct style_roles){.kind = STYLE_ROLES_SCENE});
}

static void collect(const struct plan *plan, const struct computed_declaration *declaration, bool *found) {
    EACH (form, computed_declaration_in_modes(declaration)) {
        if (form->kind != COMPUTED_DECLARATION_PAINT || form->paint.value.kind != PAINT_VALUE_ROLE)
            continue;
        uint8_t role = form->paint.value.role;
        const struct color_role *row = role ? roles_role_of(role - 1) : nullptr;
        if (row && !found[role] && !slice_starts(row->ios, TEXT("@"))
            && !style_fixed_role_pair(plan, row->name).some)
            found[role] = true;
    }
}

static bool collect_value(const struct plan *plan, struct bindings_row binding, struct plan_value value,
                          bool *found) {
    struct computed_declaration_option result = parse_background(nullptr, plan, binding, &value);
    if (result.some)
        collect(plan, &result.value, found);
    return result.some;
}

// An open expression can name a theme colour or return a role directly from a branch.
static void open_colours(const struct plan *plan, struct bindings_row binding, bool *found) {
    EACH (row, plan->theme)
        if (row->kind == 0 && !theme_fixed_colour(plan, row).some)
            collect_value(plan, binding, plan_value_str(plan_str(plan, row->name)), found);
    struct slice_option word = {};
    EACH (step, bytecode_dependencies(plan, plan_code_at(plan, binding.expr))) {
        if (!step->ok)
            return;
        enum opcode op = step->value.op;
        bool returned = op == OPCODE_RETURN || op == OPCODE_JUMP || op == OPCODE_DROP_LOCAL
                        || op == OPCODE_SOME;
        if (word.some && returned && roles_role(word.value).some
            && !collect_value(plan, binding, plan_value_str(word.value), found))
            return;
        word.some = op == OPCODE_STR;
        if (word.some)
            word.value = plan_str(plan, (struct str_id){(uint32_t)step->value.args.at[0]});
    }
}

static struct u8_list system_backgrounds(const struct plan *plan) {
    bool found[UINT8_MAX + 1] = {};
    struct theme_batch_guard_option guard = theme_batch_enter(plan);
    EACH (binding, plan->bindings) {
        if (!bindings_row_is_style(*binding, GENERATED_STYLE_ID_BACKGROUND_COLOR))
            continue;
        struct plan_value_option value = computed_literal_value(plan, *binding);
        if (value.some) {
            collect_value(plan, *binding, value.value, found);
            continue;
        }
        struct plan_value_computed_declaration_pair_list_option forms =
            computed_guarded_forms(STYLE_CHOICES, plan, *binding, parse_background, nullptr);
        if (forms.some) {
            EACH (form, forms.value)
                collect(plan, &form->second, found);
        } else {
            open_colours(plan, *binding, found);
        }
    }
    if (guard.some)
        theme_batch_guard_drop(&guard.value);
    struct u8_list roles = {};
    for (unsigned role = 1; role <= UINT8_MAX; role++)
        if (found[role])
            PUSH(&roles, (uint8_t)role);
    return roles;
}

void ios_feature_colours(struct ios_links *h) {
    const struct plan *plan = h->plan;
    bool reloadable = h->owner.reloadable;
    if (reloadable)
        h->vector_colours = all_colours();
    else if (!h->canvas && h->vectors)
        h->vector_colours = vector_system_colors(plan);
    h->vector_motion = !h->canvas && (reloadable || (h->vectors && vector_moves_apple(plan)));
    h->vector_loops = !h->canvas && (reloadable || (h->vectors && vector_loops_apple(plan)));
    if (!h->canvas)
        h->background_colours = reloadable ? h->vector_colours : system_backgrounds(plan);
    h->image_edges = h->images && (reloadable || ios_prop(plan, GENERATED_PROP_ID_SAFE_AREA_EXTEND));
    h->symbol_paint = h->images && (reloadable || ios_binds_style(plan, GENERATED_STYLE_ID_SYMBOL_RENDERING)
                                    || ios_binds_style(plan, GENERATED_STYLE_ID_TEXT_COLOR)
                                    || ios_binds_style(plan, GENERATED_STYLE_ID_TINT_COLOR));
}
