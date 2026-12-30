// engine/core-engine/src/publication.rs
#include "core-engine.h"

#if EXACT_NATIVE && EXACT_LIST_SELECTION
static struct u32_option publication_sites_list_selection(const struct publication_sites *self,
                                                           uint32_t declaration) {
    if (!(self->uikit || EXACT_HOST_APPKIT) || declaration == VIEW)
        return (struct u32_option){};
    struct nodes_row list = plan_node(self->plan, declaration);
    return lists_selection(self->plan, &list);
}

static bool publication_sites_selection_row(struct publication_sites *self, const struct core_session *core,
                                            struct slot_id id) {
    struct layout_output_option row = core_session_layout_output(core, id);
    if (!row.some || !row.value.parent.some)
        return false;
    struct slot_id wrapper = row.value.parent.value;
    struct u32_option declaration = core_session_declaration(core, wrapper);
    if (!declaration.some || declaration.value != VIEW)
        return false;
    struct layout_output_option view = core_session_layout_output(core, wrapper);
    if (!view.some || !view.value.parent.some)
        return false;
    struct scene_kind_sites_site_pair_option list = publication_sites_site(self, core, view.value.parent.value);
    return list.some && publication_sites_list_selection(self, list.value.second.declaration).some;
}
#endif

// The table of a scene side, which `publication_side` and `publication_insert` take with the row.
static const struct side *row_table_side(enum scene_table table) {
    EACH_SIDE(side)
    if (side->table == table)
        return side;
    UNREACHABLE("scene table without a side");
}

// Whether an authored boolean column of the row is set.
static bool row_flag(struct set *set, enum generated_prop_id id) {
    const struct columns_value *value = set ? set->get(set->self, id) : nullptr;
    return value && value->kind == COLUMNS_VALUE_BOOL && value->bool_;
}

#if EXACT_NATIVE && (EXACT_SLIDER_TEXT || EXACT_DYNAMIC_SLIDER_TEXT)
// A column's text, or nothing when it is absent or empty.
static const struct scene_delta_text *row_written(struct set *set, enum generated_prop_id id) {
    const struct scene_delta_text *text = carried_column_text(set, id);
    return text && scene_delta_text_len(text) ? text : nullptr;
}
#endif

#if EXACT_NATIVE
// A column's text, or the empty text when it is absent.
static struct slice row_text_or_empty(struct set *set, enum generated_prop_id id) {
    const struct scene_delta_text *text = carried_column_text(set, id);
    struct slice out = {};
    struct core_fault error;
    if (text && scene_delta_text_try_string(text, &out, &error))
        return out;
    return (struct slice){};
}
#endif

#if EXACT_CANVAS_IMAGES
static struct slice identity_symbol(struct slice name) {
    return name;
}
#endif

#if EXACT_VECTORS
// The sites and the accents that a vector paint asks for, with the row they belong to.
struct vector_lookup {
    struct publication_sites *sites;
    const struct core_plan_paint_reader *core;
    struct slot_id row;
};

static struct sites_site_option vector_parent_site(void *context, struct slot_id id) {
    struct vector_lookup *lookup = context;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(lookup->sites, core_plan_paint_reader_deref(lookup->core), id);
    return site.some ? (struct sites_site_option){true, site.value.second} : (struct sites_site_option){};
}

static struct vector_color vector_inherit(void *context, struct vector_color colour) {
    struct vector_lookup *lookup = context;
    return publication_sites_drawn_accent(lookup->sites, lookup->core, lookup->row, colour);
}
#endif

#if EXACT_ACCESS_SETS
// The total of an `aria-` count that the author does not know is -2.
static uint32_t access_total(struct i32_option written) {
    return (uint32_t)(written.some ? written.value : -2);
}
#endif

