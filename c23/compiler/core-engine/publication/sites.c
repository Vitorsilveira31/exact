// engine/core-engine/src/publication/sites.rs
#include "../core-engine.h"

#if CORE_ENGINE_DEVELOPMENT
static struct slice colour_property(uint16_t id) {
    struct generated_style_id_option style = generated_style_id_from_bit(id);
    if (!style.some)
        return (struct slice){};
    struct slice name = generated_style_id_name(style.value);
    if (slice_is(name, "background_color"))
        return TEXT("background-color");
    if (slice_is(name, "text_color"))
        return TEXT("color");
    if (slice_is(name, "border_color"))
        return TEXT("border-color");
    if (slice_is(name, "border_top_color"))
        return TEXT("border-top-color");
    if (slice_is(name, "border_right_color"))
        return TEXT("border-right-color");
    if (slice_is(name, "border_bottom_color"))
        return TEXT("border-bottom-color");
    if (slice_is(name, "border_left_color"))
        return TEXT("border-left-color");
    return (struct slice){};
}

// border.rs:475-506
static struct u32_slice_slice_triple_list unsupported_colours(const struct plan *plan) {
    struct u32_slice_slice_triple_list out = {};
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        EACH (id, bindings_range_iter(plan->nodes.at[i].bindings)) {
            struct bindings_row binding = plan_binding(plan, *id);
            if (binding.kind != BINDING_KIND_STYLE)
                continue;
            struct slice css = colour_property(binding.id);
            if (!css.length)
                continue;
            struct u32_option literal = bytecode_direct(plan_read_code_at(plan, binding.expr).first,
                                                        OPCODE_STR);
            if (!literal.some)
                continue;
            struct slice raw = plan_str(plan, (struct str_id){literal.value});
            if (slice_starts(slice_trim_start(raw), TEXT("color(")))
                PUSH(&out, {i, css, raw});
        }
    }
    return out;
}
#endif

// sites.rs:11-170
bool publication_sites_new(struct plan *shared, struct slice_size_map _uses, struct core_plan_links links,
                           struct publication_sites *out, struct slice *error) {
    const struct plan *plan = shared;
    bool uikit = !EXACT_ANDROID && core_plan_links_uikit_scene(links);
    bool stacking = (UINT32_MAX & PAINT_ORDER) != 0 && style_selection_needs_paint_order(_uses);
    // An authored test carries `visibility`, so the node keeps its kind while hidden.
    bool hidden_text = (UINT32_MAX & links.property_mask & HIDDEN_TEXT) != 0 && visibility_selected(_uses)
#if EXACT_CORE_PRODUCT
        ;
#else
                       && !core_plan_links_authored(&links);
#endif
    struct u32_list order = {};
    if (core_plan_links_mounts_scene(&links))
        order = translate_mount_order(plan, links.regions);
    struct scene_kind_sites_site_pair_list authored = {};
    struct slot_id_list roots = {};
    EACH (id, order) {
        struct sites_site s = sites_site_with_styles(plan, *id, nullptr, links.clips);
        if (s.root)
            PUSH(&roots, slot_id_initial(authored.count));
        struct scene_kind_sites_site_pair kind = {};
        struct core_fault kind_error = {};
        if (!publication_sites_kind(plan, s, nullptr, hidden_text, &kind, &kind_error)) {
            *error = helpers_fault(kind_error);
            return false;
        }
        PUSH(&authored, kind);
    }
    bool focus_bubbles = slice_size_map_has(_uses, TEXT("handlers.event.focusin"))
                         || slice_size_map_has(_uses, TEXT("handlers.event.focusout"));
#if EXACT_NATIVE
    bool navigation = slice_size_map_has(_uses, TEXT("prop.navigationKey"))
                      || slice_size_map_has(_uses, TEXT("prop.navigationBar"))
                      || slice_size_map_has(_uses, TEXT("prop.navigationScroll"));
    bool snap = links.native && links.native->snap
                && (slice_size_map_has(_uses, TEXT("style.scroll_snap_type"))
                    || slice_size_map_has(_uses, TEXT("style.scroll_snap_align")));
    bool snap_spacing = false;
    if (snap) {
        EACH (e, _uses)
            if (slice_starts(e->key, TEXT("style.scroll_margin_"))
                || slice_starts(e->key, TEXT("style.scroll_padding_"))) {
                snap_spacing = true;
                break;
            }
    }
    struct u16_option moves = {};
    if (PUBLICATION_SITES_MOVES && !snap && sites_computes_translate(plan))
        moves = (struct u16_option){true, GENERATED_STYLE_ID_TRANSLATE};
    struct u32_presentation_presentation_pair_list presentation = {};
    if (links.native && links.native->presentation)
        presentation = links.native->presentation(plan, links.styles ? links.styles->parse : nullptr);
#endif
    struct accents_option accents = accents_new(plan, links);
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_LINUX)
    struct u32_scene_kind_sites_site_pair_option_map *repeated =
        plan->regions.count ? NEW(struct u32_scene_kind_sites_site_pair_option_map) : nullptr;
