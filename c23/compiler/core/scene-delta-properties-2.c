// engine/core/src/scene_delta_properties.rs
#include "core.h"

// The visit number of each navigation key, by node (BTreeMap<SlotId, u64>).
MAP(sdp_keyed, struct slot_id, uint64_t, slot_id_order);

struct sdp_reads {
    struct sdp_keyed *keyed;
    struct slot_id_set *outlets;
    struct slot_id_scene_delta_text_map *presentations;
    struct slot_id_set *placeholders;
    struct slot_id_u32_map *widths;
    uint16_t split_prop;
    uint16_t presentation;
};

struct sdp_named {
    struct slot_id_set *ids;
    struct slice target;
};

static bool sdp_fault(enum core_fault_kind kind, struct core_fault *error) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

static bool sdp_publish_write(struct properties_field self, struct properties_field field, bool has_edge,
                              uint16_t edge, struct core_turn *turn, struct slot_id id,
                              struct operand_option value, struct slice_u32_pair_list roles,
                              struct core_fault *error) {
    // The style of a host node: a number or text.
    if (field.kind == PROPERTIES_FIELD_HOST_STYLE && value.some) {
        struct literal_literal literal;
        if (value.value.kind == OPERAND_NUMBER)
            literal = (struct literal_literal){.kind = LITERAL_LITERAL_NUMBER, .number = value.value.number};
        else if (value.value.kind == OPERAND_TEXT)
            literal = (struct literal_literal){.kind = LITERAL_LITERAL_STR, .str = value.value.text};
        else
            return sdp_fault(CORE_FAULT_TYPE_MISMATCH, error);
        uint16_t ordinal = field.host_style;
        struct u32_option declaration = core_session_declaration(turn->session, id);
        struct u32_option choice = {};
        if (declaration.some && turn->baked)
            choice = turn->baked->paint(turn->baked->self, declaration.value, ordinal, literal);
        if (!choice.some)
            return sdp_fault(CORE_FAULT_MALFORMED_STYLE, error);
        return core_turn_set_style_choice(turn, id, ordinal, choice.value, error);
    }
    if (field.kind == PROPERTIES_FIELD_BORDER || field.kind == PROPERTIES_FIELD_HOST_STYLE)
        return sdp_fault(CORE_FAULT_TYPE_MISMATCH, error);
    if (field.kind == PROPERTIES_FIELD_HEADING && value.some && value.value.kind == OPERAND_LEVEL)
        return core_turn_set_heading_level(turn, id, value.value.level, error);
    // A style property: a number, a flag or text.
    if (field.kind == PROPERTIES_FIELD_STYLE && value.some) {
        struct style_prop_id property = field.style.id;
        bool written = field.style.value;
        struct literal_literal literal;
        if (value.value.kind == OPERAND_NUMBER)
            literal = (struct literal_literal){.kind = LITERAL_LITERAL_NUMBER, .number = value.value.number};
        else if (value.value.kind == OPERAND_BOOL)
            literal = (struct literal_literal){.kind = LITERAL_LITERAL_BOOL, .bool_ = value.value.bool_};
        else if (value.value.kind == OPERAND_TEXT)
            literal = (struct literal_literal){.kind = LITERAL_LITERAL_STR, .str = value.value.text};
        else
            return sdp_fault(CORE_FAULT_TYPE_MISMATCH, error);
        const struct named_named *layout_names = layout_seam_names(&turn->session->layout);
        struct value_style_value_option typed = literal_value_in(property, literal, layout_names);
        struct u32_option declaration = {};
        if (!typed.some && turn->baked)
            declaration = core_turn_declaration(turn, id);
        if (!typed.some)
            typed = core_turn_baked_style(turn, declaration, property, written, literal);
        if (typed.some) {
            if (has_edge) {
                struct u32_option scalar_edge = value_style_value_edge_scalar(typed.value);
                if (!scalar_edge.some)
                    return sdp_fault(CORE_FAULT_TYPE_MISMATCH, error);
                if (!core_turn_set_style_choice(turn, id, edge, scalar_edge.value, error))
                    return false;
            }
            return core_turn_set_style_value(
                turn, id, property,
                (struct style_operand_option){true, style_operand_binding(typed.value, written)}, error);
        }
        bool clears = (literal.kind == LITERAL_LITERAL_STR && literal_clears(literal.str))
                      || (turn->baked
                          && turn->baked->clears(turn->baked->self, declaration, property, written, literal));
        if (clears) {
            if (has_edge && !core_turn_set_style_choice(turn, id, edge, UINT32_MAX, error))
                return false;
            return core_turn_set_style_value(turn, id, property, (struct style_operand_option){}, error);
        }
        return sdp_fault(CORE_FAULT_MALFORMED_STYLE, error);
    }
    if (field.kind == PROPERTIES_FIELD_STYLE && !value.some) {
        if (has_edge && !core_turn_set_style_choice(turn, id, edge, UINT32_MAX, error))
            return false;
        return core_turn_set_style_value(turn, id, field.style.id, (struct style_operand_option){}, error);
    }
    if (field.kind == PROPERTIES_FIELD_STYLE || (field.kind == PROPERTIES_FIELD_COLUMN && !value.some)
        || (value.some && value.value.kind != OPERAND_TEXT))
        return sdp_fault(CORE_FAULT_TYPE_MISMATCH, error);
    if (value.some && value.value.kind == OPERAND_TEXT)
        return properties_field_set_string(self, turn, id, value.value.text, roles, error);
    if (field.kind == PROPERTIES_FIELD_HEADING && !value.some)
        return core_turn_clear_heading_level(turn, id, error);
    if (field.kind == PROPERTIES_FIELD_STRING && !value.some)
        return core_turn_clear_string_property(turn, id, field.string, error);
    if (field.kind == PROPERTIES_FIELD_TEXT || field.kind == PROPERTIES_FIELD_ROLE)
        return properties_field_set_string(self, turn, id, TEXT(""), roles, error);
    UNREACHABLE("publish_selected: no arm matches");
}

