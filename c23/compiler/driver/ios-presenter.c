// apple/tool/src/admit.rs and apple/stamp/src/classify/nodes.rs
#include "ios-presenter.h"

// Only a branch fixed at publication removes a site from UIKit admission.
static bool excluded_arm(const struct plan *plan, const struct regions_row *region, uint32_t arm) {
    if (region->kind != REGION_KIND_WHEN)
        return false;
    struct u32_option id = bytecode_direct(plan_code_at(plan, region->subject), OPCODE_LOAD_DERIVE);
    if (!id.some)
        return false;
    const struct derives_row *guard = plan_derive(plan, id.value);
    if (!slice_in(plan_str(plan, guard->name), "#app-data-guard-false", "#app-data-guard-true"))
        return false;
    struct u8_list body = plan_code_at(plan, guard->body);
    return body.count == 3 && body.at[0] == OPCODE_BOOL && body.at[2] == OPCODE_RETURN
           && arm - region->arms.start != (body.at[1] == 0);
}

bool ios_inactive_site(const struct plan *plan, uint32_t id) {
    struct u32_option parent = {true, id}, arm = {};
    for (size_t n = 0; n <= (size_t)plan->nodes.count + plan->arms.count; n++) {
        if (parent.some) {
            struct nodes_row node = plan_node(plan, parent.value);
            parent = node.parent;
            arm = node.arm;
        } else if (arm.some) {
            const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
            if (excluded_arm(plan, region, arm.value))
                return true;
            parent = region->parent;
            arm = region->arm;
        } else {
            break;
        }
    }
    return false;
}

static bool leaf(void *context, uint32_t id) {
    return mounts_leaf_test(context, id);
}

struct overflow_words {
    bool seen, scrolls;
};

static void overflow_word(void *context, struct slice word) {
    struct overflow_words *words = context;
    words->seen = true;
    words->scrolls |= !slice_in(word, "visible", "hidden", "clip");
}

static bool scrolls(const struct plan *plan, const struct nodes_row *node) {
    if (generated_node_type_scrolls_by_default(node->node_type))
        return true;
    EACH (b, sites_node_bindings(plan, node)) {
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_X)
            || bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_Y)) {
            struct overflow_words words = {};
            if (!code_closed_string_words(plan, *b, overflow_word, &words) || !words.seen || words.scrolls)
                return true;
        }
    }
    return false;
}

static bool progressive(void *, struct slice word) {
    return slice_is(word, "progressive-blur");
}

static bool blurred(const struct plan *plan, struct bindings_row binding) {
    return bindings_row_is_prop(binding, GENERATED_PROP_ID_BACKGROUND_MATERIAL)
           && !paint_values_literal_none(plan, binding)
           && predicates_any_word(plan, binding, progressive, nullptr);
}

// As in Role::authored, the first recognized token wins in an ARIA fallback list.
static void spinbutton_role(void *context, struct slice raw) {
    if (raw.length < sizeof("spinbutton") - 1)
        return;
    EACH (token, slice_split_ascii_whitespace(raw)) {
        if (slice_equal_ignore_case(*token, TEXT("spinbutton"))) {
            *(bool *)context = true;
            return;
        }
        if (slice_equal_ignore_case(*token, TEXT("presentation")) || slice_equal_ignore_case(*token, TEXT("img")))
            return;
        EACH (name, slice_split_ascii_whitespace(SCENE_ROLE_SPELLINGS))
            if (slice_equal_ignore_case(*token, *name))
                return;
    }
}

static bool unpresented_spinbutton(const struct plan *plan, const struct nodes_row *node) {
    if ((node->node_type != GENERATED_NODE_TYPE_VIEW && node->node_type != GENERATED_NODE_TYPE_SCROLL_VIEW)
        || sites_hosts_spinbutton(plan, node))
        return false;
    const struct bindings_row *role = nullptr;
    EACH (b, sites_node_bindings(plan, node))
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
            role = b;
    bool spinbutton = false;
    if (role)
        code_closed_string_words(plan, *role, spinbutton_role, &spinbutton);
    return spinbutton;
}

// Only a plain view can host a UIKit menu or request the side of an
// anchored panel. Look at both the root and the rows UIKit groups into it.
static bool menu_root(const struct plan *plan, const struct nodes_row *node) {
    struct slice_option role = sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    struct slice_option mode = sites_literal_text(plan, node, GENERATED_PROP_ID_POPOVER);
    return role.some && slice_is(role.value, "menu") && mode.some && slice_is(mode.value, "auto")
           && sites_literal_text(plan, node, GENERATED_PROP_ID_ID).some;
}

static bool menu_row(const struct plan *plan, const struct nodes_row *node) {
    if (!node->parent.some || node->handlers.len)
        return false;
    struct nodes_row owner = plan_node(plan, node->parent.value);
    if (!menu_root(plan, &owner))
        return false;
    struct slice_option role = sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    if (role.some)
        return slice_in(role.value, "group", "separator");
    struct slice_option tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
    return tag.some && slice_is(tag.value, "hr");
}

