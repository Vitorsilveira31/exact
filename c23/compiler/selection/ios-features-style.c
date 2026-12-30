// apple/tool/src/selection.rs and build/swift_link.rs
#include "ios-features.h"
#include "active.h"

bool predicates_word_binding_active(const struct plan *, struct bindings_row, bool (*)(struct slice));

static bool in_table(struct json table, const char *key, struct slice word) {
    struct json *items = json_get(&table, slice_of(key));
    if (items && items->kind == JSON_ARRAY)
        EACH (item, items->array)
            if (item->kind == JSON_STRING && slice_equal(item->string, word))
                return true;
    return false;
}

static void access_roles(struct json scene, struct slice_set *names, struct slice_set *states) {
    struct json roles = json_member(&scene, TEXT("roles"));
    if (roles.kind == JSON_ARRAY) {
        EACH (role, roles.array) {
            struct json ui = json_member(role, TEXT("uikit"));
            struct json feature = json_member(&ui, TEXT("feature"));
            struct json name = json_member(role, TEXT("name"));
            if (feature.kind != JSON_STRING || !slice_is(feature.string, "accessibility") || name.kind != JSON_STRING)
                continue;
            slice_set_add(names, name.string);
            struct json aliases = json_member(role, TEXT("aliases"));
            if (aliases.kind == JSON_ARRAY)
                EACH (alias, aliases.array)
                    if (alias->kind == JSON_STRING)
                        slice_set_add(names, alias->string);
        }
    }
    struct json keys = json_member(&scene, TEXT("states"));
    if (keys.kind == JSON_ARRAY)
        EACH (state, keys.array) {
            struct json prop = json_member(state, TEXT("prop"));
            if (prop.kind == JSON_STRING)
                slice_set_add(states, prop.string);
        }
}

static bool named_role(const struct plan *p, struct bindings_row b, struct slice_set roles) {
    EACH (step, bytecode_instructions_of(plan_code_at(p, b.expr))) {
        if (!step->ok)
            return true;
        struct bytecode_instruction instruction = step->value;
        switch (instruction.op) {
        case OPCODE_STR: {
            struct slice text = plan_str(p, (struct str_id){(uint32_t)instruction.args.at[0]});
            EACH (word, slice_split_ascii_whitespace(text))
                if (slice_set_has(roles, slice_ascii_lower(*word)))
                    return true;
            break;
        }
        case OPCODE_BOOL:
        case OPCODE_NUMBER:
        case OPCODE_RETURN:
            break;
        default:
            return true;
        }
    }
    return false;
}

static bool shadowless(void *context, struct plan_value value) {
    (void)context;
    if ((value.kind == PLAN_VALUE_OPTION && !value.option) || style_unsets(GENERATED_STYLE_ID_FILTER, &value))
        return true;
    struct slice_option css = plan_value_as_str(&value);
    if (!css.some)
        return false;
    struct filter_list_option filters = filter_list_parse(css.value);
    if (!filters.some)
        return false;
    EACH (item, filters.value.value)
        if (item->kind == FILTER_FN_DROP_SHADOW)
            return false;
    return true;
}

static bool material_name(struct slice name) {
    return generated_material(name).some;
}

static bool active_material(const struct plan *p, struct bindings_row b, bool button) {
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_GLASS_TINT))
        return !button && predicates_word_binding_active(p, b, active_text);
    if (bindings_row_is_prop(b, GENERATED_PROP_ID_BACKGROUND_MATERIAL))
        return predicates_word_binding_active(p, b, material_name);
    bool group = bindings_row_is_prop(b, GENERATED_PROP_ID_GLASS_GROUP);
    if ((!group && !bindings_row_is_prop(b, GENERATED_PROP_ID_GLASS_INTERACTIVE)) || paint_values_literal_none(p, b))
        return false;
    struct plan_value_option value = computed_literal_value(p, b);
    if (!value.some)
        return true;
    if (group)
        return value.value.kind == PLAN_VALUE_NUMBER && isfinite(value.value.number);
    return plan_value_as_bool(&value.value).value;
}

static bool edge_hidden(struct slice word) {
    struct u8_option bits = safe_area_edges_bits(word);
    return bits.some && bits.value;
}

static bool edge_effect(struct slice word) {
    struct u16_option effect = scroll_edge_effect_parse_style(word);
    return effect.some && effect.value;
}

static struct computed_declaration_option parse_layers(const struct plan *plan, struct bindings_row binding,
                                                 const struct plan_value *value) {
    return style_parse_in_column(plan, binding, value, METRICS_COLUMN_IOS);
}