// scene_delta_properties.rs:595-704
bool properties_field_publish_selected(struct properties_field self, struct core_turn *turn,
                                       struct scene_names_names *names, struct slot_id id,
                                       struct operand_option value, struct slice_u32_pair_list roles,
                                       struct core_fault *error) {
    // The name index changes only after the property write has accepted the node.
    struct properties_field field = self;
    bool has_edge = false;
    uint16_t edge = 0;
    if (self.kind == PROPERTIES_FIELD_BORDER) {
        field.kind = PROPERTIES_FIELD_STYLE;
        field.style.id = (struct style_prop_id){(uint16_t)(self.border.property & 127)};
        field.style.value = (self.border.property & 128) != 0;
        has_edge = true;
        edge = self.border.ordinal;
    }
    if (!sdp_publish_write(self, field, has_edge, edge, turn, id, value, roles, error))
        return false;
    if (field.kind == PROPERTIES_FIELD_HOST_STYLE)
        return true;
    if (field.kind == PROPERTIES_FIELD_BORDER)
        return sdp_fault(CORE_FAULT_TYPE_MISMATCH, error);
    if (field.kind == PROPERTIES_FIELD_TEXT) {
        if (!core_turn_text_present(turn, id, value.some, error))
            return false;
        return scene_names_names_show(names, id, value.some, error);
    }
    if (field.kind == PROPERTIES_FIELD_STRING && field.string == STRING_PROPERTY_TEST_ID) {
        if (!value.some)
            return scene_names_names_rename(names, id, (struct slice_option){}, error);
        if (value.value.kind == OPERAND_TEXT)
            return scene_names_names_rename(names, id, (struct slice_option){true, value.value.text}, error);
    }
    return true;
}