// publication.rs:338-1364
bool publication_sites_row_with_site(struct publication_sites *self,
                                     const struct core_plan_paint_reader *core, struct host_row host,
                                     struct scene_kind_sites_site_pair arg3, struct scene_sides *sides,
                                     struct scene_item *out, struct slice *error) {
    enum scene_kind kind = arg3.first;
    struct sites_site site = arg3.second;
    if (site.node_type == IDS_NODE_TYPE_CONTROL) {
        struct scene_kind_sites_site_pair found;
        struct core_fault fault_error;
        if (!publication_sites_kind(self->plan, site, &host.row, self->hidden_text, &found, &fault_error)) {
            *error = helpers_fault(fault_error);
            return false;
        }
        kind = found.first;
    }
    const struct text_node *row = &host.row;
    uint32_t node = host.node;

#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
    if (kind == SCENE_KIND_HEAD) {
        if (host.children.count) {
            *error = TEXT("a Head holds no children; move them out of the Head");
            return false;
        }
        if (self->native && self->native->title) {
            if (!self->native->title(&row->properties, node, sides, error))
                return false;
        }
        struct scene_node head = scene_node_new(node, host.generation, kind, 0, 0.f, 0.f, 0.f, 0.f);
        *out = (struct scene_item){head, host.children};
        return true;
    }
#endif

    if (!properties_properties_role(&row->properties).some) {
        struct slice_option tokens = {};
        struct core_fault fault_error;
        if (!properties_properties_owned(&row->properties, STRING_PROPERTY_ROLE_TOKENS, &tokens,
                                         &fault_error)) {
            *error = helpers_fault(fault_error);
            return false;
        }
        if (tokens.some) {
            *error = format("role `{}` is not in scene/tables/scene.json; add it there", tokens.value);
            return false;
        }
    }

    struct f32_x4 frame = core_session_host_frame(core_plan_paint_reader_deref(core), row);
    float x = frame.at[0], y = frame.at[1], width = frame.at[2], height = frame.at[3];
    struct u32_option listed = core_plan_paint_reader_list_generation(core, row->id);
    uint32_t generation = listed.some ? listed.value : host.generation;
    if (site.hidden) {
        *out = (struct scene_item){scene_node_new(node, generation, kind, AUTHOREDINERT, x, y, width, height),
                                   host.children};
        return true;
    }

    struct extended_option extended =
        core_session_reader_extended(core_plan_paint_reader_deref(core), row->id);
    struct set *carried_ref = properties_properties_carried(&row->properties);
#if EXACT_TAB_IMAGES
    // The tab bar draws a photo that has no box. Its corners are a share of the authored size.
    struct f32_x2 size = {{width, height}};
    if (properties_properties_string(&row->properties, STRING_PROPERTY_IMAGE_SOURCE).some && width == 0
        && height == 0) {
        size = (struct f32_x2){};
        const struct computed_style *style =
            core_session_computed_style(core_plan_paint_reader_deref(core), row->id);
        if (style) {
            for (int i = 0; i < 2; i++) {
                const struct value_style_value *v = i ? &style->height : &style->width;
                if (v->kind == VALUE_STYLE_VALUE_LENGTH)
                    size.at[i] = (float)v->length / 64.f;
                else if (v->kind == VALUE_STYLE_VALUE_POINTS)
                    size.at[i] = bits_float(v->points);
                else
                    size.at[i] = 0.f;
            }
        }
    }
#else
    struct f32_x2 size = {{width, height}};
#endif
    struct paint_inputs_option paint = core_plan_paint_reader_paint(core, site.declaration, row, size);
    if (paint.some)
        publication_sites_round(self, core, row, &paint.value);
    struct accented_option accented =
        publication_sites_accent(self, core, row, paint.some ? &paint.value : nullptr);
    if (accented.some)
        row = accented_row(&accented.value);

#if EXACT_NATIVE
    struct native_tables_option linked =
        self->native ? (struct native_tables_option){true, *self->native} : (struct native_tables_option){};

    if (kind == SCENE_KIND_FIELD) {
        struct sites_site field_site = site;
        field_site.placeholder_colour = paint.some ? paint.value.placeholder : (struct u32_x2_option){};
        struct slice_option dynamic_type = {};
        if (carried_ref) {
            const struct scene_delta_text *type = carried_column_text(carried_ref, GENERATED_PROP_ID_TYPE);
            struct core_fault fault_error;
            struct slice text;
            if (type && scene_delta_text_try_string(type, &text, &fault_error))
                dynamic_type = (struct slice_option){true, text};
        }
        struct slice_option control =
            dynamic_type.some ? dynamic_type : sites_site_control(&field_site, self->plan);
        struct f32_x2 margins = extended.some ? extended_field_margins(&extended.value) : (struct f32_x2){};
        if (!present_field(sides, node, margins, field_site, control, row, linked, error))
            return false;
#if EXACT_FIELD_DECORATIONS
        if (!decorations_publish(self->plan, sides, node, &row->properties, self->columns, error))
            return false;
#endif
#if EXACT_INLINE_ATOMS
        core_engine_atoms_reader_publish_field(self->atoms, self->plan, row, node, sides,
#if EXACT_ATOM_PRESS
                                               publication_sites_hears_atoms(self, field_site));
#else
                                               false);
#endif
#endif
    }
    if (kind == SCENE_KIND_BOX)
        helpers_mount_view_reader(core_plan_paint_reader_deref(core), row->id, node, sides);
    if (linked.some) {
        if (linked.value.viewport) {
            bool root = self->roots.count && slot_id_equal(self->roots.at[0], row->id);
            if (!linked.value.viewport(&row->properties, node, root, sides, error))
                return false;
        }
        if (linked.value.effect) {
            bool disabled = row_flag(carried_ref, GENERATED_PROP_ID_DISABLED_STYLED);
            linked.value.effect(node, paint.some ? paint.value.opacity : (struct f32_option){},
                                extended.some ? extended.value.interactive : (struct bool_option){}, disabled,
                                sides);
        }
    }
    struct f32_x4_option insets =
        extended.some ? extended_content_insets(&extended.value) : (struct f32_x4_option){};
    bool ignores = extended.some && extended_ignores_bottom(&extended.value);
    if ((ignores || insets.some)
        && properties_properties_string(&row->properties, STRING_PROPERTY_NAVIGATION_KEY).some) {
        helpers_route_insets(node, sides, insets.some ? insets.value : (struct f32_x4){}, ignores);
    } else if (insets.some) {
        struct field_insets field_insets = field_insets_new(node, insets.value.at[0], insets.value.at[1],
                                                            insets.value.at[2], insets.value.at[3]);
        publication_side(row_table_side(SCENE_TABLE_FIELD_INSETS), sides, &field_insets);
    }
#endif

    const struct computed_style *computed_style =
        core_session_computed_style(core_plan_paint_reader_deref(core), row->id);
    struct computed_style_option paired = {};
    if (accented.some && computed_style)
        paired = accented_style(&accented.value, computed_style);
    if (paired.some)
        computed_style = &paired.value;

#if CORE_ENGINE_DEVELOPMENT
    EACH (entry, self->unsupported_colours) {
        if (entry->first == site.declaration) {
            *error =
                format("node {} has an unsupported colour for {} ({:?}); add its colour record to the scene",
                       node, entry->second, entry->third);
            return false;
        }
    }
#endif

    if (computed_style) {
#if EXACT_CANVAS_IMAGES
        struct scene_delta_text_option source =
            properties_properties_string(&row->properties, STRING_PROPERTY_IMAGE_SOURCE);
        bool symbol = source.some && scene_delta_text_starts_with(&source.value, TEXT("symbol:"));
#else
        bool symbol = false;
#endif
#if EXACT_NATIVE
        bool text_like = kind == SCENE_KIND_TEXT || kind == SCENE_KIND_FIELD || kind == SCENE_KIND_BUTTON;
#else
        bool text_like = kind == SCENE_KIND_TEXT || kind == SCENE_KIND_FIELD;
#endif
        struct border_paint border = extended.some ? extended.value.border : (struct border_paint){};
        if (accented.some)
            border = accented_border(&accented.value, border);
        struct scene_paint_option painted = {};
        if (!border_paint(sides, node, border, computed_style, paint.some ? &paint.value : nullptr, text_like,
#if EXACT_NATIVE
                          symbol, kind == SCENE_KIND_BUTTON, &painted, error))
#else
                          symbol, false, &painted, error))
#endif
            return false;
        if (painted.some)
            publication_side(row_table_side(SCENE_TABLE_PAINT), sides, &painted.value);
    }

#if EXACT_APPLE_WORLD
    if (kind == SCENE_KIND_CANVAS) {
        struct scene_site canvas_site = scene_site_new(node, site.declaration);
        publication_side(row_table_side(SCENE_TABLE_SITE), sides, &canvas_site);
    }
#endif

