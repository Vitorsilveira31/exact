// engine/core-link/src/predicates.rs and engine/core-plan/src/translate.rs
#include "queries.h"

bool select_context_menus(const struct plan *plan) {
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_CONTEXTMENU)
            return true;
    return core_plan_binds_property(plan, GENERATED_PROP_ID_CONTEXT_POPOVER);
}

bool select_route_sheets(const struct plan *plan) {
    EACH (route, plan->routes)
        if (plan_sheet_stops(plan, route).count)
            return true;
    return false;
}

bool select_dialogs(const struct plan *plan) {
    return queries_dialog_commands_required(plan) || queries_needs_dialogs(plan) || select_route_sheets(plan);
}

bool select_head(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_HEAD)
            return true;
    return false;
}

bool select_invokers(const struct plan *plan) {
    return native_tables_uses_invokers(plan);
}

static struct bindings_row_option property(const struct plan *plan, const struct nodes_row *node,
                                           enum generated_prop_id id) {
    for (uint32_t i = node->bindings.len; i; i--) {
        struct bindings_row binding = plan_binding(plan, node->bindings.start + i - 1);
        if (bindings_row_is_prop(binding, id))
            return (struct bindings_row_option){true, binding};
    }
    return (struct bindings_row_option){};
}

static bool command_named(void *context, struct slice name, uint64_t arity) {
    (void)arity;
    return slice_equal(name, *(const struct slice *)context);
}

static bool calls(const struct plan *plan, struct slice name) {
    return queries_any_command(plan, command_named, &name);
}

bool select_key_routes(const struct plan *plan) {
    EACH (entry, native_tables_listeners(plan, EVENT_KIND_KEY)) {
        const struct nodes_row *node = &entry->second;
        if ((node->node_type == GENERATED_NODE_TYPE_VIEW || node->node_type == GENERATED_NODE_TYPE_CANVAS)
            && property(plan, node, GENERATED_PROP_ID_TAB_INDEX).some)
            return true;
    }
    return calls(plan, TEXT("stopPropagation"));
}

bool select_key_shortcuts(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS);
}

bool select_popovers(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_POPOVER);
}

bool select_popover_anchor(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_POSITION_ANCHOR)
           || (core_plan_binds_property(plan, GENERATED_PROP_ID_CONTEXT_POPOVER) && select_popovers(plan));
}

bool select_routes(const struct plan *plan) {
    return plan->router.some;
}

bool select_route_zoom(const struct plan *plan) {
    return select_routes(plan) && core_plan_binds_property(plan, GENERATED_PROP_ID_NAVIGATION_SOURCE);
}

bool select_status_bar_style(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_STATUS_BAR_STYLE);
}

bool select_root_settings(const struct plan *plan) {
    return plan_root_settings_required(plan);
}

static bool internal_path(struct slice url) {
    return slice_starts(url, TEXT("/")) && !slice_starts(url, TEXT("//"));
}

static bool android_window_links(const struct plan *plan) {
    EACH (node, plan->nodes) {
        struct bindings_row_option href = property(plan, node, GENERATED_PROP_ID_HREF);
        if (!href.some)
            continue;
        struct bindings_row_option target = property(plan, node, GENERATED_PROP_ID_TARGET);
        if (!target.some)
            continue;
        struct slice_option url = native_tables_literal_string(plan, href.value.expr);
        if (url.some && !internal_path(url.value))
            continue;
        struct slice_option name = native_tables_literal_string(plan, target.value.expr);
        if (!name.some || native_tables_new_window_target(name.value))
            return true;
    }
    return false;
}

bool select_android_windows(const struct plan *plan) {
    return plan->route_windows.count || calls(plan, TEXT("openWindow")) || android_window_links(plan);
}

bool select_shared_settings(const struct plan *plan) {
    return select_root_settings(plan) && select_android_windows(plan);
}

static bool link_role(struct slice word, bool implicit) {
    EACH (token, slice_split_ascii_whitespace(word))
        EACH (role, ROLES)
            if (slice_equal_ignore_case(*token, role->first))
                return slice_equal_ignore_case(*token, TEXT("link"));
    return implicit;
}

enum link_test { EXTERNAL_URL, NONEMPTY_URL, LINK_ROLE };
struct link_search {
    enum link_test test;
    bool implicit;
    bool found;
};

static void visit_word(void *context, struct slice word) {
    struct link_search *search = context;
    switch (search->test) {
    case EXTERNAL_URL:
        search->found |= word.length && !internal_path(word);
        break;
    case NONEMPTY_URL:
        search->found |= word.length != 0;
        break;
    case LINK_ROLE:
        search->found |= link_role(word, search->implicit);
        break;
    }
}