// scene_delta_properties.rs:716-747
bool text_node_display_fields(const struct text_node *self, bool text, bool input, struct display_fields *out,
                              struct core_fault *error) {
    const struct properties_properties *props = &self->properties;
    struct u32_f32_u32_triple_option heading = {};
    if (properties_properties_string_eq(props, STRING_PROPERTY_ROLE_TOKENS, TEXT("heading"))) {
        uint32_t level = 2;
        struct u32_option stored = properties_properties_heading_level(props);
        if (stored.some)
            level = stored.value;
        float size = 16.0f;
        uint32_t weight = 400;
        if (self->layout.some) {
            size = text_presentation_size(self->layout.value.text, self->layout.value.font_size);
            if (self->layout.value.text.start.weight != 0)
                weight = self->layout.value.text.start.weight;
        }
        heading = (struct u32_f32_u32_triple_option){true, {level, size, weight}};
    }
    struct slice_option value = {};
    if (text) {
        struct slice shown;
        if (!scene_delta_text_try_string(&self->text, &shown, error))
            return false;
        value = (struct slice_option){true, shown};
    } else if (input) {
        if (!properties_properties_owned(props, STRING_PROPERTY_VALUE, &value, error))
            return false;
    }
    struct display_fields fields = {};
    if (text || input)
        fields.typography = text_node_typography(self, heading.some);
    fields.role = properties_properties_role(props);
    fields.heading = heading;
    if (!properties_properties_owned(props, STRING_PROPERTY_LABEL, &fields.label, error))
        return false;
    if (value.some && value.value.length > 0)
        fields.text = value;
    *out = fields;
    return true;
}

// scene_delta_properties.rs:748-751
struct f32_x4 text_node_frame(const struct text_node *self) {
    struct f32_x5 points = {};
    if (self->layout.some)
        points = layout_output_points(&self->layout.value);
    return (struct f32_x4){{points.at[0], points.at[1], points.at[2], points.at[3]}};
}

// scene_delta_properties.rs:755-764
struct u32_option display_fields_authored_role(const struct display_fields *self, uint32_t default_,
                                               bool decorative, uint32_t none) {
    bool role_is_default = !self->role.some || self->role.value == default_;
    bool label_is_empty = !self->label.some || self->label.value.length == 0;
    if (decorative && role_is_default && label_is_empty)
        return (struct u32_option){true, none};
    if (self->role.some && self->role.value != default_)
        return self->role;
    return (struct u32_option){};
}

// scene_delta_properties.rs:772-793
bool text_node_image(const struct text_node *self, struct slice (*resolve)(struct slice),
                     struct image_fields_option *out, struct core_fault *error) {
    struct slice_option owned = {};
    if (!properties_properties_owned(&self->properties, STRING_PROPERTY_IMAGE_SOURCE, &owned, error))
        return false;
    if (!owned.some) {
        *out = (struct image_fields_option){};
        return true;
    }
    struct slice source = owned.value;
    struct slice rest = {};
    bool symbol = slice_strip_prefix(source, TEXT("symbol:"), &rest);
    uint32_t kind = 1;
    if (symbol)
        kind = 2;
    else if (slice_starts(source, TEXT("https://")) || slice_starts(source, TEXT("http://")))
        kind = 0;
    struct u32_x2_option tint = {};
    if (symbol && self->layout.some && text_presentation_colour(self->layout.value.text))
        tint = (struct u32_x2_option){true,
                                      text_presentation_ink(self->layout.value.text, self->layout.value.color,
                                                            self->layout.value.dark)};
    if (symbol)
        source = resolve(rest);
    *out = (struct image_fields_option){true, {kind, source, tint}};
    return true;
}

// scene_delta_properties.rs:794-821
struct properties_typography_option text_node_typography(const struct text_node *self, bool heading) {
    if (!self->layout.some)
        return (struct properties_typography_option){};
    const struct layout_output *layout = &self->layout.value;
    float font = text_presentation_size(layout->text, layout->font_size);
    struct f32_option leading = font_start_line_height(layout->text.start, font);
    struct properties_typography typography = {};
    if (text_presentation_font(layout->text) && !heading)
        typography.font = (struct f32_option){true, font};
    if (text_presentation_colour(layout->text))
        typography.color =
            (struct u32_x2_option){true, text_presentation_ink(layout->text, layout->color, layout->dark)};
    typography.weight = text_presentation_scene_weight(layout->text, heading);
    typography.own_weight = text_presentation_own_weight(layout->text);
    typography.alignment = text_presentation_alignment(layout->text, layout->direction);
    typography.direction = text_presentation_directed(layout->text) ? (uint32_t)layout->direction + 1 : 0;
#if EXACT_TYPOGRAPHY
    typography.baseline = bits_float(layout->content_baseline);
#else
    typography.baseline = layout_output_points(layout).at[4];
#endif
    typography.line_height = leading.some ? leading.value : 0.0f;
    typography.has_line_height = leading.some;
#if EXACT_TYPOGRAPHY
    typography.face = layout->text.face;
#endif
    return (struct properties_typography_option){true, typography};
}