static bool paint_style(struct slice name) {
    return slice_in(name, "background_color", "background_image") || slice_starts(name, TEXT("border_"));
}

// UIKit owns the view transform for a presentation policy. An SVG child uses the vector renderer.
static bool box_transform(const struct plan *p, const struct nodes_row *node) {
    if (sites_svg_part(node))
        return false;
    bool turn = false, scale = false;
    EACH (binding, sites_node_bindings(p, node)) {
        if (presentation_resolves_policy(*binding) && !bindings_row_is_style(*binding, GENERATED_STYLE_ID_SCROLL_BEHAVIOR))
            return true;
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_ROTATE)) {
            struct angles_option angle = presentation_angles(p, *binding, false);
            turn = !angle.some || angle.value != ANGLES_STILL;
        } else if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_SCALE)
                   && node->node_type != GENERATED_NODE_TYPE_SVG) {
            struct plan_value_option value = computed_literal_value(p, *binding);
            scale = !value.some || value.value.kind != PLAN_VALUE_NUMBER || (float)value.value.number != 1;
        }
    }
    if (!turn && !scale)
        return false;
    struct dataset_key_option owner = presentation_gesture_owner(p, node);
    return !owner.some || owner.value != DATASET_KEY_PRESENT;
}

static void scan_word(void *context, struct slice value) {
    struct ios_scan *scan = context;
    scan->inset_reads |= slice_in(value, "-exact-grouped-section-top-first", "-exact-grouped-section-top");
    scan->view_regions |= slice_contains(value, TEXT("--exact-layout-margins-"))
        || slice_contains(value, TEXT("--exact-readable-content-"));
}

