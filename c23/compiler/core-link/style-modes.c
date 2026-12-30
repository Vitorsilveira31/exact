// engine/core-link/src/style_modes.rs
#include "core-link.h"

LIST(modes_tuple_slot_list, struct u8_option);
LIST(modes_dials_option_list, struct dials_dialed_option);

struct modes_set_context {
    const struct plan *plan;
    struct bindings_row binding;
    const struct plan_value *value;
    struct style_roles allow_roles;
};

static struct computed_declaration_option modes_set_parse(void *context) {
    const struct modes_set_context *set = context;
    return style_set(set->plan, set->binding, set->value, set->allow_roles);
}

// The place of `declaration` in `values`, or the count of values when none is equal to it.
static uint32_t modes_known(struct computed_declaration_list values,
                            struct computed_declaration *declaration) {
    for (uint32_t i = 0; i < values.count; i++)
        if (computed_declaration_equal(&values.at[i], declaration))
            return i;
    return values.count;
}

// style_modes.rs:10-98
struct computed_declaration_option modes_vary(const struct plan *plan, struct bindings_row binding,
                                              const struct plan_value *value, struct style_roles allow_roles,
                                              struct computed_declaration declared, struct slice_list read) {
    bool token = false;
    EACH (name, read)
        if (modes_token(plan, *name).some) {
            token = true;
            break;
        }
    if (!token)
        return (struct computed_declaration_option){true, declared};
    struct modes_set_context set = {plan, binding, value, allow_roles};
    bool follows = binding.id != GENERATED_STYLE_ID_TEXT_COLOR && dials_any(plan, read);
    struct computed_declaration_list values = {};
    struct modes_dials_option_list dials = {};
    if (!follows)
        PUSH(&values, declared);
    struct modes_tuple_slot_list tuples = {};
    struct u8_list by = {};
    struct size_list all = modes_tuples(plan);
    EACH (tuple, all) {
        while (tuples.count <= *tuple)
            PUSH(&tuples, (struct u8_option){});
        uint8_t at = 0;
        if (tuples.at[*tuple].some) {
            at = tuples.at[*tuple].value;
        } else {
            if (follows) {
                struct computed_declaration_dials_dialed_option_pair_option vary =
                    dials_vary(plan, binding, value, *tuple, modes_set_parse, &set);
                if (!vary.some)
                    return (struct computed_declaration_option){};
                struct computed_declaration declaration = vary.value.first;
                struct dials_dialed_option dial = vary.value.second;
                uint32_t known = values.count;
                for (uint32_t i = 0; i < values.count; i++)
                    if (computed_declaration_equal(&values.at[i], &declaration)
                        && dials_dialed_option_equal(dials.at[i], dial)) {
                        known = i;
                        break;
                    }
                at = known;
                if (known == values.count) {
                    PUSH(&values, declaration);
                    PUSH(&dials, dial);
                }
            } else {
                struct computed_declaration_option declaration = theme_batch_at_computed_declaration_option(
                    plan, *tuple, (struct theme_batch_read){}, modes_set_parse, &set);
                if (!declaration.some)
                    return (struct computed_declaration_option){};
                uint32_t known = modes_known(values, &declaration.value);
                at = known;
                if (known == values.count)
                    PUSH(&values, declaration.value);
            }
            tuples.at[*tuple] = (struct u8_option){true, at};
        }
        PUSH(&by, at);
    }
    if (bindings_row_is_style(binding, GENERATED_STYLE_ID_TEXT_COLOR)) {
        // A text inherits its colour as a token, so that each box below reads its own mode's.
        struct slice_option raw = plan_value_as_str(value);
        if (!raw.some)
            return (struct computed_declaration_option){};
        struct u16_option row = modes_token(plan, slice_trim(raw.value));
        if (!row.some)
            return (struct computed_declaration_option){};
        bool role = false;
        EACH (v, values) {
            if (v->kind != COMPUTED_DECLARATION_SET)
                return (struct computed_declaration_option){};
            if (v->set.kind == VALUE_STYLE_VALUE_COLOR_ROLE)
                role = true;
            else if (v->set.kind != VALUE_STYLE_VALUE_COLOR && v->set.kind != VALUE_STYLE_VALUE_COLOR_PAIR)
                return (struct computed_declaration_option){};
        }
        struct computed_declaration mode = {
            .kind = COMPUTED_DECLARATION_SET,
            .set = {.kind = VALUE_STYLE_VALUE_MODE_COLOR, .mode_color = {row.value, role}}};
        return (struct computed_declaration_option){true, mode};
    }
    EACH (v, values)
        if (v->kind == COMPUTED_DECLARATION_SET || v->kind == COMPUTED_DECLARATION_INVALID
            || v->kind == COMPUTED_DECLARATION_MALFORMED_HEIGHT)
            return (struct computed_declaration_option){};
    if (follows) {
        struct dials_dialed_list dialed = {};
        for (uint32_t i = 0; i < dials.count; i++) {
            if (dials.at[i].some) {
                struct dials_dialed each = dials.at[i].value;
                each.value = (uint8_t)i;
                PUSH(&dialed, each);
            }
        }
        return (struct computed_declaration_option){true, moded_dialed(by, values, dialed)};
    }
    if (values.count == 1)
        return (struct computed_declaration_option){true, values.at[0]};
    return (struct computed_declaration_option){true, moded_declare(by, values)};
}