static bool sdp_symbol_source(const struct text_node *node) {
    struct scene_delta_text_option source =
        properties_properties_string(&node->properties, STRING_PROPERTY_IMAGE_SOURCE);
    return source.some && slice_starts(source.value.value, TEXT("symbol:"));
}

// scene_delta_properties.rs:823-845
struct bool_bool_pair_option text_node_paint_position_for(const struct text_node *self, bool host_policy,
                                                          bool authored_tag) {
    if (!self->layout.some)
        return (struct bool_bool_pair_option){};
    const struct layout_output *layout = &self->layout.value;
    if (!layout->parent.some)
        return (struct bool_bool_pair_option){};
    if (authored_tag
        && properties_properties_string_eq(&self->properties, STRING_PROPERTY_SEMANTIC_TAG, TEXT("dialog")))
        return (struct bool_bool_pair_option){};
    bool policy = false;
    if (!layout_output_sticky(*layout))
        policy = host_policy || sdp_symbol_source(self);
    if (!(layout->relative || policy))
        return (struct bool_bool_pair_option){};
    return (struct bool_bool_pair_option){true, {layout->relative, policy}};
}

// The width that a column asks for in `navigationSplit`: false when it asks for none.
static bool sdp_width(const struct columns_value *value, uint32_t *out) {
    if (!value || value->kind != COLUMNS_VALUE_STR)
        return false;
    struct slice text = value->str.value;
    if (slice_is(text, "collapsed")) {
        *out = 0;
        return true;
    }
    if (slice_is(text, "none") || slice_is(text, "placeholder"))
        return false;
    double points;
    if (!slice_f64(slice_trim(text), &points) || !isfinite(points) || !(points > 0.))
        return false;
    double rounded = points + 0.5;
    uint32_t whole = rounded >= 4294967296.0 ? UINT32_MAX : (uint32_t)rounded;
    *out = whole < 1 ? 1 : whole;
    return true;
}

static bool sdp_parse_visit(void *context, struct slice text, uint64_t *out) {
    (void)context;
    return slice_u64(text, out);
}

static bool sdp_is_placeholder(const struct columns_value *value) {
    return value && value->kind == COLUMNS_VALUE_STR && slice_is(value->str.value, "placeholder");
}

static void sdp_read_pane(void *context, const struct text_node *node) {
    struct sdp_reads *reads = context;
    struct u64_unit_result_option visit = properties_properties_with_string_u64_unit_result(
        &node->properties, STRING_PROPERTY_NAVIGATION_KEY, sdp_parse_visit, nullptr);
    if (visit.some && visit.value.ok)
        sdp_keyed_put(reads->keyed, node->id, visit.value.value);
    if (properties_properties_has_string(&node->properties, STRING_PROPERTY_NAVIGATION_BACK))
        slot_id_set_add(reads->outlets, node->id);
    struct set *carried = properties_properties_carried(&node->properties);
    if (!carried)
        return;
    const struct columns_value *split = carried->get(carried->self, reads->split_prop);
    uint32_t points;
    if (sdp_is_placeholder(split))
        slot_id_set_add(reads->placeholders, node->id);
    else if (sdp_width(split, &points))
        slot_id_u32_map_put(reads->widths, node->id, points);
    const struct columns_value *presentation = carried->get(carried->self, reads->presentation);
    if (presentation && presentation->kind == COLUMNS_VALUE_STR)
        slot_id_scene_delta_text_map_put(reads->presentations, node->id, presentation->str);
}