#if EXACT_NATIVE
    struct presentation_presentation presentation = {};
    for (size_t lo = 0, hi = self->presentation.count; lo < hi;) {
        size_t mid = lo + (hi - lo) / 2;
        uint32_t key = self->presentation.at[mid].first;
        if (key == site.declaration) {
            presentation = self->presentation.at[mid].second;
            break;
        }
        if (key < site.declaration)
            lo = mid + 1;
        else
            hi = mid;
    }
#if EXACT_HOST_APPKIT || EXACT_IOS
    if (presentation.grouped_edges != 0) {
        struct scene_site record = scene_site_new(node, site.declaration);
        record.grouped_edges = helpers_grouped_edges(presentation.grouped_edges, computed_style);
        publication_side(row_table_side(SCENE_TABLE_SITE), sides, &record);
    }
#endif
#endif
    const struct core_session *session = core_plan_paint_reader_deref(core);
#if EXACT_GEOMETRY_OBSERVERS
    observations_project(self->plan, site.declaration, session, row, node, sides);
#endif
#if EXACT_NATIVE
    if (!present(core, sides, (struct f32_x2){{width, height}}, node, kind, row, computed_style,
                 paint.some ? &paint.value : nullptr, presentation, error))
        return false;
    if (paint.some && paint.value.press_owner.some)
        publication_sites_place_press(self, sides, node, session, row->id, paint.value.press_owner.value);
    input_scroll_placement_row(sides, node, kind, core, row->id);
#if EXACT_SCENE_ADMISSION
    native_record_colour_scope(sides, node, paint.some ? &paint.value : nullptr);
#endif
#endif
#if EXACT_CANVAS_IMAGES
    bool tinted = kind == SCENE_KIND_IMAGE && paint.some && paint.value.tint.some;
#else
    bool tinted = false;
#endif
#if EXACT_NATIVE
    bool has_material = false;
    struct scene_material_option material = carried_material_row_in(
        node, carried_ref, computed_style, paint.some ? paint.value.glass_tint : (struct u32_x2_option){});
    if (material.some) {
        has_material = material.value.material != 0;
        publication_side(row_table_side(SCENE_TABLE_MATERIAL), sides, &material.value);
    }
    if (kind == SCENE_KIND_BUTTON) {
        struct reader_projection reader = core_session_reader(session);
        struct child_order order = reader_projection_child_order(&reader, row->id);
        bool seen_text = false;
        struct bool_option symbol_after_text = {};
        const struct computed_style *first_text_style = nullptr;
        for (uint32_t i = 0; i < child_order_len(&order); i++) {
            struct slot_id_option cid = child_order_get(&order, i);
            if (!cid.some)
                continue;
            struct scene_kind_sites_site_pair_option child = publication_sites_site(self, session, cid.value);
            if (!child.some)
                continue;
            const struct sites_site *csite = &child.value.second;
            bool text = csite->node_type == IDS_NODE_TYPE_TEXT;
            if (!text && csite->node_type != IDS_NODE_TYPE_IMAGE)
                continue;
            const struct computed_style *cstyle = core_session_computed_style(session, cid.value);
            if (cstyle && cstyle->display == VALUE_DISPLAY_NONE)
                continue;
            if (!text) {
                if (!symbol_after_text.some)
                    symbol_after_text = (struct bool_option){true, seen_text};
            } else {
                struct text_node_option child_row = reader_projection_get(&reader, cid.value);
                struct slice content = {};
                struct core_fault content_error;
                if (child_row.some
                    && scene_delta_text_try_string(&child_row.value.text, &content, &content_error)
                    && slice_trim(content).length) {
                    if (!first_text_style)
                        first_text_style = cstyle;
                    seen_text = true;
                }
            }
        }
        struct f32_option_x4 padding = {};
        if (computed_style)
            padding = carried_padding(computed_style, core_session_layout_driver(session), row->id);
        struct button_face_option face = carried_button_face_row(
            node, carried_ref, computed_style, padding, first_text_style, paint.some ? &paint.value : nullptr,
            symbol_after_text.some && symbol_after_text.value);
        if (face.some)
            publication_side(row_table_side(SCENE_TABLE_BUTTON_FACE), sides, &face.value);
    }
#else
    bool has_material = false;
    const struct scene_delta_text *background =
        carried_ref ? carried_column_text(carried_ref, GENERATED_PROP_ID_BACKGROUND_MATERIAL) : nullptr;
    struct slice material_name = {};
    struct core_fault material_error;
    if (background && scene_delta_text_try_string(background, &material_name, &material_error))
        has_material = slice_list_has(MATERIALS, material_name);
#endif
    if (!self->stacking) {
        bool button = kind == SCENE_KIND_BUTTON && site.node_type == IDS_NODE_TYPE_CONTROL
                      && carried_button_policy_in(carried_ref);
        struct bool_bool_pair_option position = text_node_paint_position_for(
            row, tinted || button || has_material || kind == SCENE_KIND_CANVAS, true);
        if (position.some) {
            int64_t rank = position.value.first || position.value.second;
            struct scene_paint_order order = scene_paint_order_new(node, rank, 0, position.value.second);
            publication_side(row_table_side(SCENE_TABLE_PAINT_ORDER), sides, &order);
        }
    }
    bool directed = kind == SCENE_KIND_TEXT || kind == SCENE_KIND_FIELD || kind == SCENE_KIND_PROGRESS
                    || kind == SCENE_KIND_BUTTON || kind == SCENE_KIND_SWITCH || kind == SCENE_KIND_RANGE
                    || kind == SCENE_KIND_STEPPER || kind == SCENE_KIND_SELECT;
    directed = directed || site.node_type == IDS_NODE_TYPE_IMAGE;
    bool rtl = directed && row->layout.some
               && (kind == SCENE_KIND_BUTTON || text_presentation_directed(row->layout.value.text))
               && row->layout.value.direction == VALUE_DIRECTION_RTL;
#if EXACT_NATIVE && EXACT_LIST_SELECTION
    struct u32_option selection = kind == SCENE_KIND_SCROLL
                                      ? publication_sites_list_selection(self, site.declaration)
                                      : (struct u32_option){};
    bool bound_list = selection.some && (EXACT_HOST_APPKIT || !lists_selects_one(self->plan, selection.value));