#endif
    struct publication_sites sites = {
        .authored = authored,
        .clips = links.clips,
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_LINUX)
        .repeated = repeated,
#endif
        .columns = links.columns,
#if EXACT_INLINE_ATOMS
        .atoms = core_engine_atoms_reader_new(links.columns),
#endif
#if EXACT_NATIVE
        .native = links.native,
        .presentation = presentation,
#endif
        .roots = roots,
        .root_font = (UINT32_MAX & ROOT_FONT) != 0 && core_plan_sets_root_font(_uses),
        .hidden_text = hidden_text,
        .stacking = stacking,
        .stacking_written = NEW(uint64_t),
        .plan = SHARE(shared),
#if CORE_ENGINE_DEVELOPMENT
        .unsupported_colours = unsupported_colours(plan),
#endif
        .uikit = uikit,
#if EXACT_DYNAMIC_SLIDER_TEXT
        .slider_text = ((EXACT_SLIDER_TEXT || uikit) && sites_needs_slider_text(plan))
                       || ((EXACT_OWN_SPINBUTTON || uikit) && sites_own_spinbutton(plan)),
#endif
#if EXACT_CANVAS_IMAGES
        .portable_symbols = false,
#endif
#if EXACT_NATIVE
        .navigation = navigation,
        .drawn_bars = links.native && links.native->preview,
        .modal_back = EXACT_INVOKERS && slice_size_map_has(_uses, TEXT("prop.commandfor"))
                      && queries_modal_back_required(plan),
#endif
#if EXACT_NATIVE && EXACT_INVOKERS
        .invokers = native_tables_uses_invokers(plan),
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
        .history_policy = slice_size_map_has(_uses, TEXT("prop.navigationHistory")),
#endif
#if EXACT_NATIVE
        .dialogs = (UINT32_MAX & PROPERTY_WORDS) != 0 && native_needs_dialogs(plan),
        .native_views = slice_size_map_has(_uses, TEXT("node.NativeView")),
        .selectable_paragraphs = core_plan_links_publishes_selectable_text(&links, plan, _uses),
#endif
        .focus_bubbles = focus_bubbles,
#if EXACT_NATIVE
        .field_policy = focus_bubbles || slice_size_map_has(_uses, TEXT("handlers.event.submit"))
                        || slice_size_map_has(_uses, TEXT("handlers.event.focus"))
                        || slice_size_map_has(_uses, TEXT("handlers.event.blur")),
#endif
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
        .key_capture = slice_size_map_has(_uses, TEXT("handlers.event.keycapture")),
        .key_release = slice_size_map_has(_uses, TEXT("handlers.event.keyup")),
        .bubbling_keys = code_bubbling_keys(plan),
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
        .pointer = carried_uses_pointer(_uses),
#endif
        .accents = accents.some ? BOX(accents.value) : nullptr,
#if EXACT_NATIVE
        .moves = moves,
        .snap = snap,
        .snap_spacing = snap_spacing,
        .reorder = carried_uses_reorder(_uses),
        .refresh = slice_size_map_has(_uses, TEXT("handlers.event.refresh"))
                   || slice_size_map_has(_uses, TEXT("prop.refreshing")),
#endif
    };
#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
    struct looks_option looks = links.styles ? looks_new(plan, links.styles->parse) : (struct looks_option){};
    sites.hovers = looks.some ? BOX(looks.value) : nullptr;
#endif
    *out = sites;
    return true;
}

#if EXACT_ATOM_PRESS
// sites.rs:172-175
bool publication_sites_hears_atoms(struct publication_sites *self, struct sites_site site) {
    struct nodes_row node = plan_node(self->plan, site.declaration);
    return sites_handles(self->plan, &node, EVENT_KIND_ATOMPRESS);
}
#endif