// scene_delta_properties.rs:868-986
struct split_sites core_turn_split_sites(const struct core_turn *self, uint16_t split_prop,
                                         uint16_t presentation) {
    struct sdp_keyed keyed = {};
    struct slot_id_scene_delta_text_map presentations = {};
    struct slot_id_set placeholders = {};
    struct slot_id_u32_map widths = {};
    struct slot_id_set outlets = {};
    struct sdp_reads reads = {&keyed,  &outlets,   &presentations, &placeholders,
                              &widths, split_prop, presentation};
    const struct reader_projection *reader = &self->session->scene.reader;
    reader_projection_for_each_pane(reader, sdp_read_pane, &reads);
    // A mounted node that becomes a page in this turn brings its presentation.
    EACH (write, self->session->scratch.writes) {
        const struct property_write *field = &write->property.second;
        if (write->kind == JOURNAL_WRITE_PROPERTY && field->kind == PROPERTY_WRITE_STRING
            && field->string.first == STRING_PROPERTY_NAVIGATION_KEY && field->string.second.some)
            reader_projection_prior_row_unit(reader, write->property.first, sdp_read_pane, &reads);
    }
    EACH (write, self->session->scratch.writes) {
        if (write->kind == JOURNAL_WRITE_REMOVE) {
            struct slot_id id = write->remove;
            sdp_keyed_remove(&keyed, id, nullptr);
            slot_id_scene_delta_text_map_remove(&presentations, id, nullptr);
            slot_id_set_remove(&placeholders, id);
            slot_id_u32_map_remove(&widths, id, nullptr);
            slot_id_set_remove(&outlets, id);
            continue;
        }
        if (write->kind != JOURNAL_WRITE_PROPERTY)
            continue;
        struct slot_id id = write->property.first;
        const struct property_write *field = &write->property.second;
        if (field->kind == PROPERTY_WRITE_STRING && field->string.first == STRING_PROPERTY_NAVIGATION_KEY) {
            uint64_t visit = 0;
            if (field->string.second.some && slice_u64(field->string.second.value.value, &visit))
                sdp_keyed_put(&keyed, id, visit);
            else
                sdp_keyed_remove(&keyed, id, nullptr);
        } else if (field->kind == PROPERTY_WRITE_STRING
                   && field->string.first == STRING_PROPERTY_NAVIGATION_BACK) {
            if (field->string.second.some)
                slot_id_set_add(&outlets, id);
            else
                slot_id_set_remove(&outlets, id);
        } else if (field->kind == PROPERTY_WRITE_SECTION) {
            struct u16_columns_value_ref_pair_option column = field->section->column(field->section->self);
            if (!column.some)
                continue;
            const struct columns_value *value = column.value.second;
            uint32_t points;
            if (column.value.first == presentation) {
                if (value && value->kind == COLUMNS_VALUE_STR)
                    slot_id_scene_delta_text_map_put(&presentations, id, value->str);
                else
                    slot_id_scene_delta_text_map_remove(&presentations, id, nullptr);
            } else if (column.value.first == split_prop) {
                if (sdp_width(value, &points))
                    slot_id_u32_map_put(&widths, id, points);
                else
                    slot_id_u32_map_remove(&widths, id, nullptr);
                if (sdp_is_placeholder(value))
                    slot_id_set_add(&placeholders, id);
                else
                    slot_id_set_remove(&placeholders, id);
            }
        }
    }
    struct split_sites sites = {};
    EACH (entry, keyed) {
        struct slot_id_u64_pair pair = {entry->key, entry->value};
        PUSH(&sites.keyed, pair);
    }
    sites.presentations = presentations;
    EACH (id, placeholders)
        PUSH(&sites.placeholders, *id);
    sites.widths = widths;
    EACH (id, outlets)
        PUSH(&sites.outlets, *id);
    return sites;
}

static void sdp_collect_named(void *context, const struct text_node *node) {
    struct sdp_named *named = context;
    if (properties_properties_string_eq(&node->properties, STRING_PROPERTY_ID, named->target))
        slot_id_set_add(named->ids, node->id);
}

// Whether a document order comes before another; a missing order comes first.
static bool sdp_order_before(bool a_some, struct u32_list a, bool b_some, struct u32_list b) {
    if (a_some != b_some)
        return !a_some;
    return a_some && u32_list_compare(a, b) < 0;
}