#endif
#if EXACT_NATIVE && EXACT_IOS
    bool leading_edge = (presentation.grouped_edges & ~GROUPED_TITLE) != 0;
#if EXACT_LIST_SELECTION
    leading_edge = leading_edge || bound_list;
#endif
#elif EXACT_NATIVE && EXACT_HOST_APPKIT
    bool leading_edge = (presentation.grouped_edges & GROUPED_TITLE) != 0;
#endif
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_IOS)
    rtl = rtl || (leading_edge && row->layout.some && row->layout.value.direction == VALUE_DIRECTION_RTL);
#endif
    // A scroller whose content continues to the left starts at its right end.
    rtl = rtl
          || (kind == SCENE_KIND_SCROLL && computed_style && computed_style_scrolls_left(computed_style)
              && extended.some && extended_scroll(&extended.value).some
              && scroll_bounds_travel(extended_scroll(&extended.value).value).first > 0.);
    uint32_t indicators = 0;
    if (extended.some && extended_scrollbar_width(&extended.value) == 1)
        indicators = SCROLLBARTHIN;
    else if (extended.some && extended_scrollbar_width(&extended.value) == 2)
        indicators = SCROLLBARHIDDEN;
    uint32_t listeners = 0;
    bool drags = false;
    if (kind == SCENE_KIND_SCROLL && site.declaration != VIEW) {
        struct nodes_row declaration = plan_node(self->plan, site.declaration);
        struct u32_list handler_ids = handlers_range_iter(declaration.handlers);
        EACH (id, handler_ids) {
            switch (plan_handler(self->plan, *id)->event) {
            case EVENT_KIND_SCROLLDRAGSTART:
            case EVENT_KIND_SCROLLDRAGEND:
                drags = true;
                break;
            case EVENT_KIND_SCROLL:
                listeners |= SCROLLCHANGES;
                break;
            case EVENT_KIND_SCROLLEND:
            case EVENT_KIND_SCROLLSNAPCHANGE:
                listeners |= SCROLLCOMPLETION;
                break;
            case EVENT_KIND_TOGGLE:
#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
                if (swipes_has_swipe(self->plan, &declaration))
                    listeners |= SCROLLCOMPLETION;
#endif
                break;
            default:
                break;
            }
        }
    }
#if EXACT_NATIVE || EXACT_IOS
    uint32_t activation = kind == SCENE_KIND_TEXT && site.press ? PRESSABLE | FOCUSABLE : 0;
#else
    uint32_t activation = 0;
#endif
    uint32_t flags = scene_kind_flags(kind) | activation | listeners | indicators
                     | helpers_header_flags(self->plan, site, row) | (rtl ? LAYOUTRTL : 0)
                     | helpers_editor_flags(kind, row);
#if EXACT_NATIVE
    if (presentation.target && row->layout.some && layout_output_pinned_bottom(&row->layout.value))
        flags |= HEIGHTDRAGPINNEDBOTTOM;
    struct u32_u32_x3_pair native = submit_native_flags(self, site, row, flags);
    flags = native.first;
    struct u32_x3 preview = native.second;
#endif
    // Android shares bit 6 between field values and image measurement.
#if EXACT_NATIVE && EXACT_CANVAS_IMAGES
    if (ANDROID_IMAGE_SIZES && kind == SCENE_KIND_IMAGE
        && (!row->layout.some || (row->layout.value.appearance & LAYOUT_OUTPUT_IMAGE_SIZE) != 0))
        flags |= FIELDLITERAL;
#endif
#if EXACT_NATIVE
    transfer_publish_drop(node, &row->properties, sides, preview);
#endif
#if EXACT_NATIVE
    struct u32_option implicit_role = {};
    struct slice_option href = {};
    struct core_fault href_error;
    if (!properties_properties_owned(&row->properties, STRING_PROPERTY_HREF, &href, &href_error)) {
        *error = helpers_fault(href_error);
        return false;
    }
    if (href.some && href.value.length) {
        if (!transfer_publish_drag_offer(node, &row->properties, sides, self->plan, site, error))
            return false;
        bool external = !slice_starts(href.value, TEXT("/")) || slice_starts(href.value, TEXT("//"));
        if (external && !translate_valid_href_scheme(href.value)) {
            *error = format(
                "href `{}` needs an absolute app path or URL; write a path starting / or include the URL "
                "scheme",
                href.value);
            return false;
        }
        bool springload = !external && row_flag(carried_ref, GENERATED_PROP_ID_SPRINGLOAD);
        struct scene_href link = scene_href_new(node, external, springload);
        publication_insert(row_table_side(SCENE_TABLE_HREF), sides, &link, href.value);
        flags |= PRESSABLE | FOCUSABLE;
        implicit_role = (struct u32_option){true, SCENE_ROLE_LINK};
    } else {
        implicit_role = carried_separator_role(kind, row, session);
    }
#endif
#if EXACT_CANVAS_IMAGES
    enum image_loading loading =
        kind == SCENE_KIND_IMAGE ? image_loading_read(carried_ref) : IMAGE_LOADING_NORMAL;
#else
    [[maybe_unused]] enum image_loading loading = IMAGE_LOADING_NORMAL;
#endif

    // Carried columns put focus and disabled flags on the node and accessibility state on its row.
    struct u32_u32_pair state = {};
    if (carried_ref && self->columns) {
        flags = self->columns->flags(&row->properties, flags, (struct u32_x2){{FOCUSABLE, FLAG_DISABLED}});
        if (row_flag(carried_ref, GENERATED_PROP_ID_INERT))
            flags |= AUTHOREDINERT;
        if (row_flag(carried_ref, GENERATED_PROP_ID_AUTOFOCUS))
            flags |= AUTOFOCUS;
#if EXACT_CANVAS_IMAGES
        if (loading == IMAGE_LOADING_LAZY)
            flags |= IMAGELAZY;
#endif
        state = self->columns->state(&row->properties);
    }
#if EXACT_NATIVE && EXACT_ANDROID_CANVAS && EXACT_KEY_ROUTES
    // Android gives keys to an element with `tabindex`, not to every button and link.
    {
        uint32_t own =
            carried_ref && self->columns
                ? self->columns->flags(&row->properties, 0, (struct u32_x2){{FOCUSABLE, FLAG_DISABLED}})
                : 0;
        if ((own & FOCUSABLE) == 0)
            flags &= ~FIELDKEY;
    }