static void style_bindings(struct ios_links *h, struct ios_scan *scan) {
    const struct plan *p = h->plan;
    struct slice_set roles = {}, states = {};
    access_roles(scan->scene, &roles, &states);
    struct json groups = json_member(&scan->scene, TEXT("native_style_groups"));
    struct theme_scope scope = {};
    if (p->theme.count)
        scope = theme_batch_bind(p);
    EACH (binding, p->bindings) {
        struct bindings_row b = *binding;
        if (b.kind == BINDING_KIND_PROP) {
            struct generated_prop_id_option prop = generated_prop_id_from_wire(b.id);
            if (!prop.some)
                continue;
            struct slice field = generated_prop_id_name(prop.value);
            scan->native_props |= in_table(scan->scene, "native_props", field);
            scan->role_accessibility |= slice_set_has(states, field);
            if (prop.value == GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
                scan->role_accessibility |= named_role(p, b, roles);
            continue;
        }
        struct generated_style_id_option style = bindings_row_style_id(b);
        if (!style.some)
            continue;
        struct slice name = generated_style_id_name(style.value);
        struct json group = json_member(&groups, name);
        if (group.kind == JSON_STRING) {
            scan->native_fields |= slice_is(group.string, "fields");
            h->colour_scopes |= slice_is(group.string, "colour_scope");
            h->visual_effects |= slice_is(group.string, "effects");
            h->snap |= slice_is(group.string, "snap");
        }
        struct paint_field_option paint = paint_field(name);
        scan->timeline |= paint.some && paint_field_is_timeline(paint.value);
        if (!visibility_declaration(b)
            && (style.value != GENERATED_STYLE_ID_USER_SELECT || style_selection_selection_binding(p, b))) {
            scan->paint |= paint_style(name);
            scan->view_style |= (!generated_style_id_affects_layout(style.value)
                   && !slice_in(name, "outline_style", "position_area", "scroll_behavior"))
                || slice_starts(name, TEXT("border_")) || slice_in(name, "order", "overflow_x", "overflow_y");
        }
        code_closed_words(p, b, scan_word, scan);
        h->middle_ellipsis |= sites_cuts_middle(p, b);
        h->line_room |= sites_gaps_lines(p, b);
        if (style.value == GENERATED_STYLE_ID_FILTER)
            h->alpha_shadow |= !code_binding_closed_values_with(LINKS_GUARD_CALLS, p, b, true, shadowless, nullptr);
        if (style.value == GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT_HIDDEN)
            h->scroll_edge |= predicates_word_binding_active(p, b, edge_hidden);
        if (style.value == GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT)
            h->scroll_edge |= predicates_word_binding_active(p, b, edge_effect);
        if (active_binding(p, b, GENERATED_STYLE_ID_BACKGROUND_IMAGE))
            h->background_layers |= gradients_paints_layers(p, b, parse_layers);
    }
    if (p->theme.count)
        theme_scope_drop(&scope);
}

static void node_styles(struct ios_links *h, struct ios_scan *scan) {
    const struct plan *p = h->plan;
    struct json rules = json_member(&scan->scene, TEXT("uikit_styles"));
    struct u32_set parents = {};
    EACH (node, p->nodes)
        if (node->parent.some)
            u32_set_add(&parents, node->parent.value);
    EACH (parent, sites_mount_parents(p))
        u32_set_add(&parents, *parent);
    EACH (node, p->nodes) {
        uint32_t site = (uint32_t)(node - p->nodes.at);
        h->uses_transform |= box_transform(p, node);
        bool heading = ios_has_prop(p, node, GENERATED_PROP_ID_ACCESSIBILITY_HEADING_LEVEL);
        bool container = u32_set_has(parents, site);
        struct scene_kind_option kind = ios_native_kind(p, node);
        bool button = kind.some && kind.value == SCENE_KIND_BUTTON;
        bool paints = false, opacity = false;
        if (node->node_type == GENERATED_NODE_TYPE_TEXT && ios_has_prop(p, node, GENERATED_PROP_ID_MARKUP)) {
            struct slice_option mode = ios_literal(p, node, GENERATED_PROP_ID_MARKUP);
            scan->markdown_labels |= !mode.some || slice_equal_ignore_case(mode.value, TEXT("markdown"));
        }
        if (node->node_type == GENERATED_NODE_TYPE_PRESSABLE)
            scan->disabled |= ios_has_prop(p, node, GENERATED_PROP_ID_DISABLED);
        if (container)
            scan->material_container |= ios_has_prop(p, node, GENERATED_PROP_ID_BACKGROUND_MATERIAL)
                || ios_has_prop(p, node, GENERATED_PROP_ID_GLASS_GROUP);
        EACH (binding, sites_node_bindings(p, node)) {
            h->material |= active_material(p, *binding, button);
            if (code_selected_press_cue(p, *binding, UINT32_MAX))
                h->press_haptics |= node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT
                    || node->node_type == GENERATED_NODE_TYPE_PRESSABLE || button
                    || (kind.some && kind.value == SCENE_KIND_SELECT) || code_has_press_action(p, node);
            struct generated_style_id_option style = bindings_row_style_id(*binding);
            if (!style.some)
                continue;
            struct slice name = generated_style_id_name(style.value);
            paints |= paint_style(name);
            opacity |= style.value == GENERATED_STYLE_ID_OPACITY;
            if (style.value == GENERATED_STYLE_ID_POSITION_TYPE) {
                struct slice_option pos = native_tables_literal_string(p, binding->expr);
                h->pinned_headers |= (!pos.some || slice_is(pos.value, "sticky")) && sites_site_section_header(p, site);
                h->moving_mounts |= container && (!pos.some || slice_is(pos.value, "absolute"));
            }
            if (!heading || binding->written || !in_table(rules, "heading", name)) {
                h->typography |= in_table(rules, "typography", name);
                scan->text_style |= in_table(rules, "styled", name);
            }
        }
        h->group_opacity |= container && paints && opacity;
        h->moving_mounts |= container && node->arm.some;
    }
}

void ios_feature_style(struct ios_links *h, struct ios_scan *scan) {
    const struct plan *p = h->plan;
    style_bindings(h, scan);
    node_styles(h, scan);
    h->visual_effects |= scan->disabled || ios_prop(p, GENERATED_PROP_ID_DISABLED_STYLED);
    h->colour_scopes |= h->modal_sheets && presentation_has_grouped_rows(p);
    h->selected_labels = !h->canvas && select_text_selection(p) && style_selection_uses_selection_group(p, true);
    h->progressive_blur = !h->canvas && select_backdrop_blur(p);
    h->foreground_blur = select_image_blur(p);
    h->alpha_shadow = !h->canvas && (h->alpha_shadow || has_active_style(p, GENERATED_STYLE_ID_TEXT_SHADOW));
    h->box_shadow = !h->canvas && (h->alpha_shadow || select_box_shadows(p));
    h->group_opacity |= scan->disabled || (h->alpha_shadow && scan->paint);
    h->uses_transform |= select_transforms(p) || select_pan(p);
    h->transform = !h->canvas && h->uses_transform;
    h->scroll_edge &= !h->canvas;
    h->motion = !h->canvas && (select_keyframes(p) || select_press_feedback(p));
    h->scroll_timelines = h->motion && ios_binds_style(p, GENERATED_STYLE_ID_ANIMATION_TIMELINE);
    h->drag_timelines = h->scroll_timelines && select_drag_timelines(p);
    h->refresh = !h->canvas && select_pull_refresh(p);
    h->first_section_top = scan->inset_reads;
}