// sites.rs:180-220
bool publication_sites_kind(const struct plan *plan, struct sites_site s, const struct text_node *row,
                            bool hidden_text, struct scene_kind_sites_site_pair *out,
                            struct core_fault *error) {
    struct core_fault missing = {.kind = CORE_FAULT_INVALID_PLAN};
    struct generated_node_type_option ty_option = generated_node_type_from_wire(s.node_type);
    if (!ty_option.some) {
        *error = missing;
        return false;
    }
    enum generated_node_type ty = ty_option.value;
    if ((UINT32_MAX & HIDDEN_TEXT) != 0 && hidden_text
        && (ty == GENERATED_NODE_TYPE_TEXT || ty == GENERATED_NODE_TYPE_VIEW)
        && visibility_at(plan, s.declaration)) {
        s.hidden = true;
        *out = (struct scene_kind_sites_site_pair){SCENE_KIND_BOX, s};
        return true;
    }
    // A plan that sets no property word authors no control type and no accessibility
    // role, so its nodes keep the implicit roles of their kinds and a product of one
    // links no table of control kinds. Admission refuses a bare `Control` on
    // `layout.control-metrics`; the native button it admits requires a `type` binding,
    // which is a property word.
    struct control_kind_option control = {};
    if (ty != GENERATED_NODE_TYPE_CONTROL) {
        // A host without the system's colour picker keeps the text field.
        if (COLOR_WELLS && ty == GENERATED_NODE_TYPE_TEXT_INPUT) {
            struct slice_option type = sites_site_control(&s, plan);
            if (type.some && slice_is(type.value, "color"))
                control = (struct control_kind_option){true, CONTROL_KIND_COLOR};
        }
    } else if ((UINT32_MAX & PROPERTY_WORDS) != 0) {
        struct slice_option role = {};
        struct slice_option value = {};
        if (row && !properties_properties_owned(&row->properties, STRING_PROPERTY_ROLE_TOKENS, &role, error))
            return false;
        if (row && !properties_properties_owned(&row->properties, STRING_PROPERTY_VALUE, &value, error))
            return false;
        control = control_kind_from_parts(ty, sites_site_control(&s, plan), role, value.some);
    } else {
        control = (struct control_kind_option){true, UNNAMED_CONTROL};
    }
    struct scene_kind_option kind = scene_kind_of_schema(ty, control);
    if (!kind.some && (ty == GENERATED_NODE_TYPE_IMAGE || ty == GENERATED_NODE_TYPE_HEAD))
        kind = (struct scene_kind_option){true, SCENE_KIND_BOX};
    if (!kind.some) {
        *error = missing;
        return false;
    }
    *out = (struct scene_kind_sites_site_pair){kind.value, s};
    return true;
}

// sites.rs:222-224
struct slice_option publication_sites_control(struct publication_sites *self, struct sites_site site) {
    return sites_site_control(&site, self->plan);
}

// sites.rs:226-231
bool publication_sites_button_caption(struct publication_sites *self, const struct core_session *core,
                                      const struct text_node *row) {
    if (!row->layout.some || !row->layout.value.parent.some)
        return false;
    struct scene_kind_sites_site_pair_option parent =
        publication_sites_site(self, core, row->layout.value.parent.value);
    return parent.some && parent.value.first == SCENE_KIND_BUTTON;
}

// sites.rs:234-257
struct tint_option publication_sites_image_paint(struct publication_sites *self,
                                                 const struct core_session *core, const struct text_node *row,
                                                 uint32_t kind, struct u32_x2_option ink,
                                                 struct tint_option tint) {
    if (kind != 2)
        return tint;
    bool caption = publication_sites_button_caption(self, core, row);
    // Only a native button face accepts a symbol tint. With no tint,
    // leave the template image to the control, including its pressed state.
    if (caption && !(tint.some && tint.value.kind == TINT_CURRENT))
        return tint;
    if (row->layout.some && text_presentation_role_ink(row->layout.value.text) && ink.some)
        return (struct tint_option){true, {.kind = TINT_ROLE, .role = (uint8_t)row->layout.value.color}};
    if (!ink.some)
        return (struct tint_option){};
    return (struct tint_option){true, {.kind = TINT_PAIR, .pair = ink.value}};
}

// sites.rs:259-261
struct scene_kind_sites_site_pair_option publication_sites_authored(struct publication_sites *self,
                                                                    struct slot_id id) {
    if (id.slot >= self->authored.count)
        return (struct scene_kind_sites_site_pair_option){};
    return (struct scene_kind_sites_site_pair_option){true, self->authored.at[id.slot]};
}

// sites.rs:262-265
struct scene_kind_sites_site_pair_option publication_sites_site(struct publication_sites *self,
                                                                const struct core_session *core,
                                                                struct slot_id id) {
    struct scene_kind_sites_site_pair_option found = publication_sites_authored(self, id);
    if (found.some)
        return found;
    struct u32_option declaration = core_session_declaration(core, id);
    if (!declaration.some)
        return (struct scene_kind_sites_site_pair_option){};
    return publication_sites_repeated_site(self, declaration.value);
}