#endif
#if EXACT_NATIVE
    if ((flags & EDITABLE) != 0 || (EXACT_MAC_FOCUS && (flags & FOCUSABLE) != 0))
        flags = submit_focus_flags(self, session, row->id, flags);
#endif
#if CORE_ENGINE_PAINTED_RANGE && !EXACT_NATIVE
    if (kind == SCENE_KIND_RANGE || kind == SCENE_KIND_CHECKBOX || kind == SCENE_KIND_SWITCH) {
        struct form_state_option form = form_state_read(kind, &row->properties);
        if (form.some && form.value.kind == FORM_STATE_RANGE) {
            ranges_range_position(form.value.range.value, form.value.range.min, form.value.range.max, &state);
        } else if (form.some && form.value.kind == FORM_STATE_TOGGLE && form.value.toggle.checked) {
            state.first |= STATE_CHECKED;
        }
    }
#endif
#if EXACT_NATIVE
#if !EXACT_CORE_PRODUCT || EXACT_CONTROL_LABEL
    if (kind == SCENE_KIND_BOX
        && properties_properties_string_eq(&row->properties, STRING_PROPERTY_SEMANTIC_TAG, TEXT("label"))) {
        struct form_control control = form_control_new(node, 0, 0.f, 0.f, 0.f, 0.f);
        publication_side(row_table_side(SCENE_TABLE_FORM_CONTROL), sides, &control);
    }
#endif
    bool cancel = false;