static bool panel_opens(const struct plan *plan, const struct nodes_row *node) {
    struct slice_option name = sites_literal_text(plan, node, GENERATED_PROP_ID_ID);
    struct slice_option mode = sites_literal_text(plan, node, GENERATED_PROP_ID_POPOVER);
    struct slice_option role = sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    if (!name.some || !name.value.length || !mode.some || !native_tables_uikit_panel_mode(mode.value)
        || (role.some && !native_tables_uikit_panel_role(role.value)))
        return false;
    struct panel_command_list_option commands = native_tables_panel_commands(plan, false);
    if (!commands.some)
        return false;
    bool opens = false;
    EACH (cmd, commands.value)
        opens |= cmd->opens && slice_equal(cmd->target, name.value);
    uint32_t uses = 0;
    EACH (other, plan->nodes) {
        struct slice_option id = sites_literal_text(plan, other, GENERATED_PROP_ID_ID);
        if (id.some && slice_equal(id.value, name.value) && ++uses > 1)
            return false;
        struct slice_option target = sites_literal_text(plan, other, GENERATED_PROP_ID_POPOVERTARGET);
        if (target.some && slice_equal(target.value, name.value)) {
            struct slice_option action = sites_literal_text(plan, other, GENERATED_PROP_ID_POPOVERTARGETACTION);
            opens |= !action.some || slice_in(action.value, "show", "toggle");
        }
        struct slice_option command = sites_literal_text(plan, other, GENERATED_PROP_ID_COMMAND);
        if (command.some && native_tables_is_popover_command(command.value)
            && !slice_equal_ignore_case(command.value, TEXT("hide-popover"))) {
            struct slice_option receiver = sites_literal_text(plan, other, GENERATED_PROP_ID_COMMANDFOR);
            opens |= receiver.some && slice_equal(receiver.value, name.value);
        }
    }
    return opens;
}

// A scroll container can interrupt text selection and inherited visibility on
// descendants. Compare all affected sites, including those outside the batch.
static bool style_refusal(struct style_opt_outs *opts, uint32_t id, struct nodes_row node,
                          struct bindings_row binding) {
    const struct plan *plan = opts->mounts.plan;
    if (visibility_declaration(binding))
        return !mounts_mounts_hidden_content(&opts->mounts, leaf, (void *)plan, id);
    if (bindings_row_is_style(binding, GENERATED_STYLE_ID_POSITION_AREA))
        return node.node_type != GENERATED_NODE_TYPE_VIEW || !(menu_root(plan, &node) || panel_opens(plan, &node));
    if (style_selection_selection_binding(plan, binding))
        return !style_selection_selectable_group(plan, id, binding, leaf, (void *)plan)
               && !style_selection_selectable_text(plan, id, ADMISSION_HOST_UI_KIT);
    struct bool_option excluded = style_opt_outs_for_node(opts, node, binding);
    return excluded.some && !excluded.value;
}

// The caller compares two inspections of the same plan, changing only View
// and ScrollView. Manifest and provider findings do not vary between them.
struct slice_list ios_scroll_refusals(const struct plan *plan, const struct source_map *map, bool linked) {
    struct slice_list findings = {};
    if (!map || !map->sites || !map->sites->scroll_boxes.count)
        return findings;
    struct component_cache cache = {};
    struct style_opt_outs opts = style_opt_outs_new(mounts_mounts_new(plan, &cache), ADMISSION_HOST_UI_KIT);
    if (!linked) {
        struct slice error = {};
        if (!decorations_check_decorations(plan, ADMISSION_HOST_UI_KIT, &error))
            PUSH(&findings, error);
    }
    bool named = false;
    EACH (word, plan->strings)
        named |= slice_is(*word, "progressive-blur");
    for (uint32_t id = 0; id < plan->nodes.count; id++) {
        struct nodes_row node = plan_node(plan, id);
        bool faded = false;
        EACH (binding, sites_node_bindings(plan, &node)) {
            faded |= named && blurred(plan, *binding);
            if (binding->kind == BINDING_KIND_STYLE && style_refusal(&opts, id, node, *binding)
                && !ios_inactive_site(plan, id))
                PUSH(&findings, format("style.{}@{}", generated_style_id_name(binding->id), id));
        }
        if (faded && scrolls(plan, &node) && !ios_inactive_site(plan, id))
            PUSH(&findings, format("host.ios.progressive-blur@{}", id));
        if (node.node_type == GENERATED_NODE_TYPE_SCROLL_VIEW && (menu_root(plan, &node) || menu_row(plan, &node))
            && !ios_inactive_site(plan, id))
            PUSH(&findings, format("host.ios.unpresented-popover@{}", id));
        if (unpresented_spinbutton(plan, &node) && !ios_inactive_site(plan, id))
            PUSH(&findings, format("host.ios.unpresented-role.spinbutton@{}", id));
    }
    return findings;
}
