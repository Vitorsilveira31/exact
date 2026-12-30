// engine/core-link/src/predicates.rs and engine/core-plan/src/native_tables.rs
#include "queries.h"

bool select_audio(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (media_is_audio(plan, node))
            return true;
    return false;
}

bool select_images(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_IMAGE)
            return true;
    return false;
}

bool select_image_events(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_IMAGE)
            continue;
        EACH (id, handlers_range_iter(node->handlers)) {
            enum event_kind event = plan_handler(plan, *id)->event;
            if (event == EVENT_KIND_LOAD || event == EVENT_KIND_ERROR)
                return true;
        }
    }
    return false;
}

// A percentage height may depend on the entire chain of containing blocks.
static bool definite_image_height(const struct plan *plan, struct nodes_row node) {
    for (;;) {
        struct bindings_row_option height = {};
        bool in_flow = true;
        EACH (b, sites_node_bindings(plan, &node)) {
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_POPOVER))
                return false;
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_SEMANTIC_TAG)) {
                struct slice_option tag = bindings_row_direct_text(*b, plan);
                if (tag.some && slice_is(tag.value, "dialog"))
                    return false;
            }
            if (bindings_row_is_style(*b, GENERATED_STYLE_ID_HEIGHT)) {
                if (height.some)
                    return false;
                height = (struct bindings_row_option){true, *b};
            } else if (bindings_row_is_style(*b, GENERATED_STYLE_ID_POSITION_TYPE)) {
                struct plan_value_option position = style_selection_unthemed_literal(plan, *b);
                struct slice_option word =
                    position.some ? plan_value_as_str(&position.value) : (struct slice_option){};
                in_flow &= word.some && slice_in(word.value, "static", "relative", "sticky");
            }
        }
        if (!height.some)
            return false;
        struct plan_value_option value = style_selection_unthemed_literal(plan, height.value);
        if (!value.some)
            return false;
        struct value_style_value_option parsed = baked_scalar(STYLE_PROP_ID_HEIGHT, &value.value, nullptr);
        if (!parsed.some)
            return false;
        struct bool_option definite = value_style_value_definite_image_height(parsed.value, in_flow);
        if (definite.some)
            return definite.value;
        struct u32_option parent = sites_enclosing_row(plan, &node);
        if (!parent.some)
            return !node.arm.some && !node.surface.some;
        node = plan_node(plan, parent.value);
    }
}

static const struct bindings_row *last_style(struct bindings_row_list bindings, enum generated_style_id key) {
    for (uint32_t i = bindings.count; i > 0; i--)
        if (bindings_row_is_style(bindings.at[i - 1], key))
            return &bindings.at[i - 1];
    return nullptr;
}

struct image_dimension {
    const struct plan *plan;
    const struct bindings_row *binding;
};

static bool specifies_size(void *context, const struct plan_value *value) {
    const struct image_dimension *d = context;
    struct computed_declaration_option parsed = computed_parse_scalar_open(d->plan, *d->binding, value);
    return parsed.some && parsed.value.kind == COMPUTED_DECLARATION_SET
           && style_ir_specifies_image_size(parsed.value.set);
}

static bool not_keyword(void *context, const struct plan_value *value) {
    const struct image_dimension *d = context;
    struct computed_declaration_option parsed = computed_parse_scalar_open(d->plan, *d->binding, value);
    return !parsed.some || parsed.value.kind != COMPUTED_DECLARATION_SET
           || parsed.value.set.kind != VALUE_STYLE_VALUE_KEYWORD;
}

static bool specified(const struct plan *plan, struct bindings_row_list bindings,
                      enum generated_style_id key) {
    const struct bindings_row *b = last_style(bindings, key);
    if (!b)
        return false;
    // A numeric aspect ratio can be zero.
    if (key == GENERATED_STYLE_ID_WIDTH && !computed_may_return_unit(plan, *b, TEXT("")))
        return true;
    return lists_every_value(plan, *b, specifies_size, &(struct image_dimension){plan, b});
}

bool select_image_sizes(const struct plan *plan) {
    const enum generated_style_id bounds[] = {GENERATED_STYLE_ID_MIN_WIDTH, GENERATED_STYLE_ID_MAX_WIDTH,
                                              GENERATED_STYLE_ID_MIN_HEIGHT, GENERATED_STYLE_ID_MAX_HEIGHT};
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_IMAGE)
            continue;
        struct bindings_row_list bindings = sites_node_bindings(plan, node);
        struct bool_x3 sizes = {{
            specified(plan, bindings, GENERATED_STYLE_ID_WIDTH),
            definite_image_height(plan, *node),
            specified(plan, bindings, GENERATED_STYLE_ID_ASPECT_RATIO),
        }};
        if (style_ir_image_needs_measurement(sizes))
            return true;
        // An intrinsic bound can still require the image ratio.
        for (size_t i = 0; i < sizeof bounds / sizeof *bounds; i++) {
            const struct bindings_row *b = last_style(bindings, bounds[i]);
            if (b && computed_may_return_unit(plan, *b, TEXT("-content"))
                && !lists_every_value(plan, *b, not_keyword, &(struct image_dimension){plan, b}))
                return true;
        }
    }
    return false;
}

bool select_media_artwork(const struct plan *plan) {
    EACH (b, plan->bindings) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_MEDIA_ARTWORK))
            continue;
        struct slice_option text = bindings_row_direct_text(*b, plan);
        if (!text.some || text.value.length)
            return true;
    }
    return false;
}

static bool seek_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    (void)argc;
    return slice_is(name, "fastSeek");
}

bool select_media_seek(const struct plan *plan) {
    return queries_any_command(plan, seek_command, nullptr);
}

bool select_player_events(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_VIDEO)
            continue;
        EACH (id, handlers_range_iter(node->handlers)) {
            enum event_kind event = plan_handler(plan, *id)->event;
            if (event == EVENT_KIND_ERROR || media_player_event(event))
                return true;
        }
    }
    return false;
}

bool select_vectors(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_SVG)
            return true;
    return false;
}

static bool video_node(const struct plan *plan, const struct nodes_row *node) {
    return node->node_type == GENERATED_NODE_TYPE_VIDEO && !media_is_audio(plan, node);
}

bool select_video(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (video_node(plan, node))
            return true;
    return false;
}

bool select_video_alpha(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ALPHA);
}

bool select_video_controls(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (!video_node(plan, node))
            continue;
        EACH (b, sites_node_bindings(plan, node))
            if (media_requests_playback_controls(plan, *b))
                return true;
    }
    return false;
}

static bool picture_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    (void)argc;
    return slice_in(name, "requestPictureInPicture", "exitPictureInPicture");
}

bool select_video_picture(const struct plan *plan) {
    EACH (handler, plan->handlers)
        if (media_picture_event(handler->event))
            return true;
    return queries_any_command(plan, picture_command, nullptr);
}

bool select_video_policy(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY);
}

bool select_video_poster(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_POSTER);
}