#if !EXACT_CORE_PRODUCT || EXACT_FILE_CANCEL
    if (kind == SCENE_KIND_FILE) {
        struct nodes_row cancel_node = plan_node(self->plan, site.declaration);
        cancel = sites_handles(self->plan, &cancel_node, EVENT_KIND_CANCEL);
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SWITCH_CONTROL
    bool switch_press = kind == SCENE_KIND_SWITCH && site.press;
#else
    bool switch_press = false;
#endif
    {
        struct form_control_option fc = ranges_form_control_row(node, kind, &row->properties, &state);
        if (fc.some) {
            fc.value.flags |= ((uint32_t)cancel << 6) | ((uint32_t)switch_press << 7);
            publication_side(row_table_side(SCENE_TABLE_FORM_CONTROL), sides, &fc.value);
        }
    }
    publication_sites_publish_refresh(self, sides, node, kind, site.declaration, &row->properties);
#endif
#if EXACT_NATIVE && EXACT_LIST_SELECTION
    if (selection.some) {
        // The list's selected flag tells AppKit whether Delete has a target.
        bool deletes = EXACT_HOST_APPKIT && (state.first & STATE_SELECTED);
        state.first &= ~STATE_SELECTED;
        if (bound_list)
            state.first |= BOUNDLIST;
        if (deletes)
            state.first |= SELECTIONMODE;
    } else if (properties_properties_flag(&row->properties, GENERATED_PROP_ID_ACCESSIBILITY_SELECTED).some
               && publication_sites_selection_row(self, session, row->id)) {
        state.first |= SELECTIONMODE;
    }
#endif
    if (row->layout.some && row->layout.value.display == VALUE_DISPLAY_NONE)
        state.first |= DISPLAYNONE;
    if (kind == SCENE_KIND_PROGRESS) {
        state.first &= ~STATE_VALUED;
        state.second = 0;
        struct u32_option scaled = {};
        struct core_fault scaled_error;
        if (!carried_progress_valued_state(&row->properties, &scaled, &scaled_error)) {
            *error = helpers_fault(scaled_error);
            return false;
        }
        if (scaled.some) {
            state.first |= STATE_VALUED;
            state.second = scaled.value;
        }
    }
#if EXACT_NATIVE
    present_press_feedback(sides, node, flags, paint.some ? &paint.value : nullptr);
#endif
#if EXACT_HOVER_LOOK || (!EXACT_ANDROID && !EXACT_IOS && !EXACT_NO_SCENE_COLOURS)
    if (self->hovers) {
        struct hover_feedback_option hover = publication_sites_hover_row(
            self, self->hovers, session, row, site, node, paint.some ? &paint.value : nullptr);
        if (hover.some)
            publication_side(row_table_side(SCENE_TABLE_HOVER_FEEDBACK), sides, &hover.value);
    }
#endif
    struct scene_node item = scene_node_new(node, generation, kind, flags, x, y, width, height);
    if (site.clips || (flags & SCROLL_OWNERS) != 0) {
        if (!viewport_publish_overflow(core, sides, &host, site.clips, drags, extended, &item, computed_style,
                                       error))
            return false;
    }
    struct display_fields fields = {};
    struct core_fault fields_error;
    if (!carried_display_fields(row, kind, &fields, &fields_error)) {
        *error = helpers_fault(fields_error);
        return false;
    }
#if EXACT_CANVAS_IMAGES
    if (kind == SCENE_KIND_IMAGE) {
        struct slice (*resolve)(struct slice) =
            self->portable_symbols ? identity_symbol : symbols_apple_symbol_name;
        struct image_fields_option image = {};
        struct core_fault image_error;
        if (!text_node_image(row, resolve, &image, &image_error)) {
            *error = helpers_fault(image_error);
            return false;
        }
        if (image.some) {
            struct tint_option tint =
                publication_sites_image_paint(self, session, row, image.value.kind, image.value.tint,
                                              paint.some ? paint.value.tint : (struct tint_option){});
            if (row->layout.some && image.value.kind == 2) {
                struct layout_output layout = row->layout.value;
                if (EXACT_ANDROID_CANVAS || text_presentation_font(layout.text)) {
                    struct scene_font font =
                        scene_font_new(node, text_presentation_size(layout.text, layout.font_size));
                    publication_side(row_table_side(SCENE_TABLE_FONT), sides, &font);
                }
                uint16_t weight = text_presentation_scene_weight(layout.text, false);
                if (weight != 0) {
                    struct scene_text_style text_style = {
                        .node = node,
                        .weight = weight,
                        .own_weight = text_presentation_own_weight(layout.text),
                    };
                    publication_side(row_table_side(SCENE_TABLE_TEXT_STYLE), sides, &text_style);
                }
            }
            struct image_source source =
                image_source_new(node, image_loading_kind(loading, image.value.kind));
            publication_insert(row_table_side(SCENE_TABLE_IMAGE_SOURCE), sides, &source, image.value.source);
            uint32_t fit = paint.some ? paint.value.object_fit : 0;
            uint32_t ink = 0;
            struct u32_x2_option tint_colours = {};
            if (tint.some && tint.value.kind == TINT_ROLE && image.value.kind == 2) {
                ink = tint.value.role;
            } else if (tint.some) {
                struct u32_x2 colours;
                if (!border_image_tint(sides, node, row, tint.value, &colours, error))
                    return false;
                tint_colours = (struct u32_x2_option){true, colours};
            }
            uint32_t extend = 0;
            struct core_fault extend_error;
            if (!carried_image_edges(row, &extend, &extend_error)) {
                *error = helpers_fault(extend_error);
                return false;
            }
            struct u32_u32_x3_list_pair symbol = {};
            if (paint.some)
                symbol = paint_inputs_symbol(&paint.value, image.value.kind);
            struct image_style_option style =
                image_style_for_image(node, fit, extend, tint_colours, ink, symbol.first, symbol.second);
            if (style.some)
                publication_side(row_table_side(SCENE_TABLE_IMAGE_STYLE), sides, &style.value);
        }
    }
#endif
#if EXACT_NATIVE
    if (kind == SCENE_KIND_WEB_VIEW && carried_ref) {
        const struct scene_delta_text *src = carried_column_text(carried_ref, GENERATED_PROP_ID_SRC);
        if (src) {
            struct slice value = {};
            struct core_fault src_error;
            if (!scene_delta_text_try_string(src, &value, &src_error)) {
                *error = helpers_fault(src_error);
                return false;
            }
            struct web_view_source source = web_view_source_new(node);
            publication_insert(row_table_side(SCENE_TABLE_WEB_VIEW_SOURCE), sides, &source, value);
        }
    }
    if (kind == SCENE_KIND_VIDEO) {
        uint32_t fit = paint.some ? paint.value.object_fit : 0;
        struct core_fault media_error;
        if (!carried_publish_media(sides, node, &row->properties, fit, &media_error)) {
            *error = helpers_fault(media_error);
            return false;
        }
#if EXACT_CANVAS_IMAGES && EXACT_VIDEO_POSTER
        struct core_fault poster_error;
        if (!payloads_publish_poster(sides, node, &row->properties, fit, &poster_error)) {
            *error = helpers_fault(poster_error);
            return false;
        }
#endif
    }
    struct slice_option native_view = payloads_native_view_payload(kind, &row->properties);
    if (native_view.some) {
        struct native_view_data view = native_view_data_new(node);
        publication_insert(row_table_side(SCENE_TABLE_NATIVE_VIEW_DATA), sides, &view, native_view.value);
    }
#if EXACT_HATCHES
    struct slice_option hatch = payloads_hatch_payload(kind, &row->properties, self->plan, self->uikit);
    if (hatch.some) {
        struct hatch hatch_row = hatch_new(node);
        publication_insert(row_table_side(SCENE_TABLE_HATCH), sides, &hatch_row, hatch.value);
    }
#endif
#endif
#if EXACT_VECTORS
    if (kind == SCENE_KIND_SVG || kind == SCENE_KIND_SVG_PART) {
        struct vector_lookup lookup = {self, core, row->id};
        if (!border_project_vector_paint(self->plan, sides, node, kind, site, row,
                                         paint.some ? &paint.value : nullptr, core, vector_parent_site,
                                         &lookup, vector_inherit, &lookup, error))
            return false;
    }
#endif

#if EXACT_NATIVE
    // The fields of a control: its own spinbutton value and the text that its node carries.
#if EXACT_SLIDER_TEXT || EXACT_DYNAMIC_SLIDER_TEXT
    {
#if EXACT_OWN_SPINBUTTON
        bool own = kind == SCENE_KIND_BOX && fields.role.some && fields.role.value == SCENE_ROLE_SPINBUTTON;
#else
        bool own = !EXACT_ANDROID && (self->uikit || EXACT_HOST_APPKIT) && kind == SCENE_KIND_BOX
                   && fields.role.some && fields.role.value == SCENE_ROLE_SPINBUTTON;
#endif
#if EXACT_DYNAMIC_SLIDER_TEXT
        struct set *slider_ref = self->slider_text ? carried_ref : nullptr;
#else
        struct set *slider_ref = carried_ref;
#endif
#if EXACT_OWN_SPINBUTTON
        // TalkBack does not adjust a range past its ends, so one without both has none.
        if (own && slider_ref
            && (!row_written(slider_ref, GENERATED_PROP_ID_ACCESSIBILITY_VALUE_MIN)
                || !row_written(slider_ref, GENERATED_PROP_ID_ACCESSIBILITY_VALUE_MAX))) {
            state.first &= ~STATE_VALUED;
            state.second = 0;
        }
#endif
        if (slider_ref && (own || kind == SCENE_KIND_RANGE || kind == SCENE_KIND_STEPPER)) {
            const struct scene_delta_text *text =
                row_written(slider_ref, GENERATED_PROP_ID_ACCESSIBILITY_VALUE_TEXT);
            if (own && !text)
                text = row_written(slider_ref, GENERATED_PROP_ID_ACCESSIBILITY_VALUE_NOW);
            if (text) {
                struct slice value = {};
                struct core_fault text_error;
                if (!scene_delta_text_try_string(text, &value, &text_error)) {
                    *error = helpers_fault(text_error);
                    return false;
                }
                fields.text = (struct slice_option){true, value};
            }
        }
    }
#endif
    if (!fields.role.some)
        fields.role = implicit_role;
#if EXACT_HOST_APPKIT || EXACT_ANDROID_CANVAS
    // A select run that has no text of its own still tells the host, so that it is announced.
    if (!fields.text.some && submit_selects_runs(self, site))
        fields.text = (struct slice_option){true, TEXT("")};
#endif
#endif

    enum scene_role default_role = scene_kind_role(kind);
    bool decorative = scene_kind_decorative_when_unnamed(kind);
#if EXACT_ADVISORY && !EXACT_CANVAS_IMAGES && !EXACT_HOST_APPKIT
    // The image companion replaces the box after roles and hints have been published.
    if (site.node_type == IDS_NODE_TYPE_IMAGE) {
        default_role = SCENE_ROLE_IMAGE;
        decorative = true;
    }
#endif
    struct u32_option authored =
        display_fields_authored_role(&fields, default_role, decorative, SCENE_ROLE_NONE);
    uint32_t role = authored.some ? authored.value : default_role;
#if EXACT_ACCESS_OPTIONS && !EXACT_HOST_APPKIT
    // UIKit gives a plain text its access itself, unless the text has this row.
    bool placed = !EXACT_HOST_APPKIT && carried_ref && carried_places_touch(carried_ref);
#else
    bool placed = false;
#endif
    if (authored.some || state.first != 0 || placed) {
        if (helpers_custom_segments(role, row))
            state.first |= CUSTOMSEGMENTS;
        struct scene_authored authored_row = scene_authored_new(node, role, state.first, state.second);
        publication_side(row_table_side(SCENE_TABLE_AUTHORED), sides, &authored_row);
    }
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    if (self->pointer) {
        enum cursor cursor = {};
        if (paint.some)
            cursor = paint.value.cursor;
        bool pressable = (flags & PRESSABLE) != 0;
        carried_pointer_target(self->plan, site, node, cursor, pressable, sides);
    }
#endif

    bool labelled = fields.label.some;
    if (fields.label.some) {
        struct scene_label label = scene_label_new(node);
        publication_insert(row_table_side(SCENE_TABLE_LABEL), sides, &label, fields.label.value);
    }
#if EXACT_ACCESS_SETS
    struct widget_facts_option facts =
        carried_ref ? widget_facts_read(carried_ref) : (struct widget_facts_option){};
    if (facts.some) {
        struct access_set access = {
            .node = node,
            .position = (uint32_t)facts.value.position,
            .size = access_total(facts.value.size),
            .rows = access_total(facts.value.rows),
            .columns = access_total(facts.value.columns),
            .row = (uint32_t)facts.value.row,
            .column = (uint32_t)facts.value.column,
            .multiselectable =
                facts.value.multiselectable.some ? 1 + (uint32_t)facts.value.multiselectable.value : 0,
        };
        struct slice role_description =
            facts.value.role_description.some ? facts.value.role_description.value : (struct slice){};
        publication_insert(row_table_side(SCENE_TABLE_ACCESS_SET), sides, &access, role_description);
    }
#endif
#if EXACT_SHORTCUTS
    struct slice_option shortcut = carried_shortcut_prop(&row->properties);
    if (shortcut.some) {
        struct shortcut keys = shortcut_new(node);
        publication_insert(row_table_side(SCENE_TABLE_SHORTCUT), sides, &keys, shortcut.value);
    }
#endif
#if EXACT_ADVISORY || EXACT_NATIVE || EXACT_ACCESS_OPTIONS
    struct slice_option advice = {};
    struct core_fault advice_error;
#endif
#if EXACT_ADVISORY || EXACT_NATIVE
    if (!carried_advisory(kind, role, carried_ref, &advice, &advice_error)) {
        *error = helpers_fault(advice_error);
        return false;
    }
#endif
#if EXACT_ACCESS_OPTIONS
    struct slice_option access = {};
    if (!carried_access_options(advice, carried_ref, &access, &advice_error)) {
        *error = helpers_fault(advice_error);
        return false;
    }
    advice = access;
#endif
#if EXACT_ADVISORY || EXACT_NATIVE
    if (advice.some) {
        struct advisory_title title = advisory_title_new(node);
        publication_insert(row_table_side(SCENE_TABLE_ADVISORY_TITLE), sides, &title, advice.value);
    }
#endif
#if EXACT_SCROLL_ZOOM || (!EXACT_ANDROID && !EXACT_IOS && !EXACT_NO_SCENE_COLOURS)
    struct f64_option max_zoom = {};
    if (carried_ref && kind == SCENE_KIND_SCROLL)
        max_zoom = carried_number(carried_ref, GENERATED_PROP_ID_MAX_ZOOM);
    if (max_zoom.some) {
        struct scroll_zoom zoom = scroll_zoom_new(node, (float)fmax(max_zoom.value, 1.0));
        publication_side(row_table_side(SCENE_TABLE_SCROLL_ZOOM), sides, &zoom);
    }
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    // The keyboard hints of macOS are published from the carried columns.
    if (carried_ref) {
        struct core_fault keyboard_error;
        if (!carried_keyboard_hints(carried_ref, node, role, sides, &keyboard_error)) {
            *error = helpers_fault(keyboard_error);
            return false;
        }
    }
#endif

#if EXACT_NATIVE
    if (carried_ref) {
        struct slice menu_placement = row_text_or_empty(carried_ref, GENERATED_PROP_ID_MENU_PLACEMENT);
        struct slice key_shortcuts =
            row_text_or_empty(carried_ref, GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS);
        if (menu_placement.length || key_shortcuts.length) {
            struct slice title = {};
            const struct scene_label_slice_pair *label =
                u64_scene_label_slice_pair_map_get(sides->labels, node);
            if (label && label->second.length)
                title = label->second;
            else if (fields.text.some && fields.text.value.length)
                title = fields.text.value;
            bool disabled = (item.flags & FLAG_DISABLED) != 0;
            bool checked = (state.first & (STATE_CHECKED | PRESSED | STATE_SELECTED)) != 0;
            uint32_t menu_flags = disabled | ((uint32_t)checked << 1);
            struct slice spec = format("{}:{}{}:{}{}:{}", menu_placement.length, menu_placement,
                                       key_shortcuts.length, key_shortcuts, title.length, title);
            struct menu_command command = menu_command_new(node, menu_flags);
            publication_insert(row_table_side(SCENE_TABLE_MENU_COMMAND), sides, &command, spec);
            if (slice_trim(key_shortcuts).length) {
                struct shortcut keys = shortcut_new(node);
                publication_insert(row_table_side(SCENE_TABLE_SHORTCUT), sides, &keys, key_shortcuts);
            }
        }
    }
#endif
    if (fields.heading.some) {
        struct heading heading = heading_new(node, fields.heading.value.first, fields.heading.value.second,
                                             fields.heading.value.third);
        publication_side(row_table_side(SCENE_TABLE_HEADING), sides, &heading);
    }
    bool is_markdown = kind == SCENE_KIND_TEXT && carried_markdown_in(carried_ref);
    if (fields.text.some) {
        struct slice text = fields.text.value;
        struct scene_text record = scene_text_new(node);
#if EXACT_NATIVE
        record = submit_text_record(self, site, record);
#endif
        if (kind == SCENE_KIND_TEXT) {
            uint8_t transform = computed_style ? computed_style_text_transform(computed_style) : 0;
            // The atoms' reader transforms what it reads.
#if EXACT_INLINE_ATOMS
            if (transform != 0 && !is_markdown)
#else
            if (transform != 0)
#endif
                text = typography_apply_text_transform(text, transform);
            if (is_markdown) {
#if EXACT_INLINE_ATOMS
                auto read =
                    core_engine_atoms_reader_read(self->atoms, self->plan, &row->properties, text, transform,
                                                  publication_sites_hears_atoms(self, site));
                if (read.second.spoken.some && !labelled) {
                    struct scene_label label = scene_label_new(node);
                    publication_insert(row_table_side(SCENE_TABLE_LABEL), sides, &label,
                                       read.second.spoken.value);
                }
#if EXACT_NATIVE
                if (record.selectable != 0 && transform == 0)
                    carried_publish_markdown_links(sides, node, &row->properties, read.first);
#endif
#if EXACT_MARKDOWN_LABELS
                struct slice displayed = {};
                if (!markdown_publish(read.first, session, row->id, node, sides, read.second, &displayed,
                                      error))
                    return false;
                text = displayed;
#else
                struct builder displayed = {};
                EACH (piece, read.first)
                    put(&displayed, piece->text);
                text = built(&displayed);
#endif
#else
                struct markdown_pieces_piece_list pieces_of_text = pieces(text);
#if EXACT_NATIVE
                if (record.selectable != 0 && transform == 0)
                    carried_publish_markdown_links(sides, node, &row->properties, pieces_of_text);
#endif
#if EXACT_MARKDOWN_LABELS
                struct slice displayed = {};
                if (!markdown_publish(pieces_of_text, session, row->id, node, sides, &displayed, error))
                    return false;
                text = displayed;
#else
                struct builder displayed = {};
                EACH (piece, pieces_of_text)
                    put(&displayed, piece->text);
                text = built(&displayed);
#endif
#endif
            }
#if EXACT_TYPOGRAPHY
            if (extended.some) {
                enum hyphens hyphens = viewport_paragraph_hyphens(extended.value.typography.hyphens);
                text = hyphens_shown(hyphens, text);
            }
#endif
        }
        publication_insert(row_table_side(SCENE_TABLE_TEXT), sides, &record, text);
    }
#if EXACT_TIER2_TEXT
    if (kind == SCENE_KIND_TEXT) {
        struct slice_option wire = core_session_glyph_lines(session, row->id);
        if (wire.some) {
            struct glyph_lines glyph = glyph_lines_new(node, 0);
            publication_insert(row_table_side(SCENE_TABLE_GLYPH_LINES), sides, &glyph, wire.value);
        }
    }
#endif
#if EXACT_TEXT_LANGUAGE || (!EXACT_ANDROID && !EXACT_IOS && !EXACT_NO_SCENE_COLOURS)
    {
        bool typeset = fields.typography.some && kind != SCENE_KIND_FIELD;
        // VoiceOver also reads the name of an element that shows no text of its own.
        bool named = (EXACT_IOS || EXACT_HOST_APPKIT) && labelled;
        if (extended.some && (typeset || named)) {
            auto language = text_language_from_bytes(language_bytes(extended.value.typography.language));
            struct slice tag = text_language_tag(language);
            if (tag.length) {
                struct scene_text_language tag_row = scene_text_language_new(node);
                publication_insert(row_table_side(SCENE_TABLE_TEXT_LANGUAGE), sides, &tag_row, tag);
            }
        }
    }
#endif
    if (fields.typography.some) {
        struct properties_typography text = fields.typography.value;
        // Android draws text and sets up its editors with the size layout measured.
        // Native headings keep their own size, even with an app-defined root.
        bool resolved = EXACT_ANDROID_CANVAS || self->root_font;
        struct f32_option size = text.font;
        if (!size.some && resolved && !fields.heading.some && row->layout.some) {
            size = (struct f32_option){
                true, text_presentation_size(row->layout.value.text, row->layout.value.font_size)};
        }
        if (size.some) {
            struct scene_font font = scene_font_new(node, size.value);
            publication_side(row_table_side(SCENE_TABLE_FONT), sides, &font);
        }
        if (text.color.some) {
            struct text_colour colour = text_colour_new(node, text.color.value.at[0], text.color.value.at[1]);
            publication_side(row_table_side(SCENE_TABLE_TEXT_COLOUR), sides, &colour);
        }
#if EXACT_TYPOGRAPHY
        struct typography_rows t = extended.some ? extended.value.typography : (struct typography_rows){};
        struct white_space_option ws = white_space_from_wire(t.whitespace);
        if (!ws.some) {
            *error = TEXT("publish a valid white-space operand");
            return false;
        }
        struct scene_text_style style = {
            .node = node,
            .alignment = text.alignment,
            .weight = text.weight,
            .own_weight = text.own_weight,
            .direction = text.direction,
            .clamp = t.clamp,
            .hyphens = viewport_paragraph_hyphens(t.hyphens),
            .trim = typography_rows_text_box_trim(t),
            .edge = typography_rows_text_box_edge(t),
            .overflow = t.overflow,
            .spacing = bits_float(t.spacing),
            .decoration = extended.some ? extended.value.decoration : 0,
            .slant = text.face.slant,
            .numeric = text.face.numeric,
            .family = text.face.family,
            .whitespace =
                viewport_text_white_space(site.node_type == IDS_NODE_TYPE_TEXT_INPUT, is_markdown, ws.value),
            .baseline = text.baseline,
            .line_height_set = text.has_line_height,
            .line_height = text.line_height,
        };
        publication_side(row_table_side(SCENE_TABLE_TEXT_STYLE), sides, &style);
#else
        struct scene_text_style style = {
            .node = node,
            .alignment = text.alignment,
            .weight = text.weight,
            .own_weight = text.own_weight,
        };
        if (text.weight != 0 || text.alignment != 0 || is_markdown)
            publication_side(row_table_side(SCENE_TABLE_TEXT_STYLE), sides, &style);
#endif
    }
    *out = (struct scene_item){item, host.children};
    return true;
}