// scene_delta_properties.rs:989-996
bool core_turn_unmounts(const struct core_turn *self, struct slice id) {
    const struct reader_projection *reader = &self->session->scene.reader;
    EACH (write, self->session->scratch.writes) {
        if (write->kind != JOURNAL_WRITE_REMOVE)
            continue;
        struct text_node_option node = reader_projection_get(reader, write->remove);
        if (node.some && properties_properties_string_eq(&node.value.properties, STRING_PROPERTY_ID, id))
            return true;
    }
    return false;
}

// scene_delta_properties.rs:999-1073
bool core_turn_has_dialog_target(const struct core_turn *self, struct slice target_id, uint16_t popover_prop,
                                 enum dialog_target kind) {
    if (target_id.length == 0)
        return false;
    const struct reader_projection *reader = &self->session->scene.reader;
    struct slot_id_set ids = {};
    struct sdp_named named = {&ids, target_id};
    reader_projection_for_each_named(reader, sdp_collect_named, &named);
    EACH (write, self->session->scratch.writes) {
        if (write->kind == JOURNAL_WRITE_REMOVE) {
            slot_id_set_remove(&ids, write->remove);
            continue;
        }
        if (write->kind != JOURNAL_WRITE_PROPERTY)
            continue;
        const struct property_write *field = &write->property.second;
        if (field->kind != PROPERTY_WRITE_STRING || field->string.first != STRING_PROPERTY_ID)
            continue;
        if (field->string.second.some && slice_equal(field->string.second.value.value, target_id))
            slot_id_set_add(&ids, write->property.first);
        else
            slot_id_set_remove(&ids, write->property.first);
    }
    // The first matching element in document order, which is the one that counts.
    bool found = false;
    struct slot_id slot = {};
    bool best_some = false;
    struct u32_list best = {};
    EACH (id, ids) {
        struct u32_list order = {};
        struct core_fault ignored = {};
        bool some = core_turn_document_order(self, *id, &order, &ignored);
        if (!found || sdp_order_before(some, order, best_some, best)) {
            found = true;
            slot = *id;
            best_some = some;
            best = order;
        }
    }
    if (!found)
        return false;
    if (kind == DIALOG_TARGET_ANCHOR)
        return true;
    struct properties_properties props = {};
    struct text_node_option node = reader_projection_get(reader, slot);
    if (node.some)
        props = node.value.properties;
    bool dialog = properties_properties_string_eq(&props, STRING_PROPERTY_SEMANTIC_TAG, TEXT("dialog"));
    bool alert = properties_properties_string_eq(&props, STRING_PROPERTY_ROLE_TOKENS, TEXT("alertdialog"));
    struct set *carried = properties_properties_carried(&props);
    bool popover = carried && carried->get(carried->self, popover_prop) != nullptr;
    EACH (write, self->session->scratch.writes) {
        if (write->kind != JOURNAL_WRITE_PROPERTY || !slot_id_equal(write->property.first, slot))
            continue;
        const struct property_write *field = &write->property.second;
        if (field->kind == PROPERTY_WRITE_STRING && field->string.first == STRING_PROPERTY_SEMANTIC_TAG) {
            dialog = field->string.second.some && slice_is(field->string.second.value.value, "dialog");
        } else if (field->kind == PROPERTY_WRITE_STRING
                   && field->string.first == STRING_PROPERTY_ROLE_TOKENS) {
            alert = field->string.second.some && slice_is(field->string.second.value.value, "alertdialog");
        } else if (field->kind == PROPERTY_WRITE_SECTION) {
            struct u16_columns_value_ref_pair_option column = field->section->column(field->section->self);
            if (column.some && column.value.first == popover_prop)
                popover = column.value.second != nullptr;
        }
    }
    return dialog_target_accepts(kind, dialog, alert, popover);
}

// scene_delta_properties.rs:1077-1083
bool dialog_target_accepts(enum dialog_target self, bool dialog, bool alert, bool popover) {
    switch (self) {
    case DIALOG_TARGET_MODAL:
        return dialog || (popover && alert);
    case DIALOG_TARGET_POPOVER:
        return popover && !alert;
    case DIALOG_TARGET_ANCHOR:
        return true;
    }
    UNREACHABLE("dialog_target_accepts: unknown target");
}