static bool may_supply(const struct plan *plan, struct bindings_row binding, enum link_test test,
                       bool implicit) {
    struct link_search search = {.test = test, .implicit = implicit};
    return !code_closed_string_words(plan, binding, visit_word, &search) || search.found;
}

bool select_hrefs(const struct plan *plan) {
    EACH (binding, plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF)
            && may_supply(plan, *binding, EXTERNAL_URL, false))
            return true;
    return false;
}

struct link_choices {
    enum opcode op;
    uint64_t id;
    struct slice words[2];
};

// code.rs tested_strings::<true> pairs aliases only when the root Boolean has settled.
static bool paired_guard(const struct plan *plan, bool root, struct link_choices *guard) {
    for (unsigned i = 0; i < 8 && guard->op == OPCODE_LOAD_DERIVE; i++) {
        if (guard->id >= plan->derives.count)
            return false;
        const struct derives_row *row = &plan->derives.at[guard->id];
        if (row->unsettled || row->owner.some || plan_type(plan, row->ty)->kind != TYPE_KIND_BOOL)
            return false;
        struct u8_list body = plan_code_at(plan, row->body);
        struct u32_option slot = bytecode_direct(body, OPCODE_LOAD_SLOT);
        if (slot.some) {
            guard->op = OPCODE_LOAD_SLOT;
            guard->id = slot.value;
            break;
        }
        struct u32_option next = bytecode_direct(body, OPCODE_LOAD_DERIVE);
        if (!next.some)
            break;
        guard->id = next.value;
    }
    if (guard->op == OPCODE_LOAD_SLOT) {
        if (guard->id >= plan->slots.count)
            return false;
        const struct slots_row *slot = &plan->slots.at[guard->id];
        return (!root || (!slot->late && !slot->owner.some))
               && plan_type(plan, slot->ty)->kind == TYPE_KIND_BOOL;
    }
    if (guard->id > UINT32_MAX)
        return false;
    struct u32_option input = display_scope_input_type(false, plan, (struct u32_option){},
                                                       guard->op, (uint32_t)guard->id, false, false);
    return input.some && plan_type(plan, input.value)->kind == TYPE_KIND_BOOL;
}

static bool link_choices(const struct plan *plan, struct bindings_row binding, struct link_choices *out) {
    struct plan_code_u32_option_pair_option settled = code_settled_expr(plan, binding, false);
    if (!settled.some)
        return false;
    struct plan_code expr = settled.value.first;
    struct u32_option ty = settled.value.second;
    struct u64_opcode_u64_triple_list_u64_pair_option decoded = domain_decode(plan_code_at(plan, expr));
    if (!decoded.some || decoded.value.first.count != 5)
        return false;
    const struct u64_opcode_u64_triple *steps = decoded.value.first.at;
    if ((steps[0].second != OPCODE_LOAD_SLOT && steps[0].second != OPCODE_LOAD_DERIVE)
        || steps[1].second != OPCODE_JUMP_IF_FALSE || steps[1].third != steps[4].first
        || steps[2].second != OPCODE_STR || steps[3].second != OPCODE_JUMP
        || steps[3].third != decoded.value.second || steps[4].second != OPCODE_STR)
        return false;
    out->op = steps[0].second;
    out->id = steps[0].third;
    if (!paired_guard(plan, ty.some || out->op == OPCODE_LOAD_DERIVE, out))
        return false;
    for (uint32_t i = 0; i < 2; i++) {
        const struct u64_opcode_u64_triple *literal = &steps[2 + 2 * i];
        if (literal->first >= UINT32_MAX - expr.offset)
            return false;
        struct slice word = plan_str(plan, (struct str_id){(uint32_t)literal->third});
        struct plan_value value = {.kind = PLAN_VALUE_STR, .str = word};
        if (ty.some && !plan_value_conforms(&value, plan, ty.value))
            return false;
        out->words[i] = word;
    }
    return true;
}

bool select_link_role(const struct plan *plan) {
    EACH (node, plan->nodes) {
        struct bindings_row_option href = property(plan, node, GENERATED_PROP_ID_HREF);
        struct bindings_row_option role = property(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
        struct link_choices urls, roles;
        if (href.some && role.some && link_choices(plan, href.value, &urls)
            && link_choices(plan, role.value, &roles) && urls.op == roles.op && urls.id == roles.id) {
            for (uint32_t i = 0; i < 2; i++)
                if (link_role(roles.words[i], urls.words[i].length != 0))
                    return true;
            continue;
        }
        bool implicit = href.some && may_supply(plan, href.value, NONEMPTY_URL, false);
        if (role.some ? may_supply(plan, role.value, LINK_ROLE, implicit) : implicit)
            return true;
    }
    return false;
}
